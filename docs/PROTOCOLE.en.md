# MCZ MAX LCD RF protocol (Musa / Club / Suite pellet stoves)

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](PROTOCOLE.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](PROTOCOLE.md)

To my knowledge, there is no public documentation for this protocol. I reconstructed it by listening to and testing my MCZ Musa Comfort Air 2.0 and its MAX LCD remote, then validated it by transmitting to the stove.

**[Established]** means verified against real frames or by transmitting. **[Inferred]** means calculated using linearity and checked against at least one real frame. **[Unverified]** indicates a hypothesis.

> Your remote has its own address in blocks 1–3. The values here are from my remote. Capture your own address using the [capture guide](04-capturer-les-trames.en.md). The rest of the protocol (structure, fields and check tables) is expected to be shared across the range, but may vary. See [What may differ on your stove](#9-what-may-differ-on-your-stove).

The original remote

| MAX LCD | Backlit display with the NO AIR moon icon |
|---|---|
| <img src="photos/telecommande/telecommande-mcz-max-lcd.jpg" width="230" alt="MAX LCD"> | <img src="photos/telecommande/telecommande-mcz-retroeclairage.jpg" width="230" alt="Backlit MAX LCD showing the NO AIR moon icon"> |

## 1. RF layer

| Item | Value |
|---|---|
| Frequency | **434.5 MHz** (rather than 433.92 MHz), confirmed by the remote manual and RSSI measurements |
| Modulation | **OOK** (carrier on/off). 2-FSK yielded only noise |
| Time unit | **422 µs** (observed durations of one, two or three units) |
| Bit encoding | **Biphase mark**. A transition at every bit boundary. An extra transition in the middle denotes `1`. No midpoint transition denotes `0`. One bit = two units = 843 µs (about 1,186 bit/s) |
| Synchronization | Three high units (`111`) before **every** block |
| Frame | Seven 12-bit blocks = 84 bits = **189 units** (7 × (3 + 24)) |
| Repeats | The frame is sent **five times** in succession |
| Silence between repeats | **4,586 µs** (about 10.9 units) |
| Transmission duration | About 410 ms (roughly 630 level changes) |

Spurious pulses shorter than 150 µs occasionally invert the apparent polarity. The decoder absorbs them into the next pulse and tries both polarities. See `firmware/interface_v2/mcz_decode.h`.

In this raw capture excerpt, the durations are in µs (H = high, B = low). The sync pulse (`H1258`, about 3 × 422) is followed by 422 and 843 µs durations.

```
B421 H1258 B853 H843 B826 H427 B424 H840 B841 H859 B825 H808 B844 H830 B812
H1265 B430 H423 B839 H857 B826 H424 B424 H841 B841 H842 B807 H426 B410 ...
... B4601 H1253 ...      <- 4.6 ms of silence between repeats
```

See the [complete raw capture](captures/journal_captures_brutes.txt).

## 2. Structure of a 12-bit block [established]

After biphase mark decoding, each block contains 12 raw bits, `r0 … r11`. Compute their **cumulative XOR**, `c[n] = r0 ⊕ r1 ⊕ … ⊕ rn`.

| Bits in `c` | Contents |
|---|---|
| `c0 … c8` | **Nine data bits** (three octal digits) |
| `c9` | **Odd-parity bit**. The sum `c0 + … + c9` must be odd |
| `c10`, `c11` | Always `1`, `1` |

To build a block, take nine data bits `d0..d8`, set `c9 = 1 ⊕ d0 ⊕ … ⊕ d8` and `c10 = c11 = 1`, then recover the raw bits with `r0 = c0` and `rn = cn ⊕ c(n-1)`.

Parity and the `11` suffix are checked on every block of every frame to verify reception integrity. Frames with a truncated final block can be displayed but are excluded as templates for generating frames.

## 3. The seven blocks

| Block | Role | Example (author’s remote, raw bits) |
|---|---|---|
| 1 | Address | `000100000000` |
| 2 | Address | `100010000100` |
| 3 | Address | `011111001010` |
| 4 | State: fan 1 (3 bits), flame (3 bits), mode (3 bits) | Variable |
| 5 | State: flag (1 bit), fan 2 (4 bits), fan 3 (4 bits), detailed below | Variable |
| 6 | Check (9 bits) | Variable |
| 7 | Check (9 bits) | Variable |

Blocks 1–3 are constant for each remote and identify the transmitter. The stove responds only to its **paired** remote. To pair the original remote, select REMOTE on the stove, press G on its emergency panel and then press the remote’s power button. The ESP32 can use the **original remote’s address** without a separate pairing step.

### The 18 state bits `x` (data from blocks 4 and 5 after cumulative XOR)

`x0 … x8` denotes the nine data bits of block 4, and `x9 … x17` denotes those of block 5.

| Bits | Field | Encoding | Values |
|---|---|---|---|
| `x0 x1 x2` | **Fan 1** | Level ⊕ 2 (3 bits) | 0–5, **6 = AUTO** |
| `x3 x4 x5` | **Flame power** | Level ⊕ 5 (3 bits) | 1–5, **0 = shutdown in ECO (standby)** |
| `x6 x7 x8` | **Mode** | Direct value (3 bits) | **0 = MAN, 2 = off, 4 = ECO, 6 = AUTO** |
| `x9` | **User-action flag** | 1 bit | 1 = button press (stove beeps), 0 = automatic thermostat transmission |
| `x11 x12 x13 (x14)` | **Fan 2** | `(2 × level) ⊕ 5` over four bits. The fourth bit is a constant (1) supplied by the decoder. In practice `x14` belongs to fan 3 | 0–5, 6 = AUTO |
| `x14 x15 x16 x17` | **Fan 3** | `(2 × level) ⊕ 2` over four bits. `x14` is stored inverted | 0–5, 6 = AUTO |

The decoder in `mcz_decode.h` uses `d[0..17]` for `x0..x17` and reads the fan values as follows.

- `fan2 = ((d11<<3 | d12<<2 | d13<<1 | 1) ⊕ 5) >> 1`
- `fan3 = (((d14⊕1)<<3 | d15<<2 | d16<<1 | d17) ⊕ 2) >> 1`

The `d14` position is shared conceptually. Fan 2 uses a constant low bit, while fan 3 uses the stored value as its inverted high bit. This makes the last octal digit of block 5 alternate between 7 and 3 depending on the levels. Bit `d9` is the flag. Bit `d10` has never been observed to change.

The `⊕ 2` and `⊕ 5` offsets are fixed encoding offsets discovered by comparing frames where only one setting changes. They are kept as found and have no other known meaning.

### The 18 check bits `y` (data from blocks 6 and 7) [established]

`y` depends on `x` through an **XOR-linear rule**, with each bit of `y` equal to the XOR of certain bits of `x` and possibly a constant. **A particular change to a field of `x` always produces the same difference in `y`**, regardless of the other field values. Generating frames therefore requires only a real starting frame and the table of differences below.

Each of 47 real frames was reconstructed exactly from the others. The generator also reproduced 156 setting changes exactly. The firmware runs a 12-frame self-test at startup.

## 4. Check-delta tables

To change a field from `a` to `b`, compute `Δ = T[a] ⊕ T[b]` (the bitwise XOR of the two 18-bit strings) and XOR it into `y`. At the same time, replace the field’s bits in `x`. Each table identifies its reference value.

The source is `firmware/interface_v2/mcz_tables.h`, generated by `analyse/gen_tables.py` from 47 real frames.

### Fan 1 (reference level 2)

| Level | Δ on `y` (18 bits) |
|---|---|
| 0 | `000011010110011000` |
| 1 | `000010110001010100` |
| 2 | `000000000000000000` |
| 3 | `000001100111001100` |
| 4 | `000101100010101000` |
| 5 | `000100000101100100` |
| 6 (AUTO) | `000110110100110000` |

### Flame power (reference level 3)

| Level | Δ on `y` | Note |
|---|---|---|
| 0 | `010001010011011010` | ECO shutdown (standby) — **[inferred]**, verified against an actual ECO shutdown frame |
| 1 | `100010010101010010` | |
| 2 | `110011000110001000` | |
| 3 | `000000000000000000` | |
| 4 | `010001100000111100` | |
| 5 | `100010100110110100` | |

### Mode (reference: 0 = MAN)

| Mode | Value | Δ on `y` |
|---|---|---|
| MAN | 0 | `000000000000000000` |
| Off | 2 | `001100110001100010` |
| ECO | 4 | `011001100011000100` |
| AUTO | 6 | `010101010010100110` |

### Fan 2 (reference level 2)

| Level | Δ on `y` |
|---|---|
| 0 | `000100100001100010` |
| 1 | `100100110001110010` |
| 2 | `000000000000000000` |
| 3 | `100000010000010000` |
| 4 | `001101100010100110` |
| 5 | `101101110010110110` |
| 6 (AUTO) | `001001000011000100` |

### Fan 3 (reference level 2)

| Level | Δ on `y` |
|---|---|
| 0 | `001000000010000100` |
| 1 | `001100000011000110` |
| 2 | `000000000000000000` |
| 3 | `000100000001000010` |
| 4 | `011000000110001100` |
| 5 | `011100000111001110` |
| 6 (AUTO) | `010000000100001000` |

### User-action flag (bit `x9`)

Toggling `x9` XORs `100100010100010000` into `y`.

## 5. Worked example

A real MAN frame (raw bits from blocks 4–7)

```
block 4 = 101100100010   block 5 = 101111100100   block 6 = 000101110010   block 7 = 010111011100
```

Apply cumulative XOR to each block and keep nine bits. This gives `x = 110111000 110101000`.

- Fan 1 = `110` ⊕ `010` = 4
- Flame = `111` ⊕ `101` = 2
- Mode = `000` = MAN
- Flag `x9` = 1 (button press)
- Fan 2 = 0, fan 3 = 1

To set **flame level 5**, compute Δ = `T_flamme[2] ⊕ T_flamme[5]` = `110011000110001000` ⊕ `100010100110110100` = `010001100000111100`. Replace the three flame bits in `x` (`111` → `000`), XOR Δ into `y` and rebuild the four blocks (parity and inverse cumulative XOR). The result matches the frame sent by the original remote exactly.

```
block 4 = 101000000100   block 5 = 101111100100   block 6 = 011100100100   block 7 = 010011001100
```

The 12 “real frame A → changed field → real frame B” pairs in `firmware/interface_v2/mcz_autotest.h` are replayed every time the ESP32 starts (“autotest 12/12”). They are the best test cases when porting to another language.

## 6. Observed remote behavior

- Settings are sent **about seven seconds after the last button press**. Several quick presses result in one transmission with the final value.
- **MAN.** ▲▼ adjusts the flame from 1 to 5. Fans 1, 2 and 3 take levels 0–5 or AUTO.
- **AUTO.** The remote acts as the **thermostat**. The signal carries power (1–5) and omits the setpoint and measured temperature. If the setpoint exceeds the displayed temperature (integer part), the remote raises power **one level per minute** up to 5. Otherwise it lowers power one level per minute down to 1 without stopping the stove. If the setting stays the same, it retransmits roughly every 20 minutes (sometimes every 30 seconds initially). The transmitted power is a **maximum**. The stove modulates the actual flame, and fan speeds limit its maximum.
- **ECO** (hold MODE for five seconds) uses mode value 4. It behaves like AUTO. After maintaining the setpoint for **20 minutes**, it sends **flame 0, flag 0**. The stove enters standby (“On” flashes on the display and the fans run for about 12 more minutes). It restarts at **setpoint − 2 °C**, at least five minutes after shutdown, with an ECO frame carrying flame 3 and flag 0. In testing, shutdown took about 20 minutes after reaching the setpoint and restart happened about 20 minutes later.
- **NO AIR** (moon icon). The remote sends (1) AUTO, flame 1 and flag 1 (beep), (2) **five minutes later**, a silent frame (flag 0) with **all three fans at 0**, which shuts them off, and (3) on exit, a frame restoring the previous fan and flame settings with flag 1. The five-minute frame is what turns off the fans.
- **Power on/off.** Power on uses a normal MAN frame (mode 0). Power off uses the same frame with mode `2`.
- **Flag `x9`.** With 1, the stove treats the command as a user action and beeps. With 0, it treats it as an automatic thermostat transmission and stays silent. The ESP32 uses 1 for app commands and 0 for its thermostat.
- **The stove transmits nothing**, so its state cannot be queried. The app displays what was received or sent.

## 7. Notes from the stove manual

Source is the MCZ Suite / Club / Musa 2.0 manual, “Operation and Cleaning” section, REV.0, December 21, 2015.

- **ECO.** Shuts down after the setpoint is reached and held for 20 minutes. Restarts 2 °C below setpoint and at least five minutes after shutdown.
- **SLEEP.** Sets a **clock time** for shutdown, in 10-minute increments in MAN and AUTO. **NO AIR** is in the same menu. It sets power to 1 and stops ventilation after about five minutes. The moon icon indicates NO AIR.
- **Comfort Air** (three fans) with manual ventilation limits maximum power to the sum of fan levels divided by two.
- Alarms include A01–A14 and SER (maintenance after 2,000 hours). To clear an alarm, set the emergency panel selector to OFF until the code disappears, select REMOTE, then turn the remote off and back on.

## 8. Open questions

- **TIMER** mode (the original remote’s schedules) remains undecoded and unused. The board handles scheduling.
- AUTO levels for fans 1 and 3 are covered by the tables, with limited transmission testing.
- The function of `x10` and the exact meaning of offsets such as `⊕ 2` and `⊕ 5` remain unknown.
- The last bit of block 7 is often cut off in captures. When it is missing, the firmware sets it to 0, as confirmed by block parity.

## 9. What may differ on your stove

- Capture your own remote address (blocks 1–3).
- A different remote or control board generation may change the fields or check table. To verify, capture about ten frames while changing **one setting at a time**. Use `analyse/lin.py` to check that `y` remains XOR-linear in `x`, then compare the deltas with the tables above. Use `analyse/gen_tables.py` to regenerate the tables.
