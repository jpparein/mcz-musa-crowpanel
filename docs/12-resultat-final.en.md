# 12. Finished installation

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](12-resultat-final.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](12-resultat-final.md)

Here is the completed setup: a wall-mounted board in my living room, touchscreen control for the stove and the web app on our phones.

## Wall mount

<img src="photos-carte/26-montage-final-mur.jpg" width="420" alt="CrowPanel on the wall under a clock alongside shelves">

*Figure 12.1. The board is held by a clamp-style bracket. The CC1101 antenna sticks out above, the USB lead runs down to an outlet and the DHT22 hangs below. The clock and shelves give a sense of scale. The 7-inch display shows an image around 15 × 9 cm.*

## Touchscreen pages

| Home | Stove |
|---|---|
| <img src="photos-ecran/25-ecran-accueil.jpg" width="400" alt="Home screen"> | <img src="photos-ecran/10-ecran-poele-auto.jpg" width="400" alt="Stove screen"> |
| **Outdoor** | **Settings** |
| <img src="photos-ecran/13-ecran-exterieur.jpg" width="400" alt="Outdoor screen"> | <img src="photos-ecran/14-ecran-reglages.jpg" width="400" alt="Settings screen"> |

*Figure 12.2. Touchscreen pages on the wall. See [chapter 8](08-utilisation.en.md) for each page.*

## Phone app

| Stove | Schedules | Outdoor |
|---|---|---|
| <img src="photos-web/poele-telephone-clair.png" width="230" alt="Stove tab"> | <img src="photos-web/programmes-telephone-clair.png" width="230" alt="Schedules tab"> | <img src="photos-web/exterieur-telephone-clair.png" width="230" alt="Outdoor tab"> |

*Figure 12.3. The web app is served by the board. Install it with an icon on the phone’s home screen and use it away from home as described in chapter 8, section 2.*

## Cost

What I paid for this second version

| Item | Price paid |
|---|---|
| Elecrow CrowPanel Advance 7-inch (DIS02170A), Amazon | **€69.00** |
| Lucrave short wall bracket, Amazon | **€19.99** |
| CC1101 radio module with antenna, DHT22 and Dupont wires | €0, reused from V1 |
| USB 5 V 2 A power supply | €0, reused a charger |
| **Total** | **€88.99** |

If starting from scratch, add a few euros each for the CC1101, DHT22 and wires. My entire first version including the ESP32 was €15–20. Expect **around €100** in total.

## Time required

Allow **about a day of work** for wiring, tools, capture and firmware, then **a few days of observation** to validate the thermostat and schedules. See the [time breakdown](00-avant-de-commencer.en.md#time-needed).

Stabilizing the CrowPanel display from scratch took me much longer. The firmware already includes the corrections described in the [display notes](PIEGES.en.md#crowpanel-display).

## Everyday operation

- Control power, modes, flame, fans, NO AIR and SLEEP from the **wall, phone or tablet**, as with the original remote.
- The **on-board thermostat** adjusts the stove to room temperature in AUTO and ECO.
- **Weekly schedules** run without a server or internet connection.
- The **log** records who did what and when.
- The **screen turns off at night** and wakes on touch.

Back to the [README](../README.md)
