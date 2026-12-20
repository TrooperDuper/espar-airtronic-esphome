# Espar Airtronic D2 24 V — an ESP32 next to the EasyStart Pro, over CAN

> An ESP32 that joins the heater's CAN bus as **control unit 2**, next to a plugged-in EasyStart Pro —
> the role a second EasyStart Pro or an EasyStart Web takes. The Pro keeps its screen and buttons and
> stays in charge; Home Assistant asks the Pro to heat, run the fan or stop.

This is a fork of [TrooperDuper/espar-airtronic-esphome](https://github.com/TrooperDuper/espar-airtronic-esphome),
which decoded the Airtronic CAN protocol on an S3 B2L petrol 12 V and built the `espar_can` ESPHome
component, with the ESP32 **replacing** the Pro. Everything below was found on one installation:

| | |
|---|---|
| Heater | Eberspächer **Airtronic D2, diesel, 24 V** (25.2726.01.5001 0E, software 05.05.10), S2/M2 harness |
| Remote | **EasyStart Pro** (SW 2:00:20:00, HW Z003 R1), kept plugged in |
| Board | **Waveshare ESP32-S3-RS485-CAN**, on the heater's -XB6/1 diagnostic connector |
| When | November – December 2026 |

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

---

> [!WARNING]
> This project interfaces with a **combustion heater** (open flame, high heat, carbon monoxide). A wrong
> frame on the bus can make the heater start and stop over and over, or stop mid-run. **You are fully and
> solely responsible for your installation.** No warranty. Not affiliated with Eberspächer / Espar.
> Keep a working CO detector in the vehicle, the heater fuse within reach, and never leave a test unattended.

---

## What I found

### 1. The D2 24 V speaks the same CAN protocol as the S3 B2L
Same IDs, same encodings, 500 kbps, no unknown ID ([captures](captures/d2-24v-easystart-pro/README.md)).
One difference: `0x2C6` = `50 00 7C 01` here (`32 00 7C 01` on the S3). It looks like the setpoint range
the heater accepts: 8.0–38.0 °C here, exactly what this Pro offers [HYPOTHESIS].

### 2. With the Pro unplugged, the component runs the D2 as it is
Fan, heat, off, the 240 s after-run and read-only diagnostics all worked, with no fault stored.

### 3. With the Pro plugged in, a "second Pro" on the same IDs does not work
An ESP32 sending on the Pro's own IDs (`0x60D`, `0x54`–`0x57`), cloned identity or not: the Pro wakes up
(screen dark) and sends Off; Off wins and the heater ignores the ESP32. Fan frames on nearby IDs
(`0x50`–`0x53`, `0x58`–`0x5B`) get no reaction either.

### 4. Control unit 2 uses the Pro's IDs shifted by +0x9C
Found by making the real Pro start as unit 2: a node posing as unit 1 with a lower identity took unit 1,
and the Pro then sent everything on its unit-2 IDs.

| Unit 1 (Pro) | Unit 2 | Content |
|---|---|---|
| `0x60D` | `0x613` | network management (keeps the bus awake) |
| `0x54`–`0x57` | `0xF0`–`0xF3` | order: mode, setpoint, room temperature |
| `0x5D` | `0xF9` | request / event |
| `0x5E` | `0xFA` | countdown of a run |
| `0x67`–`0x69` | `0x103`–`0x105` | timers 1–3 |
| `0x10A` | `0x10B` | clock |

**A unit ignores its own IDs.** That is why everything sent on `0x54` or `0x60D` was ignored, and why the
same data on the unit-2 IDs is taken at once.

### 5. With that, the ESP32 works next to the Pro

| What | Result |
|---|---|
| Fan on / off | the Pro shows it and runs it within 0.5 s |
| Heat with setpoint and duration | 19–30 °C, 30–720 min (720 = "infinite" on the Pro); setpoint changes during a run taken |
| Stop | normal cooldown |
| The Pro's clock | taken at once (set again by the ESP32 after a power cut) |
| The Pro's 3 timers | written into the Pro (checked in its menu) |
| Pro power cut | **pairing lost**: MISMATCH, confirm the regroup again by hand (see below) |
| Diagnostics | read-only UDS while the Pro runs the heater, no error on the Pro |

### 6. Three rules, each learned the hard way
1. **The ESP32 repeats the Pro's order on `0xF0`** whenever it is not asking for something. Two different
   orders on the bus made the heater start and stop over and over (fuel pump clicking).
2. **`0xF0` carries the Pro's room temperature.** Without it, a run asked by the ESP32 ran as
   "Emergency run" (the heater regulated on its own sensor).
3. **Nothing on `0xF0` before the Pro's `0x54` has been heard** after a wake-up or a reboot.

### 7. A request carries a counter
`0xF9` / `0x5D` byte 1 = `(counter << 2) | state`, counter 1 → 2 → 3 → 1. A request with the same counter
as the last one is ignored: that is why a second setpoint change seemed to do nothing.

### 8. Smaller findings
- The bus **sleeps** when nobody uses the Pro; any frame wakes the Pro (screen off) and the heater.
- Node numbers: `0x600 + node`. Numbers `0x20`–`0x2F` on the bus move the heater to "heater 2" (`0x626`,
  status on `0x2CE`–`0x2D0`); many numbers in `0x01`–`0x1F` at once make the heater store **P000342**
  ("too many control units").
- The Waveshare board ships with its **CAN 120 Ω jumper ON**: 40 Ω on the bus until it is moved to NC.
- The -XB6/1 diagnostic cap only holds 9.2 kΩ: removing it changes nothing on the bus.

Full protocol, frame layouts, regroup and timers: **[docs/cohabitation.md](docs/cohabitation.md)**.

---

## Not proven yet

- A timer written by the ESP32 that starts a run by itself.
- Any other heater, remote or installation than the one above.
- **Next step: the ESP32 as unit 1, the Pro as unit 2.** Today, when the Pro loses power it loses the
  pairing: it shows MISMATCH and the regroup must be confirmed again by hand, every time we tried. With
  the ESP32 as unit 1, a power cut would re-pair by itself, with nothing to do. Swapping the roles already
  worked (13/12), but unit 1 must send the room temperature: without one the heater went into "Emergency
  run". Reading the Pro's sensor when the Pro is unit 2 is not done yet (analysis to come). It may become
  a choice in the firmware (ESP32 as unit 1 or 2). [UNCONFIRMED]

---

## Use it

1. **Hardware:** Waveshare ESP32-S3-RS485-CAN (tested), powered from 12 V or 24 V, or a WeAct CAN485
   (compiles, not tested next to a Pro). Move the Waveshare's CAN 120 Ω jumper to **NC**. Connect CAN H / CAN L to the bus, heater off. On the S2/M2 harness: -XB6/1, blue/red = CAN H,
   blue/black = CAN L. Never plug USB and the DC supply at the same time.
   Details: [docs/hardware/waveshare-esp32-s3-rs485-can/](docs/hardware/waveshare-esp32-s3-rs485-can/README.md).
2. **Firmware:** [`esphome/espar-heater-cohabitation.yaml`](esphome/espar-heater-cohabitation.yaml). Pick
   your board (`boards/`) and your network (Wi-Fi or Ethernet) at the top, keep or remove the optional parts (`packages/`: frost protection,
   Wi-Fi power save, CAN log), copy `esphome/secrets.yaml.example` to `secrets.yaml`, and flash.
   ESPHome 2026.12+ uses ESP-IDF 6, which dropped the CAN driver the component uses: the Waveshare
   board file pins ESP-IDF 5.5.6.
3. **Register the ESP32:** power the Pro off and on. It shows **MISMATCH — OK: Regroup**: confirm, and
   keep *control unit* as temperature sensor. **To do again after every power cut of the Pro** (known
   limit, see *Not proven yet*).
4. In Home Assistant: a thermostat (off / heat / fan), the run time, the Pro's room temperature, timers
   and clock (set by itself after a power cut), diagnostics, and an optional frost protection.
   Optional card (FR / EN / DE): [`ha-card/`](ha-card/README.md).

**Never flash while the heater runs**: the board goes silent for ~15 s and the heater stopped mid-run.
Never write over UDS. Read the rules in [docs/cohabitation.md](docs/cohabitation.md) before changing
anything that is sent on the bus.

---

## Files

| Path | What |
|---|---|
| `docs/cohabitation.md` | the ESP32 as control unit 2: protocol, rules, setup, what was tried |
| `esphome/espar-heater-cohabitation.yaml` | firmware next to the Pro, with `boards/` and optional `packages/` |
| `esphome/components/espar_can/` | the component (`espar_can_coh.cpp` = unit 2, `espar_can_pro.cpp` = the Pro's frames decoded) |
| `ha-card/` | Home Assistant card |
| `captures/d2-24v-easystart-pro/` | D2 24 V captures: wake-up, fan, heat, Pro init burst |
| `docs/hardware/waveshare-esp32-s3-rs485-can/` | board and wiring notes |
| `esphome/espar-heater-waveshare-s3.yaml` | Waveshare board replacing the Pro (Pro unplugged) |
| `esphome/espar-capture-waveshare-s3.yaml` | listen-only capture firmware |
| `tools/esphome_log_to_csv.py`, `tools/capture_summary.py` | ESPHome logs → SavvyCAN CSV, capture summary |

The rest of the repository (S3 B2L captures, protocol reference, fault codes, WeAct configs, Arduino
sketches, `decode.py`) comes from the original project; see its
[README](https://github.com/TrooperDuper/espar-airtronic-esphome#readme) for the replace-the-Pro mode.

---

## Credits

- **[@TrooperDuper](https://github.com/TrooperDuper)**: the original reverse engineering of the Airtronic
  CAN protocol and the `espar_can` component this work builds on.
- **[@rhd944dot1](https://github.com/rhd944dot1)**, **[@farnham26](https://github.com/farnham26)** and
  **Greg** ([@gregoryxxxxxx](https://github.com/gregoryxxxxxx)): captures, diagnostics and heater-side
  regulation in the original project.
- Developed with Claude (Anthropic's AI assistant) for analysis, code and documentation; every test was
  run and checked on the heater by me.

## License

MIT — see [LICENSE](LICENSE).
