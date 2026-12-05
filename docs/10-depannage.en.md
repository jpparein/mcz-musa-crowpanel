# 10. Troubleshooting

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](10-depannage.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](10-depannage.md)

Find common issues by stage. See [lessons learned](PIEGES.en.md) for radio, protocol and display issues.

## Installation

| Symptom | Likely cause | Solution |
|---|---|---|
| `compile` fails with long paths | Windows data directory is too deep | Use `C:\ard` (chapter 3, section 2) |
| Screen **flickers** | PSRAM at 80 MHz | Copy Elecrow’s `qio_opi` and `opi_opi` (chapter 3, section 4) and build with `FlashMode=qio120` |
| Image **shifts** and the bottom menu appears at the top while touch remains at the bottom, especially on the Stove page | External memory is busy with a large redraw and screen data arrives late | Update the firmware for a 20-line screen buffer, sliced copying and restart at frame boundaries. See [CrowPanel display](PIEGES.en.md#crowpanel-display) |
| `upload` reports a busy port | Serial monitor or logger is holding it | Close it, including `journaliser.py` |
| `upload` does nothing | Charge-only USB cable or board outside download mode | Try another cable or hold BOOT and press RESET |
| `board list` omits the board | USB driver | Try another PC USB port |
| `lvgl.h` or `lv_conf.h` compile error | Misplaced `lv_conf.h` | Put it alongside `lvgl` in `Documents\Arduino\libraries\` |
| OTA reports “Authentication Failed” | Wrong password | Use `OTA_MDP` from `secrets.h` |

## Radio and capture

| Symptom | Likely cause | Solution |
|---|---|---|
| `CC1101 … PAS DE REPONSE` | Wiring or S1 S0 | Check all seven wires (chapter 2) and S1 S0 = `0 1`. Reboot after reconnecting |
| No trigger on a remote press | Too far away, strict threshold, wrong frequency | Move closer, use `S-80`, rerun `SCAN` |
| Constant triggering | Noise from loose or misplaced wires | Secure and check wires, try `S-60` |
| “aucune trame valide” | Weak or noisy signal | Move closer to the antenna and try another press |
| `lin.py` reports inconsistencies | Damaged or truncated capture | Remove it from `journal.txt` and rerun |
| `lin.py` reports “fausses” | Different remote generation | See [protocol section 9](PROTOCOLE.en.md#9-what-may-differ-on-your-stove) |

## Startup

| Symptom | Likely cause | Solution |
|---|---|---|
| `AUTOTEST generateur : 0/12` (or any result below 12), transmission blocked | Different generation tables or altered tables | Regenerate `mcz_tables.h` and `mcz_autotest.h` using `gen_tables.py` on your captures (chapter 5) |
| `EMISSION : BLOQUEE` when you intend to transmit | `EMISSION_AUTORISEE false` | Set it to `true` in `secrets.h` (chapter 7) |
| Reboot loop | Insufficient power or watchdog restart | Use a 5 V supply (2 A recommended), check serial output and the reset reason in Settings → Advanced |
| “MCZ-Poele” Wi-Fi missing | Setup network only starts on request | On-screen Settings → Wi-Fi → “Connecter la carte à mon Wi-Fi avec mon téléphone”. It closes after 10 minutes |
| Wi-Fi fails | Wrong password or 5 GHz-only router | ESP32 uses 2.4 GHz |

## Transmission

| Symptom | Likely cause | Solution |
|---|---|---|
| Stove **does not respond** though the log says “Radio : envoyé” | Uncalibrated CC1101 (fixed here with `MCSM0 = 0x14`) or wrong address | Update firmware. Sent frames log “Radio : envoyé (… impulsions)”. “ÉCHEC d’envoi” signals an RMT problem |
| Stove **misses some commands**, with intermittent beeps | Older firmware timed pulses on the CPU and the display delayed them | Update firmware so the RMT peripheral produces microsecond-accurate pulses |
| Stove **does not respond** | Incorrect address, range or conflict with original remote | Check address (chapter 5), move closer and turn off the original remote |
| Stove responds **without beeping** | User-action flag at 0 | Touchscreen commands should beep. Check `mcz_emission.h` and bit `x9` in the protocol |
| Stove does something unexpected | Check tables from another remote | Regenerate your tables (chapter 5, section 4) |
| Works only at close range | Power or antenna | Clear the antenna and move the board closer to the stove |
| Fans stay on in NO AIR | Five-minute frame not sent | Check serial output (`RADIO : NO AIR …`) and `EMISSION_AUTORISEE` |
| Board display differs from actual stove state | Original remote or emergency panel used | The stove sends no feedback. Resynchronize the screen manually |

## Thermostat and sensor

| Symptom | Likely cause | Solution |
|---|---|---|
| Screen shows `--.-` | Missing, miswired or frozen sensor | Check IO20, IO19 (+) and GND (chapter 2, section 3). The log reports power cycling (“Sonde muette … courant coupé 3 s”). Replace the sensor if still silent |
| Power stays fixed in AUTO or ECO | No valid sensor reading. Thermostat holds the last level | Check the sensor as above. MAN works without it |
| Temperature slightly too high or low | Heat from the board or sensor near stove | Compare with another thermometer and adjust the **sensor offset** in 0.1 °C steps. Keep the sensor away from stove heat and sunlight |

## Web app

| Symptom | Likely cause | Solution |
|---|---|---|
| Site unreachable | Mistyped address (hyphen for a dot) or another network | Reenter the address and join the same Wi-Fi as the board |
| App shows an older version | Browser cache | Reload without cache or append `?v=2` |
| Page broken on an old phone | Missing browser features | Update the browser or use another device |
| iPhone gets error 401 away from home using the home-screen app | iOS hides the reverse proxy password prompt in an installed app | Open a **Safari bookmark** outside the home (chapter 8, section 2) |

## First use of `capture_trames`

The tool compiles for the CrowPanel and uses the full firmware’s tested radio configuration, but its **first real capture on the board is still to be confirmed** by a reader who follows the guide. If you have a problem, open an issue with the serial output. The CC1101 registers are in `config_reception()` in `capture_trames.ino` and come from the tested original version.

See [chapter 11 for software internals](11-fonctions-logicielles.en.md).
