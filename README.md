# Espar Airtronic S3 B2L — CAN Bus Reverse Engineering & ESPHome Controller

> Control and monitor your Espar Airtronic S3 gasoline heater from Home Assistant via CAN bus — no OEM controller required.
>
> Or keep your EasyStart Pro: the ESP32 can also join the bus as **control unit 2**, next to a plugged-in Pro (tested on an Airtronic D2 diesel 24 V).

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![ESPHome](https://img.shields.io/badge/ESPHome-2026.3+-blue)](https://esphome.io)
[![Hardware](https://img.shields.io/badge/Hardware-WeAct%20CAN485-green)](https://github.com/WeActStudio/WeActStudio.CAN485DevBoardV1_ESP32/tree/master)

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

Since then a second way to use it was added: **keep the EasyStart Pro plugged in**. The ESP32 joins the bus as control unit 2, the role a second EasyStart Pro or an EasyStart Web takes. The Pro keeps its screen and buttons and stays in charge; Home Assistant asks the Pro to heat, run the fan or stop. If Home Assistant or the ESP32 is down, the Pro still works.

This repository documents everything collected along the way — every raw capture, every failed hypothesis, every frame payload that finally made sense — so the next person doesn't start from zero.

**This project was developed in collaboration with Claude (Anthropic's AI assistant).** The reverse engineering methodology, ESPHome component architecture, and documentation were built through an iterative human-AI collaboration. All decisions and hardware verification were done by the author; the AI assisted with analysis, code generation, and documentation.

---

## What's working

- ✅ Full HEAT / FAN ONLY / OFF control from Home Assistant climate entity
- ✅ Real-time heater state monitoring (STARTUP / HEATING / FAN / IDLE)
- ✅ Heating sensor (follows the heater's HEATING state)
- ✅ Temperature setpoint encoding confirmed at 66°F, 75°F, 78°F, and 80°F
- ✅ Behavioral fault detection (failed starts, heartbeat loss, lockout)
- ✅ CAN fault state decoded — `0x2C4 D1=0x0B` with named fault codes (flame loss, overtemperature)
- ✅ WS2812 RGB LED status indicator
- ✅ ESPHome external component — drop-in, no custom firmware needed
- ✅ Airtronic D2 diesel 24 V — same CAN protocol as the S3 B2L, the component runs it as it is ([docs/d2-24v.md](docs/d2-24v.md))
- ✅ Cohabitation with a plugged-in EasyStart Pro (ESP32 as control unit 2): heat with setpoint and run time, fan, stop, the Pro's clock and timers ([docs/cohabitation.md](docs/cohabitation.md)) — tested on the D2 24 V only
- ✅ The EasyStart Pro's own frames decoded, listen only (room temperature, setpoint, timers, clock)
- ✅ Read-only heater diagnostics (flame, voltage, phase, fuel use, hours, fault memory)
- ✅ Home Assistant card for the cohabitation config, FR / EN / DE ([ha-card/](ha-card/README.md)), and a web page served by the board itself
- ✅ Tests without hardware: the component runs on a PC next to a scripted EasyStart Pro and the recorded captures ([tests/firmware/](tests/firmware/README.md))

## What's still open

- ⚠️ Tested on two heaters only: Airtronic S3 B2L Gasoline 12V (ESP32 replaces the Pro) and Airtronic D2 Diesel 24V (both modes) — other variants untested
- ⚠️ Cohabitation was only tested on one setup: Airtronic D2 24 V + Waveshare board. Not tried yet on an S3 B2L or with the WeAct board.
- ⚠️ Cohabitation: a power cut of the Pro and the ESP32 together is not tested with the current firmware (see [known issues](#known-issues))
- ⚠️ Boot sync requires heater power and ESP32 to start together (see [known issues](#known-issues))

See the [open issues](../../issues) for details and ways to contribute.

---

## Hardware

| Component | Notes |
|---|---|
| [WeAct CAN485 V1.0 (ESP32)](https://github.com/WeActStudio/WeActStudio.CAN485DevBoardV1_ESP32/tree/master) | ESP32 + onboard CAN transceiver. No external level shifter needed. The onboard 120Ω termination switch must be OFF — the WeAct taps mid-bus and is not a bus endpoint. |
| [Waveshare ESP32-S3-RS485-CAN](docs/hardware/waveshare-esp32-s3-rs485-can/README.md) | ESP32-S3 + onboard CAN transceiver, powered from 12 V or 24 V. Move the CAN 120 Ω jumper to **NC**. Never plug USB and the DC supply at the same time. Tested on the D2 24 V. |
| Molex MicroFit 3.0 dual-row connector | For tapping the heater harness without cutting wires |

You can tap CAN H/L at either connector — both are on the same bus:
- **XB10** (heater-side, 10-pin) — grey/blue = CAN H, green/yellow = CAN L
- **EasyStart Pro** (controller-side, 4-pin) — blue/red = CAN H, blue/black = CAN L
- **-XB6/1** (diagnostic connector of the S2/M2 harness, D2 24 V) — blue/red = CAN H, blue/black = CAN L

Wire colors vary by harness revision. See [docs/hardware-setup.md](docs/hardware-setup.md) for full pinout tables for both connectors.

---

## Quick start

1. Wire up hardware per [docs/hardware-setup.md](docs/hardware-setup.md)
2. Copy `esphome/components/` to your ESPHome config directory
3. Edit `esphome/espar-heater.yaml` — add your WiFi credentials and update the cabin temperature sensor entity ID
4. Flash via ESPHome (USB first time, OTA after)
5. The `espar_heater` climate entity appears in Home Assistant automatically

Full ESPHome setup: [esphome/README.md](esphome/README.md)

### Keeping your EasyStart Pro (cohabitation)

1. Connect CAN H / CAN L to the bus with the heater off. The Pro stays plugged in.
2. Use [`esphome/espar-heater-cohabitation.yaml`](esphome/espar-heater-cohabitation.yaml). Pick your board (`boards/`) and your network (Wi-Fi or Ethernet) at the top, keep or remove the optional parts (`packages/`: frost protection, Wi-Fi power save, CAN log), copy `esphome/secrets.yaml.example` to `secrets.yaml`, and flash. ESPHome 2026.12+ uses ESP-IDF 6, which dropped the CAN driver the component uses: the Waveshare board file pins ESP-IDF 5.5.6.
3. Register the ESP32: power the Pro off and on. It shows **MISMATCH — OK: Regroup**: confirm, and keep *control unit* as temperature sensor.
4. Home Assistant gets a thermostat (off / heat / fan), the run time, the Pro's room temperature, timers and clock, diagnostics, and an optional frost protection. Optional card: [`ha-card/`](ha-card/README.md).

**Never flash while the heater runs**: the board goes silent for ~15 s and the heater stopped mid-run. Never write over UDS. Read the rules in [docs/cohabitation.md](docs/cohabitation.md) before changing anything that is sent on the bus.

---

## Repository structure

```
espar-airtronic-esphome/
├── ESPAR_CAN_Signal_Map.md     # Decoded signal reference — all frames, states, fault codes
├── ESPAR_CAN_Fault_Analysis.md # Fault capture analysis — methodology and frame-by-frame decode
├── docs/
│   ├── protocol-reference.md   # All decoded CAN frames, payloads, encoding
│   ├── hardware-setup.md       # Wiring, connectors, pinout
│   ├── fault-codes.md          # P-code table + confirmed D3 fault codes + remaining capture targets
│   ├── uds-diagnostics.md      # Read-only diagnostics (identifiers, scalings)
│   ├── cohabitation.md         # ESP32 as control unit 2 next to the Pro: protocol, rules, setup
│   ├── d2-24v.md               # Everything found on the Airtronic D2 24 V, what is not proven yet
│   └── hardware/               # Board notes (Waveshare ESP32-S3-RS485-CAN)
├── captures/
│   ├── README.md               # How captures were taken, equipment, settings
│   ├── normal-operation/       # All RE phase captures, renamed descriptively
│   ├── easystart-pro-session/  # Full 71k-frame EasyStart Pro session (split)
│   ├── d2-24v-easystart-pro/   # D2 24 V: wake-up, fan, heat, after-run, Pro init burst
│   └── fault-codes/            # Outlet obstruction + fuel line pinch captures (two confirmed)
├── esphome/
│   ├── espar-heater.yaml       # Ready-to-use ESPHome config (ESP32 replaces the Pro)
│   ├── espar-heater-cohabitation.yaml  # Pro kept: ESP32 as control unit 2
│   ├── espar-heater-waveshare-s3.yaml  # Waveshare board replacing the Pro
│   ├── espar-capture-waveshare-s3.yaml # Listen-only capture firmware
│   ├── boards/ , packages/     # Board files and optional parts of the cohabitation config
│   └── components/espar_can/   # External component source
├── ha-card/                    # Home Assistant card for the cohabitation config
├── tests/                      # Tests without hardware (firmware on the PC, card)
├── arduino/
│   ├── CAN_CSV_WeAct.ino           # Full controller sketch (HEAT/FAN/OFF + serial)
│   ├── CAN_CSV_WeAct_Listen.ino    # Passive listen-only sketch for captures
│   └── ESPAR_CAN_Tester_WeAct.ino  # WeAct DevBoard test sketch with fault detection
└── tools/
    ├── decode.py               # CSV annotation + SavvyCAN format converter
    ├── esphome_log_to_csv.py   # ESPHome logs → SavvyCAN CSV
    └── capture_summary.py      # Capture summary
```

---

## Known issues

- **Boot sync (~20s delay):** The ESP32 must restart when heater power is applied to complete the CAN handshake. A relay wired to heater power triggers the restart automatically; expect ~20s before the climate entity becomes active after powering the heater.
- **Cohabitation — power cuts:** when the EasyStart Pro alone loses power and the ESP32 stays powered, the pairing is kept: the ESP32 answers the Pro's roll call, no MISMATCH (seen 2026-12-22). If the ESP32 is silent when the Pro powers up, the Pro shows MISMATCH about 14 s later. Not tested with the current firmware: the Pro and the node losing power together (same fuse). With earlier firmware that gave MISMATCH every time, and the regroup had to be confirmed again by hand. [UNCONFIRMED]
- **Heartbeat jitter:** The heater occasionally gaps its 0x625 heartbeat by >5s. The component tolerates up to 10s before declaring a disconnect. Occasional "heartbeat lost" log messages at longer intervals are expected and self-recover.

---

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). The highest-value contributions right now are testing on heater variants other than the B2L Gasoline, and additional fault captures to identify remaining D3 fault code bits (low voltage, ignition failure, sensor disconnect).

---

## Acknowledgments

This project is better for the people who've shared captures, hardware and research:

- **[@rhd944dot1](https://github.com/rhd944dot1):** a second Airtronic S3 B2L near sea level for captures and comparison, real EasyStart Pro data for the controller-ID work, and checking the diagnostics on the Airtronic: which identifiers apply, and what they read in each operating state.
- **[@farnham26](https://github.com/farnham26):** his Hydronic S3 research ([esphome-s3-hydronic-cs](https://github.com/farnham26/esphome-s3-hydronic-cs)) documented the diagnostic addresses (0x7A0 → 0x73C), identifiers and scalings, most of which carry over to the Airtronic.
- **[@flori4n](https://github.com/flori4n):** the Airtronic D2 24 V captures, the Waveshare ESP32-S3 board, cohabitation with a plugged-in EasyStart Pro (control unit 2), the Home Assistant card and the tests without hardware.
- **Greg** ([@gregoryxxxxxx](https://github.com/gregoryxxxxxx)): spotted that P000342's "ADR" is Eberspächer's dangerous-goods mode, not a bus address, and shared Airtronic M2 findings (PAUSE and AFTER-RUN states, the 0x2C6 model ID, heater-side regulation).

---

## License

MIT — see [LICENSE](LICENSE). Use it, fork it, build on it.

*Maintained by [@TrooperDuper](https://github.com/TrooperDuper)*
