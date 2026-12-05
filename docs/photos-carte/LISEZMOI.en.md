# CrowPanel Advance 7-inch board photos (V1.5, DIS02170A-1)

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](LISEZMOI.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](LISEZMOI.md)

My photos of the back of the board for reference when wiring it.

| File | Contents |
|---|---|
| 01-carte-entiere-dos.jpg | Entire back of the board, rotated 90 degrees |
| 02-wireless-module-J9-J11.jpg | Two rows of seven holes, J9 (top) and J11 (bottom), with pin labels |
| 03-prises-UART0-UART1-I2C.jpg | White connectors UART0-OUT, UART1-OUT (DHT22), I2C-OUT and buzzer |
| 04-interrupteur-S1S0-UART0-IN-USB.jpg | S1 S0 Function Select switch, UART0-IN and USB-5V-IN |
| 05-haut-gauche-micro-TF-SPK-pile-BAT.jpg | RESET/BOOT buttons, microphone, TF slot, speaker, CR1220 cell and battery |

## Wiring verified with a multimeter

Left hole 5 supplies 3.3 V. Left hole 7 supplies 5 V.

Left row (J9), top to bottom: 1 IO20, 2 IO5, 3 IO4, 4 IO6, 5 3V3, 6 GND, 7 5V.  
Right row (J11), top to bottom: 1 IO19, 2 IO16, 3 IO15, 4 NC, 5 IO2, 6 IO8, 7 NC.

| CC1101 | Board |
|---|---|
| VCC | Left 5 (3V3) |
| GND | Left 6 |
| SCK | Left 2 (IO5) |
| MISO | Left 3 (IO4) |
| MOSI | Left 4 (IO6) |
| GDO0 | Right 5 (IO2) |
| CSN | Right 6 (IO8) |

Never connect the CC1101 to the 5 V hole (left 7).

The UART1-OUT connector is labeled IO19-RX1, IO20-TX1, 3V3, GND. Connect DHT22 data to IO20-TX1, + to IO19-RX1 so the board can power-cycle the sensor if it freezes, and − to GND.

Set S1 S0 to `0 1` (WM, wireless module).

[Wiring diagram](../schema-simple.png).
