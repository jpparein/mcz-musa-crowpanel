# 7. First transmissions to the stove

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](07-premieres-emissions.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](07-premieres-emissions.md)

The board will now **send commands to the stove**. Stay **in front of it** and test one function at a time.

## Checklist

- [ ] Startup self-test shows `12/12` (chapter 6, section 5).
- [ ] **Your** address is in `mcz_decode.h` (chapter 5).
- [ ] The check tables match your captures (chapter 5, sections 3 and 4).
- [ ] The original remote is **off or has its batteries removed** so the stove receives commands from one source.
- [ ] You are beside the stove and the board is within RF range, a few meters away for the first test.
- [ ] The stove is in a **known state**: off, or running in MAN at known flame and fan levels.

## 1. Match the screen to the stove state

The stove transmits no state. The board remembers what it sent. At first startup, match mode, flame and fan levels to the stove. If the stove is off, the power button should indicate “arrêté” (off). Otherwise the first frame will send values that differ from the actual settings.

A reboot **sends no power-on or power-off command**. In AUTO and ECO the thermostat resumes power regulation silently.

## 2. Enable transmission

In `secrets.h`, set the flag as follows.

```cpp
#define EMISSION_AUTORISEE true
```

Build and upload (chapter 6, sections 3–4 or 8). After reboot, confirm this line in the serial monitor.

```
AUTOTEST generateur : 12/12 ; EMISSION : AUTORISEE
```

## 3. Test in this order

Use the touchscreen or web app, then **watch and listen to the stove**.

| # | Action | Expected result | If it fails |
|---|---|---|---|
| 1 | **Power on** | Beep and ignition cycle begins | See chapter 10, “Stove does not respond” |
| 2 | Flame + in MAN | Beep. Flame changes after 2–5 minutes | |
| 3 | Set a fan level, then AUTO | Beep and change in fan noise | |
| 4 | **Power off** | Beep and shutdown begins | |
| 5 | Select **AUTO**, then **ECO** | Beep on selection | |
| 6 | **NO AIR** (moon icon) | Flame 1 and fans off **five minutes later** | |

The stove’s **beep confirms receipt** of each direct command from the screen or phone. No beep means the stove did not recognize the frame.

> Transmissions are at least three seconds apart. Rapid taps are combined.

## 4. Follow-up tests over several days

| Test | Expected result |
|---|---|
| **AUTO** thermostat | Below setpoint, power rises one level per minute up to 5. At or above setpoint it drops one per minute down to 1 without shutting down |
| **ECO** | Standby after 20 minutes at setpoint. Restart 2 °C below setpoint and at least five minutes after shutdown |
| Weekly **schedule** | Starts or stops on time with the scheduled mode, flame and fan settings |
| **Reboot** (unplug briefly) | No power-on or power-off command on startup. AUTO and ECO resume silently |
| **Wi-Fi outage** | Screen and thermostat keep working. Web app returns when Wi-Fi comes back |

The **log** (Settings → Log, or the touchscreen) records when and who acted: screen, named phone, schedule or board.

## 5. Normal operation

- Leave `EMISSION_AUTORISEE true`.
- Adjust the thermostat setpoint to suit your home. The original remote recommends AUTO for fans.
- Observe schedules for several days before allowing unattended startup.

Next: [8. Everyday use](08-utilisation.en.md)
