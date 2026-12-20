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

- The D2 24 V speaks the same CAN protocol as the S3 B2L: with the Pro unplugged, the component runs it as it is.
- With the Pro plugged in, the ESP32 works as **control unit 2** (the Pro's IDs + `0x9C`): fan, heat with
  setpoint and run time, stop, the Pro's clock and timers. The Pro stays in charge and shows everything.
- **Known limit:** when the Pro loses power, it loses the pairing (MISMATCH, regroup again by hand).
  Next step: the ESP32 as unit 1, the Pro as unit 2, so that a power cut re-pairs by itself; the room
  temperature from the Pro as unit 2 is not read yet. [UNCONFIRMED]

Everything, with the rules learned the hard way: [docs/d2-24v.md](docs/d2-24v.md).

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
| `docs/d2-24v.md` | everything found on the D2 24 V, what is not proven yet |
| `docs/cohabitation.md` | the ESP32 as control unit 2: protocol, rules, setup, what was tried |
| `esphome/espar-heater-cohabitation.yaml` | firmware next to the Pro, with `boards/` and optional `packages/` |
| `esphome/components/espar_can/` | the component (`espar_can_coh.cpp` = unit 2, `espar_can_pro.cpp` = the Pro's frames decoded) |
| `ha-card/` | Home Assistant card |
| `tests/` | tests without hardware: the firmware on the PC next to a scripted Pro ([how](tests/firmware/README.md)), the card in a headless Chrome |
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
