# Photos de la carte CrowPanel Advance 7" (V1.5, DIS02170A-1)

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](LISEZMOI.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](LISEZMOI.md)

Mes photos, dos de la carte, pour guider le cablage.

| Fichier | Contenu |
|---|---|
| 01-carte-entiere-dos.jpg | Vue d'ensemble du dos (carte tournee a 90 degres) |
| 02-wireless-module-J9-J11.jpg | Les deux rangees de 7 trous J9 (haut) et J11 (bas) + tableau des noms de broches |
| 03-prises-UART0-UART1-I2C.jpg | Prises blanches UART0-OUT, UART1-OUT (DHT22), I2C-OUT, buzzer |
| 04-interrupteur-S1S0-UART0-IN-USB.jpg | Interrupteur "Function Select" S1 S0, UART0-IN, port USB-5V-IN |
| 05-haut-gauche-micro-TF-SPK-pile-BAT.jpg | Boutons RESET/BOOT, micro, fente TF, haut-parleur, pile CR1220, batterie |

## Branchement retenu (vérifié au multimètre : trou 5 gauche = 3,3 V, trou 7 gauche = 5 V)

Rangee GAUCHE (J9), de haut en bas : 1 IO20, 2 IO5, 3 IO4, 4 IO6, 5 3V3, 6 GND, 7 5V.
Rangee DROITE (J11), de haut en bas : 1 IO19, 2 IO16, 3 IO15, 4 NC, 5 IO2, 6 IO8, 7 NC.

| CC1101 | Carte |
|---|---|
| VCC | gauche 5 (3V3) |
| GND | gauche 6 |
| SCK | gauche 2 (IO5) |
| MISO | gauche 3 (IO4) |
| MOSI | gauche 4 (IO6) |
| GDO0 | droite 5 (IO2) |
| CSN | droite 6 (IO8) |

Ne jamais brancher le CC1101 sur le trou 5V (gauche 7).

DHT22 : prise UART1-OUT (ordre ecrit : IO19-RX1, IO20-TX1, 3V3, GND) : données sur IO20-TX1, + sur IO19-RX1 (pour que la carte puisse couper la sonde si elle se fige), - sur GND.

Interrupteur S1 S0 : doit etre sur `0 1` (WM, module sans fil).

Schema : ../schema-simple.png
