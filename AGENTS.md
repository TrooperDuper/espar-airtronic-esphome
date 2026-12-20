# AGENTS.md — working on this repository

Instructions for anyone working on this code, people or AI coding assistants (any tool that reads
`AGENTS.md`). Human contributors: see also [CONTRIBUTING.md](CONTRIBUTING.md).

## What this is

An ESPHome external component (`espar_can`) that talks to Eberspächer / Espar Airtronic air
heaters over CAN (500 kbps, 11-bit IDs), plus reverse-engineering notes, captures and tools.

- Developed on an Airtronic **S3 B2L petrol 12 V** with a WeAct CAN485 board (upstream).
- Also tested on an Airtronic **D2 diesel 24 V** with an **EasyStart Pro** and a **Waveshare
  ESP32-S3-RS485-CAN** board (this fork: listen-only capture, direct control with the Pro
  unplugged, cohabitation as control unit 2 next to the Pro).

## Layout

| Path | What |
|---|---|
| `esphome/components/espar_can/` | the component: `espar_can.cpp/.h` (Pro emulation, diagnostics), `espar_can_coh.cpp` (cohabitation), `espar_can_pro.cpp` (the Pro's frames decoded, listen only), `__init__.py` (YAML schema) |
| `esphome/espar-heater.yaml`, `espar-heater-full.yaml` | upstream configs (WeAct board, component replaces the Pro) |
| `esphome/espar-heater-waveshare-s3.yaml` | Waveshare board, component replaces the Pro (Pro unplugged) |
| `esphome/espar-heater-cohabitation.yaml` + `boards/` + `packages/` | Pro kept: cohabitation (control unit 2); board, network and options chosen at the top |
| `ha-card/` | Home Assistant card for the cohabitation config |
| `esphome/espar-capture-waveshare-s3.yaml` | listen-only capture firmware (hardware LISTENONLY, sends nothing) |
| `docs/` | protocol, UDS diagnostics, fault codes, cohabitation, hardware |
| `captures/` | raw CAN captures (SavvyCAN CSV) |
| `tools/` | capture decoding (`decode.py`, `capture_summary.py`, `esphome_log_to_csv.py`) and their tests |

## Build and check

ESPHome in a container (no local Python environment needed):

```bash
cd esphome
alias esphome='podman run --rm -it --network host -v "$PWD":/config:Z -v "$PWD/../../.esphome-cache":/cache:Z ghcr.io/esphome/esphome:stable'
esphome config espar-heater-cohabitation.yaml    # schema check
esphome compile espar-heater-cohabitation.yaml   # full build
```

Tests without hardware (firmware on the PC next to a scripted Pro, card in a headless Chrome):

```bash
pytest tests tools/tests     # needs g++; run them before every commit that touches the component or the card
```

A change in what is **sent on the bus** needs new expected frames in `tests/firmware/` and a test on a heater.

`secrets.yaml` is not in git: copy `secrets.yaml.example`. Compile every config you touched
(`docker` works the same as `podman`). Tool tests: `python3 -m unittest discover tools/tests`.

## Safety rules (combustion heater — read before changing what is sent on the bus)

1. **Never write over UDS.** Diagnostics are read-only: services `0x22` (ReadDataByIdentifier) and
   `0x19 02` (ReadDTCInformation) on `0x7A0` only. Never `0x2E`, `0x31`, `0x34`, `0x10 02`, `0x14`
   or anything else that writes, resets, clears or reprograms: it could brick or re-code the heater.
   Clearing the fault memory is done with the EasyStart Pro's workshop menu or EasyScan.
2. **Two control units must never give different orders.** In cohabitation the node's `0xF0`
   repeats the Pro's `0x54`; a different order makes the heater start and stop over and over.
   Read [docs/cohabitation.md](docs/cohabitation.md) before touching `espar_can_coh.cpp`.
3. **Never impersonate the Pro while it is on the bus** (same IDs `0x60D`, `0x54`–`0x57`, `0x5C`–
   `0x6D`, `0x10A`): use `start_in_standby: true` whenever a Pro may be present.
4. **Experiments: fan only, never heat**, the heater reachable and its fuse at hand, a CO detector
   in the vehicle. Stop at the first unexpected behaviour.
5. **Never flash (OTA) while the heater runs** in cohabitation: the node goes silent mid-run.
6. Never commit `secrets.yaml`, Wi-Fi credentials, keys, or private notes.

## Style

- C++: 2-space indent, `snake_case_` members, `UPPER_SNAKE` constants, non-blocking `loop()`;
  log levels as in CONTRIBUTING.md.
- Docs in English. Mark what is not proven `[UNCONFIRMED]` or `[HYPOTHESIS]`, and say which
  heater and which hardware a finding comes from.
- Entity names in the example configs are what Home Assistant entity IDs are built from: renaming
  one breaks dashboards and automations that use it.
- A claim about the bus needs a capture or a test that could have shown the opposite.
