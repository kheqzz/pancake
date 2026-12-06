/*
 * s3-probe — cek cepat hardware pada board ESP32-S3 sebelum wiring lengkap.
 *
 * Yang diperiksa:
 *   1. I2C bus (SDA 9 / SCL 4): FT6336U @0x38, MAX17048 @0x36
 *   2. UART NMEA: sapu beberapa pin RX pada 9600 8N1, cari yang mengirim NMEA
 *   3. WiFi 2.4 GHz: scan dan tampilkan AP terkuat (bukti radio hidup)
 *
 * Build/flash:
 *   idf.py -p /dev/ttyACM0 flash monitor
 */
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "nvs_flash.h"

static const char *TAG = "PROBE";

/* ---------- pin map (sama dengan ESP32S3/ firmware) ---------- */
#define I2C_SDA   9
#define I2C_SCL   4
#define GPS_RX_CANDIDATES { 17, 3, 2, 16, 15, 13, 18, 47, 48 }
#define UART_PROBE_MS 2000
#define UART_PROBE_BAUD 9600

/* ---------- 1. I2C scan ---------- */
static void i2c_scan(void)
{
    i2c_master_bus_handle_t bus = NULL;
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = I2C_SDA,
        .scl_io_num = I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    if (i2c_new_master_bus(&bus_cfg, &bus) != ESP_OK) {
        ESP_LOGE(TAG, "[I2C] bus init gagal (SDA=%d SCL=%d)", I2C_SDA, I2C_SCL);
        return;
    }

    char found[96] = {0};
    int n = 0;
    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        if (i2c_master_probe(bus, addr, 50) == ESP_OK) {
            const char *name = addr == 0x38 ? "FT6336U (touch)"
                             : addr == 0x36 ? "MAX17048 (baterai)"
                             : "unknown";
            ESP_LOGW(TAG, "[I2C] 0x%02X -> %s", addr, name);
            n++;
        }
    }
    snprintf(found, sizeof(found), "%d device", n);
    if (n == 0) ESP_LOGW(TAG, "[I2C] tidak ada device di bus (SDA=%d SCL=%d)", I2C_SDA, I2C_SCL);
    i2c_del_master_bus(bus);
}

/* ---------- 2. UART NMEA sweep ---------- */
static void uart_sweep(void)
{
    static const int cand[] = GPS_RX_CANDIDATES;
    uint8_t buf[256];

    for (size_t i = 0; i < sizeof(cand) / sizeof(cand[0]); i++) {
        int pin = cand[i];
        uart_driver_delete(UART_NUM_1);
        uart_config_t cfg = {
            .baud_rate = UART_PROBE_BAUD,
            .data_bits = UART_DATA_8_BITS,
            .parity = UART_PARITY_DISABLE,
            .stop_bits = UART_STOP_BITS_1,
            .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
            .source_clk = UART_SCLK_DEFAULT,
        };
        if (uart_driver_install(UART_NUM_1, 2048, 0, 0, NULL, 0) != ESP_OK) continue;
        uart_param_config(UART_NUM_1, &cfg);
        uart_set_pin(UART_NUM_1, UART_PIN_NO_CHANGE, pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
        uart_flush_input(UART_NUM_1);
        vTaskDelay(pdMS_TO_TICKS(50));

        int total = 0, nmea = 0, ndollar = 0;
        char sample[81] = {0};
        int sl = 0;
        TickType_t t0 = xTaskGetTickCount();
        while ((xTaskGetTickCount() - t0) < pdMS_TO_TICKS(UART_PROBE_MS)) {
            int n = uart_read_bytes(UART_NUM_1, buf, sizeof(buf), pdMS_TO_TICKS(150));
            for (int k = 0; k < n; k++) {
                total++;
                char c = (char)buf[k];
                if (c == '$') { ndollar++; nmea = 1; }
                if (sl < 80 && c >= 32 && c < 127) sample[sl++] = c, sample[sl] = 0;
            }
        }

        if (total == 0) {
            ESP_LOGI(TAG, "[UART] GPIO%2d -> 0 byte", pin);
        } else if (nmea) {
            ESP_LOGW(TAG, "[UART] GPIO%2d -> %4d byte, %d '$' => NMEA! | %s", pin, total, ndollar, sample);
        } else {
            ESP_LOGI(TAG, "[UART] GPIO%2d -> %4d byte (noise, bukan NMEA)", pin, total);
        }
    }
}

/* ---------- 3. WiFi scan ---------- */
static void wifi_scan_once(void)
{
    wifi_scan_config_t sc = { .show_hidden = true };
    if (esp_wifi_scan_start(&sc, true) != ESP_OK) {
        ESP_LOGE(TAG, "[WiFi] scan gagal");
        return;
    }
    uint16_t num = 0;
    esp_wifi_scan_get_ap_num(&num);
    if (num > 12) num = 12;
    wifi_ap_record_t rec[12] = {0};
    esp_wifi_scan_get_ap_records(&num, rec);
    ESP_LOGW(TAG, "[WiFi] %u AP ditemukan (12 terkuat):", num);
    for (int i = 0; i < num; i++) {
        ESP_LOGW(TAG, "  ch%2d  %4d dBm  %-24.24s  %s", rec[i].primary, rec[i].rssi,
                 rec[i].ssid[0] ? (char *)rec[i].ssid : "<hidden>",
                 rec[i].authmode == WIFI_AUTH_OPEN ? "OPEN" : "SEC");
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "=== S3 PROBE: I2C, UART NMEA, WiFi ===");

    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }

    /* WiFi init (radio 2.4 GHz) */
    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t ic = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&ic);
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    esp_wifi_start();

    i2c_scan();
    uart_sweep();
    wifi_scan_once();

    while (1) {
        ESP_LOGI(TAG, "---- siklus cek ulang (30 s) ----");
        vTaskDelay(pdMS_TO_TICKS(30000));
        uart_sweep();
        wifi_scan_once();
    }
}
