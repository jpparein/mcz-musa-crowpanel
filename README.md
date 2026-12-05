# MCZ Musa pellet stove touchscreen remote with 7-inch CrowPanel, ESP32-S3 and CC1101

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](README.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](README.fr.md)

![MCZ Musa V2 pellet stove remote with the smartphone app and the 7-inch wall-mounted touchscreen](docs/mcz-musa-v2.jpg)

[![Code license: MIT](https://img.shields.io/badge/code-MIT-blue)](LICENSE) [![Documentation license: CC BY 4.0](https://img.shields.io/badge/docs-CC%20BY%204.0-lightgrey)](LICENSE-DOCS.en.md) ![ESP32-S3](https://img.shields.io/badge/ESP32--S3-CrowPanel%207%22-E7352C) ![Arduino](https://img.shields.io/badge/Arduino-esp32%203.0.7-00979D?logo=arduino&logoColor=white) ![LVGL](https://img.shields.io/badge/LVGL-8.3-343839) ![Radio](https://img.shields.io/badge/radio-CC1101%20434.5%20MHz-orange) ![Tested on an MCZ Musa](https://img.shields.io/badge/tested-on%20MCZ%20Musa-brightgreen)

I built this controller for my **MCZ Musa Comfort Air 2.0 pellet stove**, which uses the MAX LCD remote at 434.5 MHz. This is v2 of my [original ESP32 pellet stove remote project](https://github.com/jpparein/mcz-musa-esp32-telecommande).

**[Start the tutorial](docs/00-avant-de-commencer.en.md)** · [See the finished installation](docs/12-resultat-final.en.md)

| My wall-mounted installation | Touchscreen home screen |
|---|---|
| <img src="docs/photos-carte/26-montage-final-mur.jpg" width="260" alt="CrowPanel in its wall bracket"> | <img src="docs/photos-ecran/25-ecran-accueil.jpg" width="460" alt="Touchscreen home screen"> |

## Why build a second version?

The first version worked, but using it when the router or internet went down was inconvenient. If the router failed, you had to connect a phone to the ESP32’s fallback Wi-Fi. That is straightforward for someone who knows the setup, but not for everyone at home. With V2, anyone can control the stove from the wall.

I chose a board that combines a **7-inch touchscreen and an ESP32**, with a radio module that costs a few euros. The touchscreen sends **RF commands directly to the stove**, so it remains **standalone** even if the router or internet goes down. It replaces the original remote and is easier to read and operate. Temperature, setpoint, flame, fan levels and weather are visible at a glance, and changing a setting takes a tap instead of repeated presses on small buttons.

You can still use a **phone or tablet** at home or away. During a home network outage, the **wall-mounted touchscreen keeps working**.

## How does it compare with the official MCZ Wi-Fi kit?

In December 2026 a retailer listed the official MCZ Wi-Fi and wiring kit for the Musa 2.0 Comfort Air (part 4015011) at **€499 including VAT** ([La Centrale du Poêle](https://www.lacentraledupoele.com/produit/18113-kit-wi-fi-mcz-musa-20-c-air)). I spent **€88.99** on V2: €69 for the board and €19.99 for the bracket. I reused the radio and sensor from V1. See the [cost breakdown](docs/12-resultat-final.en.md#cost). That is less than one fifth of the listed kit price.

| | MCZ Wi-Fi kit | This project |
|---|---|---|
| Price | €499 | **€88.99** (around €100 starting from scratch) |
| Wall-mounted touchscreen | No (stove module and app) | **Yes, 7 inches** |
| Phone control | Manufacturer’s app | App served by the board, at home and away |
| Works without a router or internet | Unspecified | **Yes, from the touchscreen** over direct RF |
| On-board thermostat and weekly schedules | Unspecified | **Yes** |
| Action log, temperature chart and backyard weather | Unspecified | **Yes** |
| Extensible | Closed manufacturer software | **Yes**, open source |
| Installation | Board and wiring fitted inside the stove | The board emulates the remote and requires no work inside the stove |

“Unspecified” means MCZ and its retailers advertise app-based remote control and give no details about these features for this kit.

## Complete build tutorial

Start with the original remote, **capture and decode its RF frames**, then build and install the firmware. The goal is to reproduce my setup using **your** stove and remote.

| CrowPanel touchscreen | Phone app | Outdoor tab |
|---|---|---|
| <img src="docs/photos-ecran/25-ecran-accueil.jpg" width="330" alt="CrowPanel home screen"> | <img src="docs/photos-web/poele-telephone-clair.png" width="230" alt="Phone app stove tab"> | <img src="docs/photos-web/exterieur-telephone-clair.png" width="230" alt="Outdoor weather tab"> |

## Features

### Stove control

- **Power on/off**, **flame** levels 1–5 and **three fans** (levels 0–5 or AUTO, which follows the flame).
- **MAN** lets you set the flame level. **AUTO** lets you set the temperature. **ECO** works like AUTO and shuts the stove down after 20 minutes at the setpoint, then restarts it 2 °C below the setpoint.
- **NO AIR** (moon icon) sets flame level 1 and stops the fans after five minutes for quieter operation overnight.
- **SLEEP** sets a shutdown time in 10-minute increments.
- The **on-board thermostat** reproduces the original remote’s AUTO and ECO rules. Without a recent sensor reading, it holds the last power level.
- The ESP32’s RMT peripheral transmits precisely timed RF commands. The stove beeps as it does with its original remote.
- A restart sends **no power-on or power-off command**. In AUTO and ECO, the thermostat resumes its settings silently.

### Weekly schedules

- Set up multiple schedules with days, start and stop times (including overnight), mode, setpoint or flame level, and fan settings.
- The board **runs schedules locally**, without a server, internet connection or phone.
- Edit the same schedules from the screen or web app, and disable a schedule without deleting it.

### Temperature and humidity

- The **DHT22** measures indoor temperature and humidity. The firmware filters outliers using the median of the last five readings.
- **Temperature offset** in 0.1 °C steps, retained after restart.
- **Automatic sensor reset** on a freeze, by cutting power for three seconds.
- **Temperature chart** for indoor temperature, outdoor temperature and setpoint over six hours, 24 hours or seven days, on the screen and web app.

### 7-inch touchscreen

- Five pages: **Accueil** (Home dashboard), **Poêle** (Stove remote), **Programmes** (Schedules), **Extérieur** (Outdoor) and **Réglages** (Settings).
- **Status bar** with messages such as “Poêle allumé, AUTO, flamme 1” (Stove on, AUTO, flame 1).
- Brightness from **100% to 1%**, with a separate night setting.
- **Idle behavior** returns to Home after an adjustable delay. The screen can turn off at night or during the day as well. A tap wakes it for 10 seconds, 30 seconds or one minute and sends no command.
- Optional **key beep**.
- **Action history** with filters for main events, settings, diagnostics or all.
- Built-in help explains the modes and **stove alarm codes** A01–A14 and SER.
- Stable picture without flicker or shifting.

### Web app for phones, tablets and PCs

- Served by the board, with Stove, Schedules, Outdoor, Settings and Help tabs.
- **Installable** on a phone’s home screen with a flame icon and full-screen display.
- **Remote access away from home** through a reverse proxy with HTTPS and a password. Home access needs no password.
- Automatic, light or dark **theme**.
- **Action log** shows who did what: touchscreen, phone name, schedule or thermostat.
- **Back up and restore** settings and schedules using a file.

### Optional outdoor weather

- The Outdoor tab displays data from my backyard weather station, [raspberry-pi-station-meteo](https://github.com/jpparein/raspberry-pi-station-meteo), built with a Raspberry Pi and sensors.
- Current conditions, humidity, pressure, **air quality**, sunrise and sunset, **UV**, **hourly** and **seven-day** forecasts.
- Without that station or an API in the same format (chapter 9), the tab is empty and the rest of the controller works normally.

### Reliability and maintenance

- Configure Wi-Fi **without editing code** using the “MCZ-Poele” network and setup page.
- Automatic Wi-Fi reconnection, watchdog, and internet time synchronization with battery backup.
- Password-protected **over-the-air firmware updates**.
- Settings, schedules, event log and chart survive a restart.
- **Diagnostics** show firmware version, free memory, chip temperature, boot count, last reset reason and Wi-Fi signal strength.

The [MCZ MAX LCD RF protocol reference](docs/PROTOCOLE.en.md) documents a protocol we had not found documented elsewhere.

## Tutorial chapters

| # | Chapter | What you will do |
|---|---|---|
| 0 | [Before you start](docs/00-avant-de-commencer.en.md) | Understand the design, safety and time required |
| 1 | [Hardware](docs/01-materiel.en.md) | Buy the parts and check what arrives |
| 2 | [Wiring](docs/02-cablage.en.md) | Solder or connect the CC1101 and sensor |
| 3 | [Tools and compilation](docs/03-outils-et-compilation.en.md) | Install Arduino CLI and libraries, and apply the flicker fix |
| 4 | [Capture RF frames](docs/04-capturer-les-trames.en.md) | Find the frequency and record **your** remote |
| 5 | [Decode and verify](docs/05-decoder-et-verifier.en.md) | Read the remote address and verify the check tables |
| 6 | [Firmware setup](docs/06-firmware.en.md) | Configure, compile, upload and connect to Wi-Fi |
| 7 | [First transmissions](docs/07-premieres-emissions.en.md) | Test one stove function at a time |
| 8 | [Everyday use](docs/08-utilisation.en.md) | Use the screen, app, schedules and updates |
| 9 | [Further customization](docs/09-aller-plus-loin.en.md) | Add weather, back up settings and change the interface |
| 10 | [Troubleshooting](docs/10-depannage.en.md) | Find out what to check when something goes wrong |
| 11 | [Software internals](docs/11-fonctions-logicielles.en.md) | Explore the RF, thermostat, schedules, log, chart, API and memory |
| 12 | [Finished installation](docs/12-resultat-final.en.md) | See wall and app photos, cost and timing |

For the technical background, see the [protocol reference](docs/PROTOCOLE.en.md) and [lessons learned](docs/PIEGES.en.md) on radio, protocol, display and networking.

## Repository layout

| Directory | Contents |
|---|---|
| `firmware/capture_trames/` | Receive-only tool to sweep frequencies, record and decode the remote |
| `firmware/interface_v2/` | Complete firmware with touchscreen, radio, thermostat, schedules and web server |
| `firmware/lv_conf.h` | LVGL graphics library configuration |
| `firmware/test_minimal/`, `test_ecran/` | Two small sketches to check the board before installing the firmware |
| `analyse/` | Python scripts for capture decoding, linearity testing and check-table generation |
| `outils/` | Serial logging and web page compression tools |
| `docs/` | Tutorial, protocol, photos and example raw captures |

## Testing status

- RF transmission, AUTO, ECO, NO AIR and schedules were tested on **one MCZ Musa Comfort Air 2.0**, my own stove.
- Compatibility with other models or remote generations has yet to be tested. Chapter 5 explains how to check yours before transmitting.
- The capture tool (`firmware/capture_trames`) adapts the method from the original ESP32 version. It compiles for the CrowPanel and its **first real capture on the board is still to be confirmed**. See [troubleshooting](docs/10-depannage.en.md).

## Safety notice

A pellet stove is a heating appliance. **Be present** for each initial test, test one function at a time, and do not let an automation start the stove unattended until thoroughly tested. This is a personal reverse-engineering project on my own equipment, unaffiliated with MCZ. “MCZ”, “Musa”, “Club” and “MAX LCD” belong to their respective owners and identify compatible equipment. There is no warranty. Use at your own risk.

## How I made this project

This is my project, on my stove and hardware. I chose the features and architecture, recorded the RF captures, tested on the stove and performed **all real-world validation**.

I used Claude Code (Anthropic’s AI assistant) to help with some tasks.

The [first version](https://github.com/jpparein/mcz-musa-esp32-telecommande), with a standard ESP32 and Raspberry Pi, is still available.

## Licenses

- Code (`firmware/`, `analyse/`, `outils/`) is under the **MIT** license. See [LICENSE](LICENSE).
- Documentation and photos (`docs/` and this README) are under **CC BY 4.0**. See [LICENSE-DOCS.en.md](LICENSE-DOCS.en.md).

Please credit **Jean-Philippe PAREIN** (GitHub: jpparein) and link to this repository.
