# 6. Configure, build, upload and connect the firmware

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](06-firmware.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](06-firmware.md)

With the board wired, tools installed and **your address** set (chapter 5), install `firmware/interface_v2`.

## 1. Firmware files

| File | Role |
|---|---|
| `interface_v2.ino` | Display, radio, thermostat, schedules, web server and Wi-Fi |
| `mcz_decode.h` | Frame decoding and **your address** |
| `mcz_emission.h`, `mcz_tables.h` | Frame construction and check tables |
| `mcz_autotest.h` | 12 startup test cases |
| `ecran_lovyan.h` | Fallback display driver (`PILOTE_ESP_LCD 0`). The default Espressif driver is tuned to avoid flicker and shifting. See [CrowPanel display](PIEGES.en.md#crowpanel-display) |
| `f_*.c`, `icones.h` | Accented fonts and display icons |
| `web/telecommande.html` | Single-page web app |
| `web/manifest.webmanifest`, `web/sw.js`, `web/icons/` | Home-screen installation, flame icon and full-screen mode |
| `page_web.h` | Web assets compressed by `outils/web_vers_h.py` |
| `partitions.csv` | Flash layout with two 3 MB OTA slots |
| `secrets.example.h` | Private settings template |

## 2. Private settings in `secrets.h`

```powershell
cd firmware\interface_v2
Copy-Item secrets.example.h secrets.h
```

Edit `secrets.h`.

```cpp
#define OTA_MDP "choose-your-own-password"   // Wi-Fi update password
#define EMISSION_AUTORISEE false                    // leave false for now
// #define METEO_URL "http://192.168.1.50/meteo/api.php"   // optional, see chapter 9
```

`secrets.h` is in `.gitignore` and should stay private. Enter the Wi-Fi password later on the screen or phone.

Check these three settings, which were chosen for my installation.

- Your **address** in `mcz_decode.h` (chapter 5).
- Your **time zone**. The `configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", ...)` call in `interface_v2.ino` uses French time with automatic daylight saving. Change it if needed.
- The **temporary Wi-Fi** name and password (“MCZ-Poele”, “poele1234”), used only to connect the board to the router.

## 3. Compile

Follow [chapter 3, section 5](03-outils-et-compilation.en.md#5-compilation-command). Expect about **1.7 MB (9%)**.

If you changed the web page, regenerate `page_web.h` from the repository root before compiling.

```powershell
python outils\web_vers_h.py
```

Skip this when `web/telecommande.html` is unchanged.

## 4. First upload over USB

```powershell
arduino-cli upload -p COM6 --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=custom,FlashMode=qio120,UploadSpeed=115200" --input-dir C:\ard\build
```

Close all serial monitors first. The first upload writes the partition table, so it uses USB. Later updates use Wi-Fi.

## 5. First boot checks

Open `arduino-cli monitor -p COM6 -c baudrate=115200` and press RESET.

```
CC1101 : partnum 0x00, version 0x14 -> OK
AUTOTEST generateur : 12/12 ; EMISSION : BLOQUEE
```

| Line | Meaning |
|---|---|
| `CC1101 … -> OK` | The radio is responding and wiring is correct |
| `AUTOTEST generateur : 12/12` | All 12 frame tests pass |
| `EMISSION : BLOQUEE` | No transmissions to the stove at this stage |

**Stop if the self-test is below 12/12** and return to chapter 5. The touchscreen should show Home, Stove, Schedules, Outdoor and Settings.

## 6. Connect to Wi-Fi

1. On the board, open **Réglages** (Settings) → **Wi-Fi** → **« Connecter la carte à mon Wi-Fi avec mon téléphone »**. The “MCZ-Poele” network appears.
2. Join **“MCZ-Poele”** on your phone with `poele1234`.
3. If the setup page does not open automatically, browse to `http://192.168.4.1`.
4. Select your network, enter its password and confirm.

The board remembers the network and reconnects after outages. If Wi-Fi is down for more than five minutes, it reboots to try again. A wrong password triggers the setup network again. The setup network closes after 10 minutes if unused.

Find the IP address under **Réglages → Wi-Fi** on the board. Note it and set a DHCP reservation in your router so it stays fixed.

## 7. Open the web app

On a phone or PC on the same network, open `http://BOARD-IP-ADDRESS/`.

| Stove | Schedules | Settings |
|---|---|---|
| <img src="photos-web/poele-telephone-clair.png" width="230" alt="Stove tab"> | <img src="photos-web/programmes-telephone-clair.png" width="230" alt="Schedules tab"> | <img src="photos-web/reglages-telephone-clair.png" width="230" alt="Settings tab"> |

The board uses plain HTTP for your home network. For access while away, use a VPN or a password-protected HTTPS reverse proxy as in [chapter 8, section 2](08-utilisation.en.md#2-web-app). Keep the board off the public internet.

## 8. Wi-Fi updates (OTA)

After the first USB upload, build and run the OTA upload command.

```powershell
python "C:\ard\data\packages\esp32\hardware\esp32\3.0.7\tools\espota.py" -i BOARD-IP-ADDRESS -p 3232 -a your-OTA-password -f C:\ard\build\interface_v2.ino.bin -r
```

Use `OTA_MDP` from `secrets.h`. The board restarts at 100%. **Keep power connected throughout the upload.** Keep the password out of repository files and commands you share.

Next: [7. First transmissions](07-premieres-emissions.en.md)
