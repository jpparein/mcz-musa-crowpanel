# 3. Install tools and compile

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](03-outils-et-compilation.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](03-outils-et-compilation.md)

Use **Arduino CLI** for reproducible command-line builds. This was tested on Windows 11. Linux and macOS use the same commands with different paths.

> **Keep the validated versions** unless you have a reason to change them.
> - **esp32 core 3.0.7**. The first version used 3.3.x.
> - **LVGL 8.3.11**. LVGL 9.x changes the API.
> - **LovyanGFX 1.3.0**.

## 1. Arduino CLI

Download it from <https://arduino.github.io/arduino-cli/> or use Arduino IDE’s bundled executable (`...\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe`). The commands below call it `arduino-cli`.

## 2. Short working path

Long paths can break compilation on Windows. Create a short directory such as `C:\ard` and configure Arduino CLI in PowerShell.

```powershell
$env:ARDUINO_DIRECTORIES_DATA = "C:\ard\data"
$env:ARDUINO_DIRECTORIES_DOWNLOADS = "C:\ard\dl"
$env:ARDUINO_BOARD_MANAGER_ADDITIONAL_URLS = "https://espressif.github.io/arduino-esp32/package_esp32_index.json"
```

Repeat this in each new PowerShell window or add it to your profile. Avoid network drives, where compilation can be slow or fail.

## 3. ESP32 core and libraries

```powershell
arduino-cli core update-index
arduino-cli core install esp32:esp32@3.0.7
arduino-cli lib install "lvgl@8.3.11" "LovyanGFX@1.3.0"
```

Libraries are installed in `Documents\Arduino\libraries`. Put the repository’s config file **alongside** the `lvgl` directory.

```powershell
Copy-Item firmware\lv_conf.h "$HOME\Documents\Arduino\libraries\lv_conf.h"
```

## 4. Fixing display flicker

The CrowPanel flickers with standard Arduino settings because its PSRAM runs at **80 MHz**. Elecrow provides libraries precompiled for **120 MHz**. Copy them over the ESP32 core libraries.

1. Download the [Elecrow repository](https://github.com/Elecrow-RD/CrowPanel-Advance-7-HMI-ESP32-S3-AI-Powered-IPS-Touch-Screen-800x480) using **Code → Download ZIP**.
2. Open `ESP32S3_120M\esp32s3\` in the archive and find **`qio_opi`** and **`opi_opi`**.
3. Open `C:\ard\data\packages\esp32\tools\esp32-arduino-libs\idf-release_v5.1-632e0c2a\esp32s3`.
4. **Back up** its `qio_opi` and `opi_opi` folders, then **replace** them with Elecrow’s copies.

Repeat after reinstalling or changing the core. The build flag `FlashMode=qio120` enables the setting.

## 5. Compilation command

The FQBN combines the board settings.

```
esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=custom,FlashMode=qio120,UploadSpeed=115200
```

- `PSRAM=opi` selects 8 MB of PSRAM, `FlashSize=16M` selects flash size, and `FlashMode=qio120` runs flash and PSRAM at 120 MHz.
- `PartitionScheme=custom` uses `firmware/interface_v2/partitions.csv` (two 3 MB OTA slots and 9.6 MB for data). For test sketches without a `partitions.csv`, use `PartitionScheme=huge_app`.

For the full firmware, run this from `firmware\interface_v2` after creating `secrets.h` (chapter 6).

```powershell
arduino-cli compile --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=custom,FlashMode=qio120,UploadSpeed=115200" `
  --build-property "compiler.cpp.extra_flags=-MMD -c -DCONFIG_NETWORK_PROV_NETWORK_TYPE_WIFI=1 -DCONFIG_LWIP_HOOK_IP6_INPUT_CUSTOM=1" `
  --build-path C:\ard\build .
```

Keep both `-D...` flags for Wi-Fi and IPv6 with the 3.0.7 core. The reported sketch size is about 1.7 MB.

```
Sketch uses 1670861 bytes (9%) of program storage space.
```

The first build takes several minutes because of LVGL. Later builds are faster with the same `--build-path`.

## 6. Find the board port

Connect USB-5V-IN and run the board listing.

```powershell
arduino-cli board list
```

Note the port, for example `COM6`. If it is missing, try a data-capable USB cable or hold **BOOT** while pressing **RESET** (rear top-left buttons) to enter download mode.

## 7. First test with `test_minimal`

This sketch prints “Bonjour, je tourne !” every second to verify the cable, port and tools.

```powershell
cd firmware\test_minimal
arduino-cli compile --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=huge_app,FlashMode=qio120,UploadSpeed=115200" --build-path C:\ard\build_test .
arduino-cli upload -p COM6 --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=huge_app,FlashMode=qio120,UploadSpeed=115200" --input-dir C:\ard\build_test
arduino-cli monitor -p COM6 -c baudrate=115200
```

Check that the message repeats. Quit the monitor with Ctrl+C.

## 8. Second test with `test_ecran`

Repeat with `firmware\test_ecran`. The display should turn on **without flickering**. If it flickers, check the library replacement in step 4.

> Close any serial monitor or logger before `upload`. It can hold the port open and cause a port-busy error.

Next: [4. Capture RF frames](04-capturer-les-trames.en.md)
