# 4. Capture frames from your remote

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](04-capturer-les-trames.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](04-capturer-les-trames.md)

Record what **your** remote sends, identify its **address** and collect enough samples to verify the frame-building rules.

The `firmware/capture_trames` sketch only listens and displays results. For 434.5 MHz, OOK, biphase mark and the 12-bit blocks, see sections 1–3 of the [RF protocol](PROTOCOLE.en.md).

| MAX LCD remote | Display on | Backlight |
|---|---|---|
| <img src="photos/telecommande/telecommande-mcz-max-lcd.jpg" width="200" alt="MAX LCD"> | <img src="photos/telecommande/telecommande-mcz-allumee.jpg" width="200" alt="Display on"> | <img src="photos/telecommande/telecommande-mcz-retroeclairage.jpg" width="200" alt="Backlight"> |

## 1. Upload the receiver sketch

```powershell
cd firmware\capture_trames
arduino-cli compile --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=huge_app,FlashMode=qio120,UploadSpeed=115200" --build-path C:\ard\build_capture .
arduino-cli upload -p COM6 --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=huge_app,FlashMode=qio120,UploadSpeed=115200" --input-dir C:\ard\build_capture
arduino-cli monitor -p COM6 -c baudrate=115200
```

The sketch includes `../interface_v2/mcz_decode.h`. Keep the directories in their original positions.

The touchscreen stays dark. Look for the following in the serial monitor.

```
=== Capture des trames MCZ : ecoute seule, aucune emission ===
CC1101 : partnum 0x00, version 0x14 -> OK
Ecoute a 434.50 MHz, seuil -70 dBm. Appuyez sur une touche de la telecommande.
```

If you see `PAS DE REPONSE : verifiez le cablage`, recheck [wiring](02-cablage.en.md): S1 S0 at `0 1`, VCC on J9 hole 5, CSN on J11 hole 6, and the MISO/MOSI connections. **Restart** the board afterward.

## 2. Find the frequency if unknown

MAX LCD manuals specify **434.5 MHz**. Check it because many devices use 433.92 MHz.

1. Place the remote 20–50 cm from the antenna.
2. Enter `SCAN` in the monitor.
3. **Press a button repeatedly** (for example flame + then −) during the 25-second sweep. The board listens for 600 ms per 50 kHz step from 433.00 to 435.00 MHz.
4. The board reports the strongest frequency.

```
434.45 MHz : -88 dBm
434.50 MHz : -41 dBm <<<
434.55 MHz : -85 dBm
Meilleure frequence : 434.50 MHz (-41 dBm). ...
```

If it differs, set it with `F` and the value (e.g. `F433.92`), then change `freq_mhz` at the start of the sketch and rebuild. The modulation is OOK (`MDMCFG2 = 0x30`). 2-FSK produces only noise.

## 3. Record the remote

Close the monitor and start the serial logger. It timestamps every line for the analysis scripts.

```powershell
pip install pyserial
python outils\journaliser.py COM6 analyse\journal.txt
```

Press a remote button. Each press generates a block like this.

```
================ CAPTURE ================
Nombre de changements : 630
Duree totale (ms)     : 410
--- Histogramme (duree en us : nombre) ---
420-439 : 299
840-859 : 120
1240-1259 : 12
--- Premieres impulsions (H=haut, B=bas, en us) ---
B421 H1258 B853 H843 B826 H427 B424 H840 B841 H859 B825 H808 B844 H830 B812 ...
--- Decodage : trame valide ---
bloc 1 : 000100000000   <- adresse (identique a chaque appui)
bloc 2 : 100010000100   <- adresse (identique a chaque appui)
bloc 3 : 011111001010   <- adresse (identique a chaque appui)
bloc 4 : 101100100010
...
ADRESSE A COPIER DANS mcz_decode.h :
  MCZ_M1 = "000100000000"
  ...
etat lu : mode=MAN flamme=2 ventilo1=4 ventilo2=0 ventilo3=1 (trame complete)
```

These are my remote’s values. Capture your own address from the first three blocks.

| Observation | Expected value |
|---|---|
| Timing histogram | Three groups near **422**, **843** and **1265 µs** (one, two and three units) |
| Level changes | Roughly 630 per press |
| Total duration | About 410 ms |
| Blocks | Seven 12-bit blocks. The first three stay the same |
| Decoding | “trame valide” (valid frame) |

If you get “aucune trame valide” (no valid frame), move closer, move wires away from the antenna and check for loose connections. A short press produces five repeats. The remote sends the final setting about **seven seconds after the last press**, so several quick presses produce one transmission.

### Trigger settings

The default threshold is −70 dBm and works from a few meters away. Use `S-60` to reduce sensitivity if noise triggers captures, or `S-80` to increase sensitivity if there are no captures. Loose or miswired leads can cause constant noise.

## 4. What to capture

Change **one setting at a time**. Record what the display shows for each capture. About 30 captures are enough. Copy this table and fill it in using the capture numbers from `journal.txt`.

| No. | Mode | Flame | F1 | F2 | F3 | Change |
|---|---|---|---|---|---|---|
| 0 | MAN | 3 | 1 | 1 | 1 | Initial state |
| 1 | MAN | 4 | 1 | 1 | 1 | Flame + |
| … | | | | | | |

Capture at least the following.

1. **Flame** levels 1–5 in MAN with other settings unchanged.
2. **Each fan** separately at 0–5, then AUTO.
3. **MAN, AUTO and ECO**, then stove **off** and back on.
4. **NO AIR** (moon icon) at activation, five minutes later when the silent frame stops the fans, and at exit.
5. An **automatic thermostat transmission** in AUTO. Wait for a one-level power change with the action flag at 0.

Allow seven seconds between captures. Keep `journal.txt` for the next chapter. See my [complete raw capture](captures/journal_captures_brutes.txt) as an example.

Next: [5. Decode and verify](05-decoder-et-verifier.en.md)
