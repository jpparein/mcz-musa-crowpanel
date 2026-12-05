# 11. Software internals

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](11-fonctions-logicielles.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](11-fonctions-logicielles.md)

This is a guide to modifying or reusing the firmware in `firmware/interface_v2/`. For installation, see chapters 2–8. Names below refer to functions in `interface_v2.ino`.

## 1. Overview

| Component | Role |
|---|---|
| `interface_v2.ino` | Main program for display, radio, thermostat, schedules, networking and web server |
| `mcz_decode.h`, `mcz_tables.h`, `mcz_emission.h`, `mcz_autotest.h` | **Stove protocol**, frame builder, check tables and startup verification |
| `page_web.h` | **Compressed** web page and installable app assets generated from `web/` by `outils/web_vers_h.py` |
| `ecran_lovyan.h` | LovyanGFX fallback display driver selected by `PILOTE_ESP_LCD 0`. Defaults to Espressif’s driver |
| `f_*.c`, `icones.h` | Generated fonts and icons. Avoid hand edits |
| `secrets.h` | Your OTA password, transmit permission and weather URL |
| `partitions.csv` | Flash layout with two OTA slots and a filesystem |

Two tasks run in parallel.

1. The **main loop** draws the LVGL interface, reads touch input, applies commands, runs the thermostat and schedules, and transmits RF frames.
2. The **network task** (`tache_reseau`) on the other core handles Wi-Fi, weather and the web server. A slow network or unresponsive API cannot freeze the display.

Web commands are **queued** and applied by the main loop in `appliquer_web2`, just like screen taps. All commands go through a single path to the radio.

## 2. Display and interface

- **LVGL 8.3** draws the interface. Espressif’s **`esp_lcd`** driver feeds the 800×480 panel using a **20-line bounce buffer** in internal memory, copies in slices and restarts the scan at frame boundaries. Together with the 120 MHz libraries (chapter 3, section 4), this prevents flicker and shifting. See [CrowPanel display](PIEGES.en.md#crowpanel-display).
- Five pages: **Accueil** (Home dashboard), **Poêle** (Stove remote), **Programmes** (Schedules), **Extérieur** (Outdoor) and **Réglages** (Settings). Subpages cover SLEEP, idle, screen off, Wi-Fi, Advanced, Diagnostics, History, Chart and Help.
- `rafraichir` reads current state and updates displayed values. Buttons change state and request a refresh.
- In **AUTO**, automatic fan sliders are grayed out with no handle because their levels follow the flame.
- **Screen off:** the backlight goes off at night. A tap wakes it for 10 seconds, 30 seconds or one minute and sends no other command.
- **Brightness** ranges from 100% to 1% via backlight PWM. Key beeps are optional.

## 3. RF transmission to the stove

| Stage | Location | Behavior |
|---|---|---|
| Verification | Startup | CC1101 should respond with `version 0x14`. The self-test calculates 12 known frames. Transmission stays blocked unless all pass |
| Build | `mcz_emission.h`, `mcz_tables.h` | Seven 12-bit blocks hold the remote **address** (`mcz_decode.h`), **state** (power, mode, flame, fans) and **check** calculated from the tables |
| Transmit | `radio_emettre` | 434.5 MHz OOK. The ESP32-S3 **RMT** peripheral generates microsecond-accurate pulses independently of the CPU and display. Each sent frame is logged |
| Calibration | Radio initialization | `MCSM0 = 0x14` enables automatic calibration. The stove did not respond without it in V1 |

Transmission safeguards

- **`EMISSION_AUTORISEE`** in `secrets.h` defaults to `false`. The board simulates commands without transmitting.
- On reboot, the board loads the saved state without sending a power-on or power-off command. The AUTO/ECO thermostat resumes silent regulation.
- A failed startup self-test blocks transmission even with `EMISSION_AUTORISEE true` and is logged.
- Thermostat and NO AIR maintenance frames are silent (action flag 0). Direct user commands make the stove beep.

## 4. AUTO and ECO thermostat

`radio_thermo` reproduces the rule measured on the original remote.

- Once per minute compare the **integer** part of the room temperature with the setpoint. Below setpoint, raise flame one level. Above it, lower one level (range 1–5).
- Resend the frame at least every 20 minutes, as the stove expects it.
- **ECO** shuts down after holding the setpoint for 20 minutes. It restarts at setpoint − 2 °C and at least five minutes after shutdown.
- **NO AIR** sets flame level 1 even in MAN, as on the original remote, and shuts off fans five minutes later. Other settings are locked. The previous flame level returns on exit.
- Without a recent valid sensor reading (`sonde_valide`), the thermostat **holds the last power level** and resends it every 20 minutes. ECO neither stops nor restarts the stove. MAN is independent of the sensor.

## 5. DHT22 temperature and humidity sensor

- `tache_dht` reads **IO20** every **five seconds** using the DHT22’s single-wire protocol. **IO19** supplies power. After two minutes without a response, the board logs the failure and cuts power for three seconds to reset the sensor.
- Reject temperatures outside −10 to 45 °C, humidity outside 0–100%, and jumps over 3 °C between readings. Use the **median of the last five readings** to suppress isolated outliers.
- Without a response, the screen shows `--.-` and the thermostat holds power as described above.
- The **sensor offset** in Settings adds a fixed adjustment to the display and thermostat temperature.
- **Humidity** appears next to temperature on the screen and web app.

## 6. Weekly schedules

- Up to **eight schedules**, each with a name, seven weekday checkboxes, start and end times (including overnight), MAN/AUTO/ECO mode, setpoint or flame level, and fan settings.
- `programmes_executer` checks schedules regularly. The board powers on with the selected settings at start time and powers off at end time. Only **transitions** count, so startup and list edits trigger nothing. No server, internet connection or phone is needed.
- Disable a schedule by unchecking it.
- Schedules are saved to `/prog.bin` and included in the backup (section 10). Scheduled starts appear as “Programme” in the log.

## 7. Action log

- Each entry records **time, type, value and source**, such as “Écran”, a device name (“Papa .23”), “Programme” or “Thermostat”.
- Types include power, flame, fans, setpoint, SLEEP, NO AIR, schedules and miscellaneous settings, and mode.
- Touchscreen and app filters are **Principal** (power and mode, default), **Réglages**, **Diag** and **Tout**.
- `/journal.bin` persists across restarts. Clear it from Advanced.
- Set the name in web Settings under “Cet appareil”. Without a name, the board uses the device type and last digits of its address.

## 8. Temperature chart

- Sample room temperature, outdoor temperature and setpoint every **five minutes**. Keep **seven days**, with views for **six hours, 24 hours or seven days**. Use *Courbe* on the screen or the icon next to *Ambiance* on the web.
- Store the readings in external **PSRAM** to leave internal RAM available for Wi-Fi.
- Save the chart to flash **every two hours** and before OTA. Sudden power loss can discard up to two hours of readings.

## 9. Networking

| Feature | Behavior |
|---|---|
| First connection | On request in Settings → Wi-Fi, the board creates **“MCZ-Poele”** for network and password selection. It closes after 10 minutes |
| Saved network | Reconnect automatically. After more than **five minutes** offline, restart to retry. Thermostat and schedules run while Wi-Fi is down |
| Watchdog | `esp_task_wdt` restarts after a stall over 20 seconds. Last reset reason appears under Advanced → Diagnostics |
| OTA | Wi-Fi firmware updates protected by `OTA_MDP` (chapter 6, section 8) |
| Weather | Four calls to the optional backyard station or your API, with short timeouts to avoid hanging (chapter 9) |
| Time | NTP with Paris timezone and daylight saving. The board’s clock battery keeps time across restarts. Time drives schedules, log and screen sleep |

## 10. Web app and API

The board serves `telecommande.html`, a single HTML, CSS and JavaScript file with no library dependencies. It calls this API.

| Endpoint | Method | Purpose |
|---|---|---|
| `/` | GET | Web page |
| `/api/etat` | GET | Stove state (power, mode, flame, fans, setpoint, temperature, humidity and more) |
| `/api/commande` | POST | Power, mode, flame, fan or NO AIR command |
| `/api/consigne` | POST | Setpoint |
| `/api/sleep` | POST | Shutdown time |
| `/api/prog` | GET / POST | Read or edit schedules |
| `/api/exterieur` | GET | Weather, air, UV and forecasts |
| `/api/reglages` | GET | Display settings (brightness and screen off) |
| `/api/nuit` | POST | Screen-off settings |
| `/api/info` | GET | Version, time, address, Wi-Fi, memory, radio and sensor status |
| `/api/journal` | GET | Log, filtered with `?g=0` to `3` |
| `/api/courbe` | GET | Chart readings for `?h=6`, `24` or `168` hours |
| `/api/sauvegarde` | GET | Download settings and schedule backup |
| `/api/restaurer` | POST | Restore a backup |
| `/api/redemarrer` | POST | Reboot the board |
| `/manifest.webmanifest`, `/sw.js`, `/icon-192.png`, `/icon-512.png`, `/apple-touch-icon.png` | GET | Home-screen app installation assets |

Espressif’s `esp_http_server` supports **four concurrent connections**, enough for my household (at most three people). The API has **no password**. Keep the board on your LAN and use a password-protected reverse proxy for remote access (chapter 8, section 2).

The web app offers a light, dark or automatic theme, device naming, log filters, an SVG temperature chart drawn by the app, settings export and import on PC or phone, built-in help and full-screen home-screen installation with an icon.

## 11. Persistent storage

Data is stored in **LittleFS**, which survives restart and OTA.

| File | Contents |
|---|---|
| `/reglages.bin` | Brightness, screen-off, beep, sensor offset and device names |
| `/etat.bin` | Last known mode, setpoint, flame and fan settings |
| `/prog.bin` | Weekly schedules |
| `/journal.bin` | Action log |
| `/courbe.bin` | Temperature chart |

A **backup** (section 10) combines settings and schedules in a file with a checksum. A damaged or wrong-type file is rejected without changing anything. History files (log and chart) are excluded.

## 12. Memory budget

The ESP32-S3 has limited **internal RAM**, and Wi-Fi needs it.

- Allocate large arrays (chart and buffers) in **PSRAM** with `heap_caps_malloc` and `MALLOC_CAP_SPIRAM`.
- Check free memory and the **largest free block** in Advanced → Diagnostics or `/api/info` under `av`. If a new feature substantially reduces free internal memory, move its large arrays to PSRAM.
- Compare these figures before and after each change.

## 13. Programming pitfalls

- Arduino generates function declarations automatically. Define a **struct used as a parameter** before the first function to avoid build errors.
- Web commands must always reach the radio through the queue (section 1).
- Interface timers run in the LVGL loop. Avoid blocking waits such as `delay`.
- After changing `telecommande.html`, rerun `outils/web_vers_h.py` to regenerate `page_web.h`, then rebuild.

Next: [12. Finished installation](12-resultat-final.en.md) · Back to the [README](../README.md)
