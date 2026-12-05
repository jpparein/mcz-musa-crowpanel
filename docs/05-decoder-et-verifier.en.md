# 5. Decode and verify

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](05-decoder-et-verifier.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](05-decoder-et-verifier.md)

With about 30 captures in `analyse/journal.txt`, read the address, decode the captures and **verify that the frame-building rules apply to your stove** before sending any commands.

The scripts need Python 3 and no additional packages. Run them **from `analyse/`**, where `journal.txt` is stored.

## 1. Decode the captures

```powershell
cd analyse
python dec.py
```

Each line shows the capture number, time and seven raw 12-bit blocks.

```
0 16:47:48.600 000100000000 100010000100 011111001010 101100001010 011111100010 101100010100 11101011010
1 16:48:48.605 000100000000 100010000100 011111001010 101101101100 011111100010 000110110100 01001101001
```

The **first three blocks stay the same** and give the address. Blocks 4 and 5 hold flame, fan and mode data. Blocks 6 and 7 hold the check bits. The final block is sometimes one bit short, and the firmware fills it in.

## 2. Set your address in the firmware

In `firmware/interface_v2/mcz_decode.h`, replace these three values with **your** first three blocks.

```cpp
static const char MCZ_M1[] = "000100000000";   // <- your values
static const char MCZ_M2[] = "100010000100";
static const char MCZ_M3[] = "011111001010";
```

The sample address is from my remote. The stove only accepts its **paired** remote’s address. Reusing the address lets the board work without pairing again.

> Use **one remote at a time**. If the original is on, the stove can receive commands from both. For normal use, set the original remote aside or remove its batteries.

## 3. Verify the rules for your stove

The check in blocks 6 and 7 is **XOR-linear** in the state. Changing a field adds the same check difference regardless of the other fields. The firmware uses **difference tables** in `mcz_tables.h`, based on my remote. The same generation may use identical tables. Different tables need regenerating.

Test linearity on your own captures.

```powershell
python lin.py
```

Example output from my captures

```
trames distinctes 46
rang 15 incoherences 0
paires : 2070 justes, 0 fausses, 0 hors espace
```

| Output | Meaning |
|---|---|
| `incoherences 0` | Frames are XOR-linear and the method applies |
| Many `justes` and `fausses 0` | All frame pairs reproduce exactly |
| `incoherences` > 0 | Look for a truncated or noisy capture, remove it from `journal.txt` and retry |
| Repeated `fausses` > 0 | The remote may be from a different family. See [protocol section 9](PROTOCOLE.en.md#9-what-may-differ-on-your-stove) |

Rank increases with varied captures. I reached rank 15 with about 30.

## 4. Compare your tables

Generate your tables and compare them with the repository’s `mcz_tables.h`.

```powershell
python gen_tables.py
```

This **overwrites** `firmware/interface_v2/mcz_tables.h` and `mcz_autotest.h` with your data. Back them up first (`git diff` can show the changes). Add your address to `mcz_decode.h` first so the script picks it up for the self-test.

- Compare the **quoted values** in `mcz_tables.h`. The self-test always changes because it uses your captures. If the values match, or the only differences are settings you did not capture, use your copy or restore the original with `git checkout firmware/interface_v2/mcz_tables.h`.
- **Keep your own tables** if they differ. They reflect your measurements and let the firmware produce frames for your stove.

> To fill gaps with my captures for a remote of the same family, set `MCZ_AVEC_TRAMES_AUTEUR=1` before running the scripts. By default they use only your captures.

## 5. Firmware self-test

At startup the firmware replays 12 cases (real frame A → one field changes → real frame B) from `mcz_autotest.h`.

```
AUTOTEST generateur : 12/12 ; EMISSION : BLOQUEE
```

Look for **12/12** in chapter 6. The test verifies frame calculation and skips address blocks 1–3, so your address works with it. If you regenerated `mcz_autotest.h`, it tests your own captures.

If the result differs from 12/12, **transmission stays blocked** even with `EMISSION_AUTORISEE true`. The board logs “Autotest radio … : émission bloquée”.

## 6. Further reading

- [Protocol reference](PROTOCOLE.en.md) for frame layout, fields, tables and a worked example.
- [Observed remote behavior](PROTOCOLE.en.md#6-observed-remote-behavior) for AUTO, ECO and NO AIR timing.
- [Troubleshooting and lessons learned](PIEGES.en.md) for radio and protocol issues.

Next: [6. Firmware](06-firmware.en.md)
