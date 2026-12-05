# 1. Hardware

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](01-materiel.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](01-materiel.md)

## Shopping list

| Qty | Item | Notes |
|---|---|---|
| 1 | **Elecrow CrowPanel Advance 7-inch** (ESP32-S3 N16R8, 800×480 IPS touchscreen, DIS02170A) | My board is **V1.5** with 16 MB flash and 8 MB PSRAM. |
| 1 | **433 MHz CC1101 module with antenna** (E07-M1101D or equivalent) | Check the frequency and antenna. Use **3.3 V only**. |
| 7 | Female-to-female Dupont wires or soldered wires | Loose wires create RF noise. Secure them with tape, hot glue or solder. |
| 1 | **DHT22** sensor (three-pin module) | For AUTO and ECO. I mount it below the board and use the sensor offset in Settings to compensate for heat from the display. |
| 1 | **5 V USB power supply**, 2 A recommended (1 A minimum) | Connect to USB-5V-IN. |
| 1 | USB data cable | For the initial upload. |
| — | **Original MAX LCD remote** | Required to capture the address and check frames. |
| 1 | Optional **clamp-style tablet wall bracket** | Mine is Lucrave’s aluminum 360° iPad mount for 4.7–13-inch tablets (Amazon, short wall mount, €19.99). Its aluminum base screws to the wall, and the adjustable clamps hold the two short sides of the board. See chapter 2. |

I paid €69 for the CrowPanel and €19.99 for the bracket. The CC1101, DHT22 and wires each cost a few euros. See the [cost breakdown](12-resultat-final.en.md#cost).

| Wall bracket (aluminum base, 360° joint) | Dimensions |
|---|---|
| <img src="photos/materiel/support-lucrave-base.jpg" width="300" alt="Lucrave aluminum wall bracket"> | <img src="photos/materiel/support-lucrave-dimensions.jpg" width="300" alt="Lucrave bracket dimensions"> |

*Figure 1.1. My bracket (photos from Amazon seller Lucrave).*

> **Display stability.** The CrowPanel Advance 7-inch is good value, but its display takes tuning. It reads continuously from relatively slow external memory, and stock settings can cause flicker or shift the menu bar back to the top. The settings in this repository fix both problems after extensive testing. Budget extra time if starting from scratch. See [CrowPanel display lessons](PIEGES.en.md#crowpanel-display).

## Hardware photos

| MAX LCD remote | CC1101 with antenna | Underside of the CC1101 |
|---|---|---|
| <img src="photos/telecommande/telecommande-mcz-max-lcd.jpg" width="230" alt="MAX LCD remote"> | <img src="photos/materiel/cc1101-avec-antenne.jpg" width="230" alt="CC1101 with antenna"> | <img src="photos/materiel/cc1101-vu-de-dessous.jpg" width="230" alt="Underside of the CC1101"> |

## Rear of the CrowPanel Advance 7-inch board

| Overview | J9 and J11 rows |
|---|---|
| <img src="photos-carte/01-carte-entiere-dos.jpg" width="330" alt="Rear of the board"> | <img src="photos-carte/02-wireless-module-J9-J11.jpg" width="330" alt="J9 and J11 holes"> |

Locate **USB-5V-IN** for power and programming, the **S1 S0** Function Select switch, the two seven-hole rows **J9** and **J11** for the CC1101, and **UART1-OUT** for the DHT22.

## Check the board before continuing

1. Power it through USB-5V-IN. The Elecrow factory program should appear. If the screen stays dark, check the USB cable and power supply.
2. **Back up the factory firmware** following Elecrow’s documentation if you want to restore it later. I backed mine up.

Next: [2. Wiring](02-cablage.en.md)
