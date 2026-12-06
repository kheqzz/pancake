# Build & Flash — WiFi Hacker / Pancake

Panduan compile dan flash untuk semua target di repo ini.

| Target | Folder | Chip | Catatan |
|---|---|---|---|
| C5 (asli) | `ESP32C5/` | ESP32-C5, RISC-V | 2.4 + 5 GHz, PSRAM quad, flash 8 MB |
| S3 (port) | `ESP32S3/` | ESP32-S3, Xtensa | 2.4 GHz, PSRAM octal, flash 16 MB |
| Probe | `tools/s3-probe/` | ESP32-S3 | alat uji hardware, bukan firmware utama |

Pin lengkap: lihat `pin-configuration.md`.

---

## 1. Prasyarat (sekali saja)

### ESP-IDF v6.0

ESP32-C5 baru didukung mulai IDF v6.0, dan repo ini memakai API IDF 6.0
(`idf >=6.0.0,<6.1.0` di `main/idf_component.yml`).

```bash
git clone -b v6.0 --recursive https://github.com/espressif/esp-idf.git ~/esp/esp-idf
cd ~/esp/esp-idf
./install.sh esp32c5 esp32s3      # toolchain RISC-V + Xtensa
```

Installasi ini menghasilkan:

- `~/.espressif/tools/riscv32-esp-elf/...` untuk C5
- `~/.espressif/tools/xtensa-esp-elf/...` untuk S3
- Python env `~/.espressif/python_env/idf6.0_py3.12_env`

### Setiap terminal baru

```bash
. ~/esp/esp-idf/export.sh
```

Belum di-export = `idf.py: command not found`.

### Hak akses port serial

User harus anggota grup `uucp` (cek: `groups | grep uucp`). Cek board terdeteksi:

```bash
ls /dev/ttyACM* /dev/ttyUSB*
. ~/esp/esp-idf/export.sh && esptool.py -p /dev/ttyACM0 chip_id
```

Contoh output yang benar: `Chip type: ESP32-S3 (QFN56)` + `MAC: ...`.

---

## 2. Build & flash ESP32-C5

```bash
. ~/esp/esp-idf/export.sh
cd ~/Documents/PlatformIO/Projects/pancake/ESP32C5

idf.py build                      # kompilasi (± 2–4 menit pertama kali)
idf.py -p /dev/ttyACM0 flash      # tulis firmware
idf.py -p /dev/ttyACM0 monitor    # lihat log serial (Ctrl+] keluar)
```

Bisa digabung: `idf.py -p /dev/ttyACM0 flash monitor`, atau percepat upload
dengan `-b 460800`.

Hasil build otomatis dikopi ke `ESP32C5/binaries-esp32c5/`
(`projectZero.bin`, `bootloader.bin`, `partition-table.bin`).

> Jangan jalankan `idf.py set-target esp32c5` pada project C5 yang sudah jalan:
> perintah itu membuang `sdkconfig` (semua setelan LVGL/font/PSRAM hilang) dan
> membuat build gagal dengan puluhan error `lv_font_montserrat_*`.

---

## 3. Build & flash ESP32-S3

```bash
. ~/esp/esp-idf/export.sh
cd ~/Documents/PlatformIO/Projects/pancake/ESP32S3

idf.py build
bash tools/patch_st7796.sh        # WAJIB bila dependency baru diunduh ulang
idf.py build                      # build ulang setelah patch
idf.py -p /dev/ttyACM0 -b 460800 flash monitor
```

### Kenapa `patch_st7796.sh` wajib

Driver `espressif/esp_lcd_st7796` 1.0.0 masih memakai API lama
(`panel_dev_config->color_space`) yang dihapus sejak IDF 5.3. Tanpa patch:

```
error: 'esp_lcd_panel_dev_config_t' has no member named 'color_space'
error: 'ESP_LCD_COLOR_SPACE_BGR' undeclared
```

Kapan harus dijalankan lagi:

- setelah `idf.py fullclean`
- setelah `main/idf_component.yml` berubah (manager mengekstrak ulang `managed_components/`)
- setelah folder `managed_components/` dihapus

Script idempotent — aman dijalankan berulang ("already patched").

Hasil build dikopi ke `ESP32S3/binaries-esp32s3/`.

### Setelan S3 yang sudah terpasang di `sdkconfig`

| Setelan | Nilai | Alasan |
|---|---|---|
| `CONFIG_IDF_TARGET` | `esp32s3` | target port |
| `CONFIG_SPIRAM_MODE_OCT` | `y` | modul N16R8 = PSRAM octal (C5 pakai `QUAD`) |
| `CONFIG_ESPTOOLPY_FLASHSIZE` | `16MB` | flash board S3 uji |

`SPIRAM_MODE` salah = PSRAM tidak terdeteksi → firmware berhenti dengan
`PSRAM Error! Cannot allocate cache` (`ESP32S3/main/main.c:3319`,
`ESP32C5/main/main.c:3315`).

---

## 4. Firmware probe hardware (`tools/s3-probe`)

Dipakai saat board baru belum di-wire: memeriksa I2C, UART NMEA, dan radio.

```bash
. ~/esp/esp-idf/export.sh
cd ~/Documents/PlatformIO/Projects/pancake/tools/s3-probe
idf.py -p /dev/ttyACM0 flash monitor
```

Yang dilaporkan:

- `[I2C] 0x38 -> FT6336U (touch)`, `0x36 -> MAX17048 (baterai)`
- `[UART] GPIOxx -> ... NMEA!` (menentukan `GPS_RX_PIN` yang benar)
- `[WiFi] N AP ditemukan` (bukti radio hidup)

> Probe menulis bootloader + tabel partisinya sendiri. Setelah selesai,
> kembalikan firmware utama: `cd ../../ESP32S3 && idf.py -p /dev/ttyACM0 flash`.

---

## 5. VS Code (opsional)

- `.vscode/c_cpp_properties.json` berisi **dua konfigurasi** (esp32c5 & esp32s3).
  Pilih lewat status bar C/C++, atau `Ctrl+Shift+P` → *C/C++: Reset IntelliSense Database*.
- IntelliSense membaca `build/compile_commands.json` → **build dulu sekali**
  (`idf.py build`) supaya file itu ada, dan build ulang setelah menambah komponen.
- Extension resmi ESP-IDF tidak wajib; kalau dipasang, isi `idf.espIdfPath`,
  `idf.toolsPath`, `idf.pythonInstallPath` (contoh ada di `ESP32S3/.vscode/settings.json`).

---

## 6. Troubleshooting

| Gejala | Penyebab & solusi |
|---|---|
| `idf.py: command not found` | `export.sh` belum di-source di terminal itu |
| `Could not open /dev/ttyACM0 (busy or doesn't exist)` | board tidak dicolok / port dipakai proses lain: cek `ls /dev/ttyACM*`, `fuser /dev/ttyACM0` |
| `CMake Error: The CMAKE_C_COMPILER ... not found` | toolchain target belum di-install: `./install.sh esp32c5 esp32s3` |
| `'color_space' has no member` | jalankan `bash tools/patch_st7796.sh` lalu build ulang |
| `nimble/nimble_port.h: No such file` | `CONFIG_BT_ENABLED`/NimBLE hilang — jangan hapus `sdkconfig`, bawa sdkconfig lama saat ganti target |
| Puluhan error `lv_font_montserrat_*` | `sdkconfig` dibuat baru (set-target) → setelan LVGL hilang; restore sdkconfig lama |
| Boot loop + `PSRAM Error! Cannot allocate cache` | PSRAM tidak ada / mode salah (`OCT` vs `QUAD`) |
| `GPS rx=0` terus | pin RX salah atau modul belum tersambung → jalankan probe |
| Flash gagal di tengah / timeout | turunkan baud: `idf.py -p /dev/ttyACM0 -b 115200 flash` |
| Boot-loop setelah ganti mode flash | `idf.py erase-flash` lalu flash ulang |
| `[SD] Mount FAILED (0x107)` | kartu tidak ada / CS tidak tersambung (S3: GPIO13) |

---

## 7. Cheat sheet

```bash
# sekali per terminal
. ~/esp/esp-idf/export.sh

# C5
cd ESP32C5 && idf.py build && idf.py -p /dev/ttyACM0 -b 460800 flash monitor

# S3 (patch dulu kalau dependency baru)
cd ESP32S3 && bash tools/patch_st7796.sh && idf.py build \
  && idf.py -p /dev/ttyACM0 -b 460800 flash monitor

# probe hardware
cd tools/s3-probe && idf.py -p /dev/ttyACM0 flash monitor

# bersih-bersih
idf.py fullclean        # hapus build/ (wajib patch_st7796 lagi setelah ini)
idf.py erase-flash      # hapus seluruh flash (termasuk NVS/setelan)
```

Port default di dokumen ini `/dev/ttyACM0`. Kalau board memakai chip USB-UART
lain, port bisa muncul sebagai `/dev/ttyUSB0`.
