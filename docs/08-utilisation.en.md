# 8. Everyday use

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](08-utilisation.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](08-utilisation.md)

This chapter covers the touchscreen first, then the web app. See [chapter 11](11-fonctions-logicielles.en.md) for software internals.

## 1. Touchscreen

The bottom bar selects **Accueil** (Home), **Poêle** (Stove), **Programmes** (Schedules), **Extérieur** (Outdoor) and **Réglages** (Settings). The **time** is at the top left of each page.

### 1.1 Home dashboard

<img src="photos-ecran/25-ecran-accueil.jpg" width="560" alt="CrowPanel home screen">

*Figure 8.1. Stove state at the top (“Poêle allumé - AUTO - flamme 1” here), room temperature, setpoint and humidity in the center. **Courbe** opens the chart.*

This is the idle page. Tap **Courbe** for room and outdoor temperatures and the setpoint over **6 hours, 24 hours or 7 days**. Readings are taken every five minutes and saved every two hours so the chart survives restarts.

### 1.2 Stove remote

<img src="photos-ecran/10-ecran-poele-auto.jpg" width="560" alt="Stove screen in AUTO mode">

*Figure 8.2. In AUTO, fans V1 and V3 are automatic. Their sliders are grayed out and have no handle. V2 is off (0).*

| Control | Effect |
|---|---|
| **Power** | Turns the stove on or off |
| **MAN** | Set the **flame** from 1 to 5 |
| **AUTO** | Set the **temperature**. Power adjusts one level per minute |
| **ECO** | Works like AUTO. The stove shuts down after 20 minutes at setpoint and restarts 2 °C below it |
| **Fans V1–V3** | 0–5, or **A** to follow the flame automatically |
| **NO AIR** (moon icon) | Flame 1 and fans off after five minutes. Other settings are locked |
| **SLEEP** | Sets a **shutdown time** in 10-minute increments |

For normal heating, select AUTO, set all three fans to **A** and choose a setpoint. Low fan levels limit the flame and the room heats poorly. Level 5 is noisy.

### 1.3 Schedules

Set multiple weekly schedules with **days**, **start and end time** (including overnight), **mode**, **setpoint** or **flame**, and **fans**. The board runs them without a server or internet connection. Disable a schedule by unchecking it. The web app shows the same list (figure 8.6).

### 1.4 Outdoor

<img src="photos-ecran/13-ecran-exterieur.jpg" width="560" alt="Outdoor weather screen">

*Figure 8.3. Current temperature and sky conditions, hourly forecast (14:00–20:00 here), seven-day outlook and chance of rain.*

This page reads my [backyard weather station](https://github.com/jpparein/raspberry-pi-station-meteo) or a compatible API ([chapter 9](09-aller-plus-loin.en.md)). Without one, this page stays empty and the rest of the system works normally.

### 1.5 Settings

<img src="photos-ecran/14-ecran-reglages.jpg" width="560" alt="Settings screen">

*Figure 8.4. The **?** at the top right opens help explaining the stove modes.*

| Section | Contents |
|---|---|
| Luminosité (Brightness) | 100% down to **1%** |
| Veille écran (Screen sleep) | Idle delay before returning Home. Screen off at night, optionally also during the day. A tap wakes it for 10 seconds, 30 seconds or one minute and sends no command |
| Bip des touches (Key beep) | Optional beep on each press |
| Correction sonde (Sensor offset) | Adds a correction of −5 to +5 °C with **−** and **+** in 0.1 °C steps. Survives restart. Compare with a separate thermometer after a few hours |
| Wi-Fi | Network and **board address** to open on a phone, plus reconnection settings |
| Avancé (Advanced) | Version, restart, **diagnostics** (free memory, chip temperature, boot count and last reset reason), and **history** |

History records what happened, when and who initiated it. Filters are **Principal** (power and mode, default), **Réglages** (Settings), **Diag** and **Tout** (All).

## 2. Web app

Open `http://BOARD-ADDRESS/` on a phone, tablet or PC. Find the address under **Réglages → Wi-Fi**. The bottom tabs are Stove, Schedules, Outdoor, Settings and Help. Layout adapts to the device and the light or dark theme.

**Install as an app** for the flame icon and full-screen view. In Android Chrome, select **⋮ → Install app** or **Add to Home screen**. In iPhone Safari, use **Share → Add to Home Screen**. The phone displays the board’s current state without keeping a separate copy.

**Away from home**, keep the board off the public internet because an exposed board would let anyone start the stove. My setup uses **Nginx Proxy Manager** on a Raspberry Pi, DuckDNS, a Let’s Encrypt HTTPS certificate and a **password**. At home the local network is allowed without a password. In Nginx Proxy Manager create a *Proxy Host* targeting `http://BOARD-ADDRESS:80`, an *Access List* with a user and an allow rule for your subnet (e.g. `192.168.1.0/24`, with *Satisfy Any*), and an SSL certificate with *Force SSL*. The installed Android app prompts for the password and remembers it. The iPhone home-screen app does not show the server’s password prompt, so use a **Safari bookmark** outside the home.

### 2.1 Stove

| Phone | Tablet |
|---|---|
| <img src="photos-web/poele-telephone-sombre.png" width="230" alt="Stove tab on phone"> | <img src="photos-web/poele-tablette-clair.png" width="420" alt="Stove tab on tablet"> |

*Figure 8.5. The on-screen remote matches the board. The chart icon next to “Ambiance” opens the temperature history.*

Use **−** and **+** for setpoint in AUTO/ECO or flame in MAN. **MAN, AUTO and ECO** select a mode. **VENTILO** selects a fan and the **moon** activates NO AIR. Each command is logged with the sending device’s name.

### 2.2 Schedules

| Phone | Tablet |
|---|---|
| <img src="photos-web/programmes-telephone-clair.png" width="230" alt="Schedules on phone"> | <img src="photos-web/programmes-tablette-sombre.png" width="420" alt="Schedules on tablet"> |

*Figure 8.6. Three example schedules, one disabled. Use **Modifier** to edit and **Ajouter un programme** to add one.*

Edits sync with the board’s touchscreen schedule list.

### 2.3 Outdoor

| Phone | Tablet |
|---|---|
| <img src="photos-web/exterieur-telephone-clair.png" width="230" alt="Outdoor weather on phone"> | <img src="photos-web/exterieur-tablette-sombre.png" width="420" alt="Outdoor weather on tablet"> |

*Figure 8.7. Current conditions, humidity, pressure, air quality, sun, UV and hourly and seven-day forecasts.*

### 2.4 Settings, device name, log and backup

| Top of page | Log and backup |
|---|---|
| <img src="photos-web/reglages-telephone-clair.png" width="230" alt="Top of Settings tab"> | <img src="photos-web/reglages2-telephone-sombre.png" width="230" alt="Settings log and backup"> |

*Figure 8.8. Left: theme and board status (version, address, Wi-Fi, radio, sensor). Right: filterable log with each action’s source, and settings backup.*

- **Theme:** automatic, light or dark.
- **Device name** under “Cet appareil” appears in the log (e.g. “Papa .23”). If left blank, the board guesses the phone type.
- **Log:** same filters as the touchscreen (Principal, Réglages, Diag, Tout).
- **Backup:** *Exporter* downloads settings and schedules. *Importer* restores them, for example on a replacement board. Invalid files are rejected without applying changes.

### 2.5 Help

| Phone | Tablet |
|---|---|
| <img src="photos-web/aide-telephone-clair.png" width="230" alt="Help on phone"> | <img src="photos-web/aide-tablette-sombre.png" width="420" alt="Help on tablet"> |

*Figure 8.9. The Help tab explains MAN, AUTO and ECO, as on the touchscreen.*

## 3. Updates and maintenance

- See [OTA updates in chapter 6](06-firmware.en.md#8-wi-fi-updates-ota).
- The watchdog restarts the board if the firmware stalls for over 20 seconds. The log shows restarts and reasons under Settings → Advanced.
- After more than five minutes without Wi-Fi, the board restarts to reconnect. Thermostat and schedules run while Wi-Fi is down.
- Back up `secrets.h` and your capture `journal.txt` with the address and check tables. Export settings and schedules using the backup feature in section 2.4.

Next: [9. Further customization](09-aller-plus-loin.en.md)
