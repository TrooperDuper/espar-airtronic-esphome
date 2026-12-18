# Espar Airtronic — CAN Bus Reverse Engineering & ESPHome Controller

> Control and monitor your Espar / Eberspächer Airtronic heater from Home Assistant via CAN bus — **instead of** the EasyStart Pro, or **next to it** as a second control unit.
>
> Tested on an Airtronic S3 B2L petrol 12 V and an Airtronic D2 diesel 24 V.

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![ESPHome](https://img.shields.io/badge/ESPHome-2026.3+-blue)](https://esphome.io)
[![Hardware](https://img.shields.io/badge/Hardware-WeAct%20CAN485-green)](https://github.com/WeActStudio/WeActStudio.CAN485DevBoardV1_ESP32/tree/master)
[![Hardware](https://img.shields.io/badge/Hardware-Waveshare%20ESP32--S3--RS485--CAN-green)](https://www.waveshare.com/wiki/ESP32-S3-RS485-CAN)

---

> [!WARNING]
> **Read this before proceeding.**
>
> This project involves interfacing with a **combustion heater** that produces **open flame, high heat, and carbon monoxide**. Improper installation, software faults, or loss of communication between the controller and heater can result in **fire, carbon monoxide poisoning, serious injury, or death**.
>
> **By using any part of this project — code, documentation, wiring diagrams, or captures — you accept full and sole responsibility for your implementation, installation, and any consequences that result.** The author(s) of this project provide it as-is, with no warranty of any kind, expressed or implied. This project is not affiliated with, endorsed by, or supported by Eberspächer Group, Espar Products Inc., or any related entity.
>
> **Minimum precautions you should take:**
> - Install a working CO detector in any enclosed space where the heater operates
> - Never leave a combustion heater running unattended without independent safety mechanisms (CO detector, thermal cutoff, smoke alarm)
> - Test all control and shutdown paths thoroughly before relying on this system
> - Retain the ability to cut heater power independently of this controller at all times
> - Consult a qualified installer if you are uncertain about any aspect of the wiring or installation

---

## Why this project exists

A lot of overlanders and van/truck camper builders run Espar heaters but rely on expensive OEM controllers (EasyStart Pro) that don't talk to Home Assistant, don't integrate with other automations, and can't be monitored remotely. The goal here was simple: replace the proprietary controller with a $15 ESP32 board, decode the CAN bus protocol, and get a proper climate entity in Home Assistant.

The EasyStart Pro can also stay: since December 2026 the ESP32 can join the bus as **control unit 2**, the role a second EasyStart Pro or an EasyStart Web takes. The Pro keeps its screen and buttons, Home Assistant asks the Pro, and the Pro runs the heater.

This repository documents everything collected along the way — every raw capture, every failed hypothesis, every frame payload that finally made sense — so the next person doesn't start from zero.

**This project was developed in collaboration with Claude (Anthropic's AI assistant).** The reverse engineering methodology, ESPHome component architecture, and documentation were built through an iterative human-AI collaboration. All decisions and hardware verification were done by the author; the AI assisted with analysis, code generation, and documentation.

---

## What's working

**Two ways to run it:**

| Mode | EasyStart Pro | What the ESP32 does | Config |
|---|---|---|---|
| **Replace the Pro** | unplugged | it *is* the controller (unit 1) | `espar-heater.yaml`, `espar-heater-full.yaml` (WeAct), `espar-heater-waveshare-s3.yaml` |
| **Next to the Pro** | plugged in, in charge | control unit 2: asks the Pro to heat / fan / stop | `espar-van-waveshare-s3.yaml` — see [docs/cohabitation.md](docs/cohabitation.md) |

- ✅ Full HEAT / FAN ONLY / OFF control from Home Assistant climate entity
- ✅ Real-time heater state monitoring (STARTUP / HEATING / FAN / IDLE)
- ✅ Heating sensor (follows the heater's HEATING state)
- ✅ Temperature setpoint encoding confirmed at 66°F, 75°F, 78°F, and 80°F
- ✅ Behavioral fault detection (failed starts, heartbeat loss, lockout)
- ✅ CAN fault state decoded — `0x2C4 D1=0x0B` with named fault codes (flame loss, overtemperature)
- ✅ WS2812 RGB LED status indicator
- ✅ ESPHome external component — drop-in, no custom firmware needed
- ✅ Heater-side regulation: the heater modulates and pauses by itself, as with the Pro
- ✅ Read-only diagnostics over UDS: flame, phase, voltage, fuel, operating hours, fault memory with P-codes ([docs/uds-diagnostics.md](docs/uds-diagnostics.md))
- ✅ **Next to an EasyStart Pro, as CAN control unit 2** (Airtronic D2 24 V): heat with setpoint and duration, fan, stop, the Pro's clock and its 3 timers; no MISMATCH after a Pro power cycle ([docs/cohabitation.md](docs/cohabitation.md))

## What's still open

- ⚠️ Tested on Airtronic S3 B2L Gasoline 12V and Airtronic D2 diesel 24V — other variants untested
- ⚠️ Replace-the-Pro mode: boot sync — reported on the S3 B2L with the WeAct, not checked on the D2 (see [known issues](#known-issues))
- ⚠️ Next-to-the-Pro mode: tested on one installation only; a timer written by the ESP32 that starts a run by itself is not proven yet
- 🔜 The ESP32 as unit 1 with the Pro as unit 2, so that either one can be unplugged

See the [open issues](../../issues) for details and ways to contribute.

---

## Hardware

| Component | Notes |
|---|---|
| [WeAct CAN485 V1.0 (ESP32)](https://github.com/WeActStudio/WeActStudio.CAN485DevBoardV1_ESP32/tree/master) | ESP32 + onboard CAN transceiver. No external level shifter needed. The onboard 120Ω termination switch must be OFF — the WeAct taps mid-bus and is not a bus endpoint. |
| [Waveshare ESP32-S3-RS485-CAN](https://www.waveshare.com/wiki/ESP32-S3-RS485-CAN) | ESP32-S3 + isolated CAN transceiver, takes 7–36 V directly (12 V or 24 V). **Its CAN 120 Ω jumper ships ON: move it to NC.** Used on the D2 24 V, on the heater's diagnostic connector. See [docs/hardware/waveshare-esp32-s3-rs485-can/](docs/hardware/waveshare-esp32-s3-rs485-can/README.md) |
| Molex MicroFit 3.0 dual-row connector | For tapping the heater harness without cutting wires |

You can tap CAN H/L at either connector — both are on the same bus:
- **XB10** (heater-side, 10-pin) — grey/blue = CAN H, green/yellow = CAN L
- **EasyStart Pro** (controller-side, 4-pin) — blue/red = CAN H, blue/black = CAN L
- **-XB6/1 diagnostic stub** (S2/M2 harness, EasyScan socket, closed by a cap) — blue/red = CAN H, blue/black = CAN L. The cap only holds 9.2 kΩ: removing it changes nothing on the bus

Wire colors vary by harness revision. See [docs/hardware-setup.md](docs/hardware-setup.md) for full pinout tables.

---

## Quick start

**Replace the Pro:**

1. Wire up hardware per [docs/hardware-setup.md](docs/hardware-setup.md)
2. Copy `esphome/components/` to your ESPHome config directory
3. Edit `esphome/espar-heater.yaml` — add your WiFi credentials and update the cabin temperature sensor entity ID
4. Flash via ESPHome (USB first time, OTA after)
5. The `espar_heater` climate entity appears in Home Assistant automatically

**Next to the Pro:**

1. Wire the board to the bus (any connector above), heater off
2. Flash `esphome/espar-van-waveshare-s3.yaml` (change `name` / `friendly_name` at the top; entity names are in French, rename them freely)
3. Power the Pro off and on: it shows **MISMATCH — OK: Regroup**. Confirm, and keep *control unit* as temperature sensor
4. Read the rules in [docs/cohabitation.md](docs/cohabitation.md) before changing anything that is sent on the bus. **Never flash while the heater runs.**

ESPHome 2026.12 and later use ESP-IDF 6, which dropped the CAN driver the component uses: the ESP-IDF configs pin `version: 5.5.6`. Arduino configs are not affected.

Full ESPHome setup: [esphome/README.md](esphome/README.md)

---

## Repository structure

```
espar-airtronic-esphome/
├── ESPAR_CAN_Signal_Map.md     # Decoded signal reference — all frames, states, fault codes
├── ESPAR_CAN_Fault_Analysis.md # Fault capture analysis — methodology and frame-by-frame decode
├── docs/
│   ├── protocol-reference.md   # All decoded CAN frames, payloads, encoding
│   ├── cohabitation.md         # The ESP32 as control unit 2 next to an EasyStart Pro
│   ├── uds-diagnostics.md      # Read-only UDS identifiers, D2 combustion phases
│   ├── hardware-setup.md       # Wiring, connectors, pinout
│   ├── hardware/               # Board notes (Waveshare ESP32-S3-RS485-CAN)
│   ├── experiments/            # Controller ID, heater regulation
│   └── fault-codes.md          # P-code table + confirmed D3 fault codes + remaining capture targets
├── captures/
│   ├── README.md               # How captures were taken, equipment, settings
│   ├── normal-operation/       # All RE phase captures, renamed descriptively
│   ├── easystart-pro-session/  # Full 71k-frame EasyStart Pro session (split)
│   ├── d2-24v-easystart-pro/   # Airtronic D2 24 V captures (wake-up, fan, heat, Pro init burst)
│   └── fault-codes/            # Outlet obstruction + fuel line pinch captures (two confirmed)
├── esphome/
│   ├── espar-heater.yaml       # Ready-to-use ESPHome config (WeAct, replaces the Pro)
│   ├── espar-heater-full.yaml  # Same, with every diagnostic entity
│   ├── espar-heater-waveshare-s3.yaml  # Waveshare board, replaces the Pro
│   ├── espar-van-waveshare-s3.yaml     # Waveshare board, next to the Pro (control unit 2)
│   ├── espar-capture-waveshare-s3.yaml # Listen-only capture firmware
│   └── components/espar_can/   # External component source
├── arduino/
│   ├── CAN_CSV_WeAct.ino           # Full controller sketch (HEAT/FAN/OFF + serial)
│   ├── CAN_CSV_WeAct_Listen.ino    # Passive listen-only sketch for captures
│   └── ESPAR_CAN_Tester_WeAct.ino  # WeAct DevBoard test sketch with fault detection
└── tools/
    ├── decode.py               # CSV annotation + SavvyCAN format converter
    ├── esphome_log_to_csv.py   # ESPHome logs → SavvyCAN CSV
    └── capture_summary.py      # Capture summary: IDs, controller identity, init burst, UDS
```

---

## Known issues

- **Boot sync (~20s delay, replace-the-Pro mode)** — reported on the S3 B2L with the WeAct; not checked on the D2 24 V. Since then the component resends its init burst every 150 ms until the heater answers, which may cover this case [UNCONFIRMED]. Original note: The ESP32 must restart when heater power is applied to complete the CAN handshake. A relay wired to heater power triggers the restart automatically; expect ~20s before the climate entity becomes active after powering the heater.
- **Heartbeat jitter:** The heater occasionally gaps its 0x625 heartbeat by >5s. The component tolerates up to 10s before declaring a disconnect. Occasional "heartbeat lost" log messages at longer intervals are expected and self-recover.

---

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). The highest-value contributions right now are testing on heater variants other than the B2L Gasoline and the D2 diesel, the next-to-the-Pro mode on other installations, and additional fault captures to identify remaining D3 fault code bits (low voltage, ignition failure, sensor disconnect).

---

## Acknowledgments

This project is better for the people who've shared captures, hardware and research:

- **[@rhd944dot1](https://github.com/rhd944dot1):** a second Airtronic S3 B2L near sea level for captures and comparison, real EasyStart Pro data for the controller-ID work, and checking the diagnostics on the Airtronic: which identifiers apply, and what they read in each operating state.
- **[@farnham26](https://github.com/farnham26):** his Hydronic S3 research ([esphome-s3-hydronic-cs](https://github.com/farnham26/esphome-s3-hydronic-cs)) documented the diagnostic addresses (0x7A0 → 0x73C), identifiers and scalings, most of which carry over to the Airtronic.
- **Greg** ([@gregoryxxxxxx](https://github.com/gregoryxxxxxx)): spotted that P000342's "ADR" is Eberspächer's dangerous-goods mode, not a bus address, and shared Airtronic M2 findings (PAUSE and AFTER-RUN states, the 0x2C6 model ID, heater-side regulation).

---

## License

MIT — see [LICENSE](LICENSE). Use it, fork it, build on it.

*Maintained by [@TrooperDuper](https://github.com/TrooperDuper)*
