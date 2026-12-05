# 2. Wiring

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](02-cablage.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](02-cablage.md)

**Disconnect power while wiring the board.**

## 1. S1 S0 switch

Set the rear Function Select switch to **S1 = 0, S0 = 1** (WM, wireless module). This connects J9 and J11 to the ESP32 pins.

<img src="photos-carte/04-interrupteur-S1S0-UART0-IN-USB.jpg" width="420" alt="S1 S0 switch">

*Figure 2.1. Set the rear Function Select switch to S1 = 0, S0 = 1.*

## 2. CC1101 on J9 and J11

The holes are numbered top to bottom with the board oriented as shown.

- **Left row (J9):** 1 IO20, 2 IO5, 3 IO4, 4 IO6, **5 3V3**, 6 GND, **7 5V**
- **Right row (J11):** 1 IO19, 2 IO16, 3 IO15, 4 NC, 5 IO2, 6 IO8, 7 NC

| CC1101 pin | Board hole | Signal |
|---|---|---|
| **VCC** | J9 hole **5** | 3.3 V |
| **GND** | J9 hole 6 | Ground |
| **SCK** | J9 hole 2 | IO5 |
| **MISO** (SO) | J9 hole 3 | IO4 |
| **MOSI** (SI) | J9 hole 4 | IO6 |
| **GDO0** | J11 hole 5 | IO2 |
| **CSN** | J11 hole 6 | IO8 |
| GDO2 | Unconnected | Unused |

> **Never connect the CC1101 to 5 V (J9 hole 7).** It uses 3.3 V only and 5 V would destroy it. Before connecting the module, power the bare board and use a multimeter to confirm 3.3 V on J9 hole 5 and 5 V on hole 7.

| J9 and J11 holes | Simplified wiring diagram |
|---|---|
| <img src="photos-carte/02-wireless-module-J9-J11.jpg" width="330" alt="J9 and J11 holes"> | <img src="schema-simple.png" width="330" alt="Simplified wiring diagram"> |

*Figure 2.2. J9 and J11 on the left, simplified wiring diagram on the right.*

The printed pin labels are next to the holes. J9 is on the left and J11 on the right. Each is numbered 1–7 from top to bottom.

<img src="photos-carte/23-tableau-broches-j9-j11.jpg" width="300" alt="Printed J9 and J11 pin labels">

*Figure 2.3. Printed pin labels. Never connect the CC1101 to the last J9 hole, which supplies 5 V.*

See the [detailed wiring diagram](schema-branchement.png). CC1101 pins are numbered 1–8, starting at the lower left on the chip side.

| CC1101 pinout | Wire table from the first version |
|---|---|
| <img src="photos/cablage/cc1101-cablage-annote.jpg" width="330" alt="CC1101 pins"> | <img src="photos/cablage/tableau-des-fils.png" width="330" alt="Wire table"> |

The completed wiring shows the CC1101 on J9/J11 and the DHT22 covered in section 3.

<img src="photos-carte/06-cablage-termine-dos.jpg" width="640" alt="Completed wiring from the rear">

*Figure 2.4. CC1101 and antenna on J9/J11, DHT22 on UART1-OUT.*

<img src="photos-carte/07-cablage-cc1101-gros-plan.jpg" width="420" alt="CC1101 and wires">

*Figure 2.5. CC1101 and its seven Dupont wires at the module end.*

### Tips

- **Secure all wires** with tape, hot glue or solder. A loose wire or wrong pin can cause constant RF noise and unreadable captures.
- Keep the **antenna** clear of large metal surfaces. My setup reached the stove through walls at 7 m. The original remote is easier to capture from under 2 m.
- **Restart the board** whenever you reconnect the CC1101.
- For **wall mounting**, Dupont connectors extend beyond the board. A clamp-style tablet bracket leaves room at the sides. Wrap connectors with electrical tape to keep them from being pulled loose.

<img src="photos-carte/24-profil-fils-dupont.jpg" width="240" alt="Dupont connectors extending past the board">

*Figure 2.6. Side view showing the overhanging Dupont connectors.*

My Lucrave short wall bracket (€19.99, chapter 1) grips the two short sides without touching the screen. The antenna projects upward, USB power runs to a wall outlet and the DHT22 hangs below.

<img src="photos-carte/26-montage-final-mur.jpg" width="360" alt="Board installed in its wall bracket">

*Figure 2.7. Finished wall installation.*

> Mounting the sensor just below the board keeps everything in one spot. On my setup its temperature is close to the original remote’s reading. The screen and chip generate some heat. After readings stabilize, compare with a separate thermometer and use the sensor offset controls (− and + in 0.1 °C steps) under Settings. The offset survives a restart.

## 3. DHT22 sensor

The white **UART1-OUT** connector is labeled IO19-RX1, IO20-TX1, 3V3, GND.

| DHT22 | UART1-OUT connector |
|---|---|
| `+` (VCC) | **IO19-RX1** |
| `OUT` (data) | **IO20-TX1** |
| `-` (GND) | GND |

<img src="photos-carte/03-prises-UART0-UART1-I2C.jpg" width="420" alt="UART1-OUT connector">

*Figure 2.8. The sensor connects to UART1-OUT.*

<img src="photos-carte/08-dht22-branche.jpg" width="420" alt="Wired DHT22 sensor">

*Figure 2.9. DHT22 with three wires. The photo shows + on 3V3. Use IO19.*

Mount the sensor **below the board**, away from direct sun and the stove’s airflow, then set the offset as above. Without a valid reading, the display shows `--.-`, AUTO and ECO hold the last power level and MAN works normally.

> **Why connect `+` to IO19?** A DHT22 can freeze and may need a power cycle. Mine once went silent overnight and once froze for several hours on V1. It draws about 1.5 mA. With IO19 supplying power, the board cuts it for three seconds after two minutes without a response. The log records “Sonde muette (ligne haute ou basse), courant coupé 3 s” and then “Sonde revenue après … échecs” when it recovers. With `+` on 3V3, readings work but a frozen sensor needs to be unplugged. The firmware also ignores outliers and displays `--.-` when the sensor stops responding.

## 4. Verification

Chapter 4 checks the CC1101 (expected response `version 0x14`). Chapter 6 checks that the sensor temperature appears on the screen.

Next: [3. Tools and compilation](03-outils-et-compilation.en.md)
