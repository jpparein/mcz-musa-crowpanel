# 9. Further customization

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](09-aller-plus-loin.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](09-aller-plus-loin.md)

## Optional Outdoor tab

The Outdoor tab can show data from my [backyard weather station](https://github.com/jpparein/raspberry-pi-station-meteo), built with a Raspberry Pi and sensors. The board reads it directly. Any matching API also works. Set the following in `secrets.h`.

```cpp
#define METEO_URL "http://192.168.1.50/meteo/api.php"
```

The board makes four calls with a 1.5-second connect and a three-second read timeout, so an unavailable API does not hang the board.

| Request | Expected JSON |
|---|---|
| `METEO_URL?action=current` | Temperature, humidity and more |
| `METEO_URL?action=pressure` | Pressure, one-hour and 24-hour changes |
| `METEO_URL?action=air_quality` | Air-quality index, PM2.5, PM10 and level |
| `METEO_URL?action=forecast` | **Hourly** (`time`, `temp`, `pprob`, `code`, `uv`) and **seven-day** forecasts (`date`, `max`, `min`, `code`, `pprob`, `sunrise`, `sunset`) |

The `code` field uses Open-Meteo’s numeric **WMO** codes: 0–1 sun, 2 partly cloudy, 3 overcast, 45–48 fog, 51–67 and 80–82 rain or drizzle, 71–77 and 85–86 snow, and 95 or higher thunderstorms. Without `METEO_URL`, the Outdoor tab stays empty and everything else still works. For another data source, use a small PHP or Python adapter that returns the same format.

| Outdoor weather on phone | Outdoor weather on tablet |
|---|---|
| <img src="photos-web/exterieur-telephone-clair.png" width="230" alt="Outdoor weather on phone"> | <img src="photos-web/exterieur-tablette-clair.png" width="330" alt="Outdoor weather on tablet"> |

## Customize the web page

The HTML, CSS and JavaScript are in one file, `firmware/interface_v2/web/telecommande.html`. After editing, regenerate `page_web.h` from the repository root, then rebuild and upload as in chapter 6. The board serves the compressed page, about 25 KB.

```powershell
python outils\web_vers_h.py     # from the repository root: compresses the page into page_web.h
```

Board API endpoints for your own app

| Endpoint | Method | Purpose |
|---|---|---|
| `/api/etat` | GET | Stove mode, flame, fans, setpoint and temperature |
| `/api/commande` | POST | Send a command |
| `/api/consigne`, `/api/nuit`, `/api/sleep` | POST | Setpoint, NO AIR and SLEEP |
| `/api/prog` | GET / POST | Weekly schedules |
| `/api/reglages` | GET | Settings |
| `/api/exterieur` | GET | Weather data |
| `/api/info`, `/api/journal`, `/api/courbe` | GET | Board information, log and temperature chart |
| `/api/sauvegarde`, `/api/restaurer` | GET, POST | Back up and restore settings and schedules |
| `/api/redemarrer` | POST | Reboot the board |

> The API is unauthenticated and intended for the home network. Use a password-protected reverse proxy for remote access (see [chapter 8, section 2](08-utilisation.en.md#2-web-app)).

## Customize the touchscreen

`interface_v2.ino` draws the screen with LVGL 8, using accented fonts in `f_*.c` and icons in `icones.h`.

- Use characters included in those fonts. Em dashes `—`, curly apostrophes `’` and the ellipsis character `…` show up as squares.
- Keep display operations on **one thread**. Network commands go through a queue to the display loop.

## Future ideas

- **Phone alerts** for a lost sensor, ECO shutdown or board reboot, via ntfy or Telegram. Keep notification tokens out of the repository.
- **On-board login page** so an iPhone home-screen app also works away from home, where iOS currently hides the reverse proxy’s password prompt.

## Share your results

If you try another stove model or remote generation, open an issue with the exact models, the `lin.py` result and what worked or failed.

Next: [10. Troubleshooting](10-depannage.en.md)

See [chapter 11 for firmware internals](11-fonctions-logicielles.en.md).
