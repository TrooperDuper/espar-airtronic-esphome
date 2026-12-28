# Waveshare ESP32-S3-RS485-CAN on a 24 V Airtronic D2

> Status: **tested** on 2026-11-29: listen-only captures, then control with the `espar_can`
> component (fan, heat, off, read-only diagnostics) with the EasyStart Pro unplugged.
> Tested hardware: Eberspächer **Airtronic D2, 24 V**, controlled by an **EasyStart Pro** (CAN);
> Waveshare ESP32-S3-RS485-CAN, DIN-rail enclosure version; firmware
> [`esphome/espar-capture-waveshare-s3.yaml`](../../../esphome/espar-capture-waveshare-s3.yaml) (listen-only)
> and [`esphome/espar-heater-waveshare-s3.yaml`](../../../esphome/espar-heater-waveshare-s3.yaml) (control).
> Board facts: [Waveshare wiki](https://www.waveshare.com/wiki/ESP32-S3-RS485-CAN),
> [schematic PDF](https://files.waveshare.com/wiki/ESP32-S3-RS485-CAN/ESP32-S3-RS485-CAN-Schematic.pdf).
> Harness facts: Eberspächer *Technical Description Airtronic S2 / M2*, 25.2720.90.0001.0D, 02.2020,
> §5.2 parts list (p. 28), §5.3.2 "Cable harness 12 V / 24 V" (p. 30), §5.4.1 EasyStart Pro (p. 32).

---

## Board facts

| Item | Value |
|---|---|
| MCU | ESP32-S3R8, 16 MB flash, 8 MB PSRAM |
| USB-C | native USB of the S3 (`303a:1001` USB JTAG/serial): flashing works without touching BOOT/RESET |
| CAN transceiver | NXP **TJA1051T/3**, **galvanically isolated** (digital isolator + B0505LS-1W DC-DC) |
| CAN TX / RX | **GPIO15** / **GPIO16** |
| Top terminal block | 4 screws: RS485 A+ / B− and CAN H / L. **No CAN ground terminal** |
| Power input | screw terminal **7–36 V DC** → series diode → SMAJ36CA TVS → buck. Takes 24 V directly |
| 4-pin cable (2.0 mm header) | 3V3, GND, GPIO1, GPIO2 — expansion header, not used here |
| 120 Ω termination | yellow jumper on a 3-pin header marked **`120R | NC`**, one for RS485 and one for CAN, under the top terminal block, **inside the case** |
| USB + DC input together | **never** (Waveshare FAQ: "this may risk damaging the module") |

### The CAN 120 Ω is ON out of the box

The wiki says the 120 Ω is "NC by default". **On the enclosed board tested here, both jumpers were
on `120R`.** Measured between CAN H and CAN L of the bus, heater unpowered:

| Setup | Measured |
|---|---|
| Bus without the board | 60 Ω (the harness's two 120 Ω) |
| Bus with the board, CAN jumper on `120R` | **40 Ω** (a third 120 Ω in parallel) |
| Bus with the board, CAN jumper moved to `NC` | 60 Ω |

The Airtronic harness already has both terminations, so **open the case and move the CAN jumper
to `NC`** before connecting. The case has clips, no screws. The RS485 jumper can stay as it is.

---

## The harness

The Airtronic S2/M2 harness (12 V and 24 V) has two 4-pin connectors on the same CAN bus (p. 30):

| Connector | Role | Pin 1 | Pin 2 | Pin 3 | Pin 4 |
|---|---|---|---|---|---|
| **-XB6/4** | EasyStart Pro | RD +Bat (fuse F2) | BU/RD **CAN H** | BN ground | BU/BK **CAN L** |
| **-XB6/1** | EasyScan diagnostics | BN ground | BU/RD **CAN H** | RD +Bat (fuse F2) | BU/BK **CAN L** |

- **-XB6/1** is a stub of the bus, closed by the mating cap **-XS6/1** (black, with a pull loop),
  which holds **-R3, 9.2 kΩ** between CAN H and CAN L ("terminating resistor, stub line").
  9.2 kΩ in parallel with 60 Ω is 59.6 Ω: removing the cap makes no measurable difference.
- The two **120 Ω (-R2)** terminations are inside the harness.
- Fuse holder -A30 (p. 30): **F1** feeds the heater (the parts list gives **10 A for 24 V**, 20 A for 12 V);
  **F2, 5 A** feeds the EasyStart Pro and pin 3 of -XB6/1. With F1 pulled, the Pro stays powered and
  shows "heater not connected".

---

## Wiring used

```
  -XB6/1 diagnostic stub (wires cut, harness side kept, joined with lever connectors)
  BU/RD  CAN H  ──── orange ───┐  twisted pair, ~30 cm
  BU/BK  CAN L  ──── blue ─────┘
                                └──►  board CAN H / CAN L
  Board power: USB-C (laptop / power bank) during the tests.
  Alternative: 24 V battery → 1 A fuse → board DC +, battery − → DC −. Never both.
  CAN jumper on NC. EasyStart Pro stays connected on -XB6/4.
```

- **No ground link between the board's isolated CAN side and the vehicle**: the terminal block has
  no CAN ground. Reception and transmission both worked without one.
- Wire colours on the D2 24 V harness match the S2/M2 drawing.

---

## ESPHome settings for this board

```yaml
esp32:
  board: esp32-s3-devkitc-1
  flash_size: 16MB
  framework:
    type: esp-idf

logger:
  hardware_uart: USB_SERIAL_JTAG

canbus:
  - platform: esp32_can
    tx_pin: GPIO15
    rx_pin: GPIO16
    can_id: 0
    bit_rate: 500kbps
    rx_queue_len: 64   # see below
```

For the `espar_can` component, set `can_tx_pin: 15` and `can_rx_pin: 16` instead (see
[`esphome/espar-heater-waveshare-s3.yaml`](../../../esphome/espar-heater-waveshare-s3.yaml)).

**`rx_queue_len`:** the EasyStart Pro sends its 18-frame init burst about 4 ms per frame. With the
default RX queue and one log line per frame, 7 of the 18 frames were lost. With `rx_queue_len: 64`
the burst was complete.

---

## Test log

| Date | Test | Result |
|---|---|---|
| 2026-11-29 | Bus resistance, heater off | 60 Ω without board, 40 Ω with board (120R jumper), 60 Ω after jumper → NC |
| 2026-11-29 | Flash over USB-C, OTA over Wi-Fi | OK |
| 2026-11-29 | Listen-only reception, 500 kbps | OK — 27 frames/s idle burst, 55 frames/s while heating or in fan mode, no unknown IDs |
| 2026-11-29 | Fan, setpoints, heating, after-run, Pro power-up | captured; findings in [captures/d2-24v-easystart-pro/README.md](../../../captures/d2-24v-easystart-pro/README.md) |
| 2026-11-29 | Control with `espar_can`, Pro unplugged | fan, heat, off and read-only diagnostics OK, no fault |
| 2026-11-29 | Control with `espar_can`, Pro plugged in | the idle Pro wakes and takes over; heater ignores the component, no fault |
