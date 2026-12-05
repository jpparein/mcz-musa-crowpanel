# 0. Before you start

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](00-avant-de-commencer.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](00-avant-de-commencer.md)

## How it works

1. Your remote sends **434.5 MHz RF frames** containing its **address**, **flame**, **fan** and **mode** settings.
2. A **CC1101** radio module can receive and transmit these frames.
3. You listen to **your** remote, read its address and check that its frames follow the rules documented here.
4. The board then transmits equivalent frames using the **same address**, so the stove accepts them as coming from its remote. No new pairing is needed.

```
 Original remote ──434.5 MHz RF──▶ Stove           (before)

 CrowPanel + CC1101 ──434.5 MHz RF──▶ Stove         (after)
   │  touchscreen
   └─ Wi-Fi ─▶ phone or tablet (web app served by the board)
```

## Skills required

- Connect seven radio wires and three sensor wires. Soldering is recommended but optional.
- Install Arduino CLI and copy and paste commands.
- All the code is supplied.

## Time needed

| Step | Time |
|---|---|
| Buy parts | A few days for delivery |
| Wiring | One hour |
| Tools and first sketch | One to two hours |
| Capture and decode the remote | One to two hours |
| Firmware, Wi-Fi and first tests | Two hours |
| Validate each function on the stove | A few days, especially for thermostat behavior |

## Safety

- A pellet stove is a **heating appliance with a flame**. **Be present** with the stove in sight during all transmission tests. Test power first, then flame, then one fan, listening for a change.
- Transmission ships **disabled** (`EMISSION_AUTORISEE false`). Enable it in chapter 7 after checking the self-test.
- **Never** allow an automation (schedule or thermostat) to start the stove unattended until you have observed it working as expected for several days.
- The stove has no radio feedback. The board displays what it sent and cannot detect changes made on the emergency panel. The stove’s own safety features remain active.
- After restart the board sends **no power-on or power-off command**. In AUTO and ECO it resumes regulation silently. Transmissions are at least three seconds apart.
- Leave the stove and its electronics closed. This installation requires no internal changes.
- This project is unaffiliated with MCZ. Check whether using an alternative remote is compatible with your warranty.

## Scope

- The original remote’s **TIMER** mode remains undecoded. The board runs its own schedules.
- For other stove brands, the **method** in chapters 4 and 5 and the [protocol guide](PROTOCOLE.en.md) still applies, but the values will differ.

Next: [1. Hardware](01-materiel.en.md)
