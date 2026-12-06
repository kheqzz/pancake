# Pin Configuration — WiFi Hacker / Pancake

Dua target didukung, pin S3 sengaja dipilih agar **konflik C5 tereliminasi**:
sebagian nomor GPIO C5 tidak ada di S3 (22–25), dipakai flash/PSRAM (26–37),
atau pin strapping/USB (0, 3, 19, 20).

| | **ESP32-C5** | **ESP32-S3** |
|---|---|---|
| Folder firmware | `ESP32C5/` | `ESP32S3/` |
| Board | Waveshare ESP32-C5-WIFI6-KIT | ESP32-S3-DevKitC-1 (N16R8) |
| Band | 2.4 + 5 GHz | 2.4 GHz (5 GHz via BW16, rencana) |
| PSRAM | 8 MB *quad* (`SPIRAM_MODE_QUAD`) | 8 MB *octal* (`SPIRAM_MODE_OCT`) |
| Flash | 8 MB | 16 MB |
| Output binary | `binaries-esp32c5/` | `binaries-esp32s3/` |

---

## 1. Tabel pin (C5 → S3)

| Fungsi | ESP32-C5 | ESP32-S3 | Catatan |
|---|---|---|---|
| LCD MOSI | 8 | **8** | sama |
| LCD CLK | 10 | **10** | sama |
| LCD MISO | 25 | **21** | GPIO25 tidak ada di S3; dipakai bersama microSD |
| LCD CS | 5 | **5** | sama |
| LCD DC | 0 | **11** | GPIO0 = strapping boot di S3 |
| LCD RST | 1 | **1** | sama |
| LCD backlight | 26 | **14** | GPIO26 = SPI flash/PSRAM di S3 |
| Touch SDA (FT6336U + MAX17048) | 9 | **9** | I2C bus bersama |
| Touch SCL | 4 | **4** | sama |
| Touch INT | 23 | **16** | GPIO23 tidak ada di S3 |
| Touch RST | 7 | **7** | sama |
| NeoPixel (WS2812) | 27 | **15** | GPIO27 = flash di S3 |
| GPS TX (ESP → modul RX) | 2 | **18** | lihat catatan swap di bawah |
| GPS RX (ESP ← modul TX) | 3 | **17** | **NMEA masuk di pin ini** (terverifikasi) |
| microSD MISO | 25 | **21** | satu bus dengan LCD |
| microSD MOSI | 8 | **8** | satu bus dengan LCD |
| microSD CLK | 10 | **10** | satu bus dengan LCD |
| microSD CS | 24 | **13** | GPIO24 tidak ada di S3 |
| Baterai (MAX17048, I2C 0x36) | SDA 9 / SCL 4 | SDA 9 / SCL 4 | board S3 uji **tidak** punya fuel gauge |
| Konsol UART0 | 11 / 12 | 43 / 44 | jangan dipakai peripheral |
| USB | 13 / 14 (D-/D+) | 19 / 20 (D-/D+) | jangan dipakai peripheral |

⚠️ **GPS C5 dan S3 berbeda orientasi.** Di C5 modul TX masuk ke GPIO3 (`GPS_RX_PIN 3`).
Di S3 hasil probe 9600 8N1: NMEA hanya keluar di **GPIO17**, sehingga
`GPS_TX_PIN 18 / GPS_RX_PIN 17`. Kalau wiring modul dipindah, ukur ulang —
jangan asal mengikuti nomor C5.

### Pin dicadangkan (belum dipakai)

| Fungsi | ESP32-C5 | ESP32-S3 |
|---|---|---|
| UART link BW16 (5 GHz) | 6 (TX), 28 (RX) | **39 (TX), 40 (RX)** |
| Sisa bebas | 28, 6 (ADC baterai lama) | 6, 12, 38, 41, 42, 47 |

---

## 2. Diagram board ESP32-C5 (Waveshare, wiring unit ini)

```
                    ESP32-C5 Waveshare
                   ┌──────────────────┐
                   │ 3v3           G  │
                   │                  │
                   │ RST           11 │  UART0
                   │                  │
                   │ 2             12 │  UART0
                   |                  │
                   │ 3             24 │  SD CS
                   │                  │
                   │ 0             23 │  CTP INT
                   |                  │
                   │ 1             15 │  ⚠ flash (jangan dipakai)
                   │                  │
                   │ 6             27 │  NeoPixel
                   │                  │
                   │ 7             4  │  CTP RST / CTP SCL
                   │                  │
                   │ 8             5  │  LCD MOSI / LCD CS
                   │                  │
                   │ 9             NC │  CTP SDA
                   │                  │
                   │ 10            28 │  LCD CLK
                   |                  │
                   │ 26            G  │  LCD backlight
                   |                  │
                   | 25            14 │  LCD MISO (+SD) / USB D+
                   |                  │
LCD VCC -----------| 5V            13 │  USB D-
LCD GND -----------| GND          GND │
                   |                  │
Source input ----- | VBAT         BAT │
                   │                  │
                   └──────────────────┘
                       USB      UART
```

⚠️ = pin strapping — panggil `gpio_reset_pin()` sebelum dipakai.
GPIO13/14 di C5 = USB D-/D+; GPIO11/12 = UART0; GPIO15 = bus flash (FSPIHD) —
menggerakkannya merusak code fetch dan bikin chip crash.

---

## 3. Diagram board ESP32-S3 (DevKitC-1 N16R8)

```
                 ESP32-S3-DevKitC-1 (N16R8)
                 ┌────────────────────────┐
                 │ 3V3               GND  │
                 │                        │
                 │ 1    LCD RST       TX43│ UART0 (log)
                 │ 4    CTP SCL       RX44│ UART0 (log)
                 │ 5    LCD CS         D20│ USB D+ (jangan dipakai)
                 │ 6    (bebas)        D19│ USB D- (jangan dipakai)
                 │ 7    CTP RST       D48 │ RGB LED onboard
                 │ 8    LCD MOSI (+)  D47 │ bebas
                 │ 9    CTP SDA (+)   D21 │ LCD/SD MISO
                 │ 10   LCD CLK  (+)  D14 │ LCD backlight
                 │ 11   LCD DC        D13 │ SD CS
                 │ 12   (bebas)       D16 │ CTP INT
                 │ 13   SD CS         D17 │ GPS RX  <- modul TX
                 │ 14   LCD backlight D18 │ GPS TX  -> modul RX
                 │ 15   NeoPixel      D39 │ (cadangan BW16 TX)
                 │ 16   CTP INT       D40 │ (cadangan BW16 RX)
                 │ 17   GPS RX        D41 │ bebas
                 │ 18   GPS TX        D42 │ bebas
                 │ 38   (bebas)       D35 │ ⚠ PSRAM octal
                 │ 39   BW16 TX       D36 │ ⚠ PSRAM octal
                 └────────────────────────┘
                   (+) = satu bus SPI2
```

**GPIO yang tidak boleh dipakai di S3:**
22–25 (tidak ada) · 26–32 (SPI flash) · 33–37 (PSRAM octal) ·
19/20 (USB) · 0/3/45/46 (strapping) · 43/44 (UART0) · 48 (RGB LED onboard).

Kalau modul memakai PSRAM **quad** (mis. N8R2), 33–37 boleh dipakai — tetapi
pin map ini tidak memakainya, jadi tetap aman untuk kedua varian.

---

## 4. Bus dan parameter

| Bus | Dipakai oleh | Konfigurasi |
|---|---|---|
| `SPI2_HOST` | LCD ST7796 + microSD | 40 MHz, DIO, MISO/MOSI/CLK/CS bersama |
| `I2C_NUM_0` (lama/deprecated) | FT6336U @0x38 + MAX17048 @0x36 | SDA 9 / SCL 4, multi-device, dijaga mutex |
| `UART_NUM_1` | GPS NMEA | 9600 8N1, `GPS_BUF_SIZE` 1024, buffer RX 2048 |
| UART ESP→GPS | kirim reboot command | hanya `uart_write_bytes()` saat perlu |
| `RMT` | WS2812 NeoPixel | 1 strip, 1 LED |
| UART2 | *(cadangan BW16 5 GHz)* | rencana 1–2 Mbaud, framing sendiri |

Panel: **ST7796** 3.5" 480×320, RGB565 (`LV_COLOR_16_SWAP`), backlight
active level **1** (80% normal, 0% saat dim).

> Catatan build: `espressif/esp_lcd_st7796` 1.0.0 masih memakai `color_space`
> (API IDF lama). Setelah `idf.py fullclean`/unduh dependency ulang, jalankan
> `bash tools/patch_st7796.sh` sebelum `idf.py build`.

---

## 5. Lokasi define di kode

| Konstanta | File | Baris |
|---|---|---|
| `LCD_MOSI/MISO/CLK/CS/DC/RST` | `main/main.c` | C5 128–134 · S3 132–138 |
| `LCD_BL_IO`, `LCD_BL_ACTIVE_LEVEL` | `main/main.c` | C5 143–144 · S3 147–148 |
| `LCD_H_RES`, `LCD_V_RES`, `LCD_HOST` | `main/main.c` | C5 151–153 · S3 155–157 |
| `CTP_SDA/SCL/INT/RST` | `main/main.c` | C5 137–140 · S3 141–144 |
| `NEOPIXEL_GPIO` | `components/wifi_cli/include/wifi_common.h` | 32 |
| `GPS_UART_NUM`, `GPS_TX_PIN`, `GPS_RX_PIN`, `GPS_BUF_SIZE` | `components/wifi_cli/include/wifi_common.h` | 41–44 |
| `SD_MISO/MOSI/CLK/CS_PIN` | `components/wifi_cli/include/wifi_common.h` | 48–51 |
| Boot-mode register (Download Mode) | `main/main.c` | C5 `LP_AON_SYS_CFG_REG` · S3 `RTC_CNTL_OPTION1_REG` |

---

## 6. Alat bantu: `tools/s3-probe`

Firmware probe mandiri (ESP-IDF, target `esp32s3`) untuk memeriksa board
sebelum wiring lengkap. Cek yang dilakukan tiap boot/periode 30 s:

1. **I2C scan** SDA 9 / SCL 4 → melaporkan `0x38` (FT6336U) dan `0x36` (MAX17048)
2. **Sweep UART** 9600 8N1 pada GPIO 17, 3, 2, 16, 15, 13, 18, 47, 48 →
   menandai pin yang mengirim NMEA (`$GN...`) — inilah cara menentukan
   `GPS_RX_PIN` yang benar untuk board baru
3. **Scan WiFi 2.4 GHz** → daftar 12 AP terkuat (bukti radio hidup)

```bash
cd tools/s3-probe && idf.py -p /dev/ttyACM0 flash monitor   # target esp32s3
```

Modul `driver/uart` di IDF 6.0 dipisah, jadi `main/CMakeLists.txt` memakai
`REQUIRES ... esp_driver_uart esp_driver_i2c esp_driver_gpio`.

> Probe menulis bootloader + tabel partisi sendiri. Setelah selesai menguji,
> kembalikan firmware utama dari `ESP32S3/` dengan `idf.py flash`.

---

## 7. Status verifikasi (hardware uji)

| Subsistem | ESP32-C5 | ESP32-S3 |
|---|---|---|
| Build + flash | ✅ | ✅ (`projectZero.bin` 1.750.272 B) |
| PSRAM | ✅ 8 MB quad | ✅ 8 MB octal (`Adding pool of 8192K`) |
| Display ST7796 | ✅ | ✅ `Hardware init complete` |
| Touch FT6336U | ✅ | ✅ `Chip ID 0x64, FW 0xA3, Vendor 0x11` |
| microSD | ✅ | ✅ `Mount SUCCESS` (CS 13) |
| GPS | ✅ | ✅ NMEA ±500–630 B/s di GPIO17; **fix belum** (uji di dalam ruangan) |
| NeoPixel | ✅ | ✅ `LED strip initialized` |
| MAX17048 baterai | ✅ | ❌ tidak terpasang (indikator baterai nonaktif) |
| 5 GHz | ✅ (radio internal) | ⏳ rencana BW16 via UART |
