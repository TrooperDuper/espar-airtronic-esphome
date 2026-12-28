# Airtronic D2 24 V + EasyStart Pro — listen-only captures

First captures from a **diesel Airtronic D2, 24 V**, controlled by an **EasyStart Pro**, taken on
2026-11-29. The protocol is the same as on the S3 B2L gasoline 12 V: same CAN IDs, same encodings,
no unknown ID. The differences are listed below.

## Equipment

| Item | Setting |
|---|---|
| Heater | Eberspächer Airtronic D2, 24 V (S2/M2 harness) |
| Controller | EasyStart Pro, 0x60D identity `44 73 04` |
| CAN hardware | Waveshare ESP32-S3-RS485-CAN, isolated TJA1051, **CAN 120 Ω jumper moved to NC** (see [hardware notes](../../docs/hardware/waveshare-esp32-s3-rs485-can/README.md)) |
| Connection | -XB6/1 diagnostic stub, CAN H / CAN L only, board powered from USB |
| Firmware | [`esphome/espar-capture-waveshare-s3.yaml`](../../esphome/espar-capture-waveshare-s3.yaml), TWAI in hardware **LISTEN_ONLY** (no frame, no ACK sent) |
| Conversion | ESPHome log → CSV with `tools/esphome_log_to_csv.py`, summary with `tools/capture_summary.py` |
| Bus speed | 500 kbps |

CSV format is the same as the other captures. Time stamps are in µs from the ESP32 boot, not from 0.
Files `*.marks.txt` list the marker button presses as `marker number,time stamp`. The marker was
pressed just before an action on the EasyStart Pro.

Files 01–06 were recorded with the default ESP32 RX queue. File 07 was recorded with
`rx_queue_len: 64`; with the default queue, 7 of the 18 init-burst frames were lost.

## Files

| File | What happened | Markers |
|---|---|---|
| `01-first-contact.csv` | Heater powered up while listening: one wake burst, then the bus goes silent | — |
| `02-wake-on-button.csv` | One short press on the Pro (screen wake only) | 1 = just before the press |
| `03-fan-on.csv` | Fan mode started from the Pro (Pro default fan duration 30 min) | 2 = fan on, 3 = Pro screen goes dark |
| `04-fan-off.csv` | Fan stopped from the Pro, then the Pro fault menu was browsed (two wake bursts) | 4 = off |
| `05-setpoints-start-heat.csv` | Setpoint set to minimum, maximum, 20 °C, 25 °C. **Setting a setpoint starts heating on this Pro** | 5 = 8 °C, 6 = 38 °C, 7 = 20 °C, 8 = 25 °C |
| `06-heating-off-afterrun-pro-powerup.csv` | ~15 min heating at 25 °C, off, 4 min after-run, then Pro fuse F2 pulled and refitted | 9 = off, 10 = fuse out (late), 11, 12 = fuse back |
| `07-pro-powerup-init-burst.csv` | Pro fuse F2 (5 A) pulled ~100 s and refitted: **complete init burst** | 1 = fuse out, 2 = fuse back |

## Findings

### Same protocol as the S3 B2L

IDs seen: 0x054–0x057, 0x065, 0x60D (Pro); 0x2C4, 0x2C5, 0x2C6, 0x625 (heater); 0x05C–0x06D and
0x10A (Pro init burst). No other ID, no UDS traffic. Decoding that matches the existing docs:

| Event | Frames |
|---|---|
| Fan | 0x54 `01 02 …`; 0x2C4 D1 → `0x21` 4.2 s later |
| Heat at 8 / 38 / 20 / 25 °C | 0x54 `01 05 50 00`, `01 05 7C 01`, `01 05 C8 00`, `01 05 FA 00` |
| Heating | 0x2C4 D1 = `0x09`, D2 = `0x00` throughout (no altitude flag at this site) |
| Off after heating | 0x2C4 `03 08` (after-run) for **240 s**, then `03 00` |
| Off after fan | 0x2C4 back to `03 00` in < 1 s, no after-run |
| 0x2C4 D5–D6 | heater's own temperature when idle / fan; the Pro's room temperature while heating |
| 0x625 D2 | `0x10` while the heater runs (fan or heat), `0x00` when idle |

### 0x2C6 is the heater's setpoint range [HYPOTHESIS]

| Heater | 0x2C6 | As (°C × 10) LE |
|---|---|---|
| Airtronic D2 24 V (this) | `50 00 7C 01` | min **8.0 °C**, max **38.0 °C** |
| S3 B2L 12 V (existing captures) | `32 00 7C 01` | min 5.0 °C, max 38.0 °C |

The EasyStart Pro on this heater accepts setpoints from **8 to 38 °C** (its manual says 14–36 °C),
which is exactly the range in 0x2C6. Not confirmed on the S3: check whether its Pro goes down to 5 °C.

### The bus sleeps when the Pro is idle

With the Pro screen dark and the heater idle, **the bus is silent** (0 frames). A button press on the
Pro wakes it: a burst of ~270 frames over **~5 s** (~27 frames/s), starting with 0x60D, then silence
again although the screen stays on for about a minute. The bus stays awake (~55 frames/s) the whole
time the heater runs (fan, heat, after-run) and goes quiet ~10–20 s after it returns to idle.

Every wake burst starts with 0x2C4 = `00 00 00 00 FE FF 00 00` and 0x2C6 = `FE FF FE FF`, then the
normal values ~200 ms later.

Consequence for a listen-only node: heater state is only visible while the Pro is in use or the
heater runs.

### Init burst

Sent 4 times, ~4 ms per frame, ~2 s after the first 0x60D, in this order:
0x62, 0x66, 0x10A, 0x5C, 0x5D, 0x5E, 0x5F, 0x60, 0x61, 0x63, 0x64, 0x67–0x6C, 0x6D.
Identical to the documented values except:

| ID | This Pro | Documented | Meaning |
|---|---|---|---|
| 0x62 D8 | `F0` | `F1` | differs per Pro (`F1`, `F2` already seen); the heater does not check it ([controller-id](../../docs/experiments/controller-id.md)) |
| 0x6D D8 | `F0` | `F0` | same |
| 0x63 D1 | `1E` | `32` | temperature offset (0x1E − 50) / 10 = **−2.0 °C**. **Confirmed**: the owner set −2 °C on this Pro |
| 0x10A | `10 00 01 20 10 01` (DLC 6) | — | clock reset to Monday 00:00 by the power cut |

### Other observations

- The Pro's fault menu does not generate UDS traffic: browsing it only produced normal wake bursts.
- 0x065 D3 cycles 01 / 02 / 03 between bursts, as documented.

## Control tests with the component (no CSV, ESPHome logs only)

Firmware [`esphome/espar-heater-waveshare-s3.yaml`](../../esphome/espar-heater-waveshare-s3.yaml)
(`espar_can` with `can_tx_pin: 15`, `can_rx_pin: 16`), default identity `82 B6 09` / `F1`,
`room_sensor: heater`. Heater D2 24 V, 2026-11-29.

### EasyStart Pro unplugged — works

| Command from the component | Heater (0x2C4) | Delay |
|---|---|---|
| FAN_ONLY | FAN | 4.3 s |
| OFF (from fan) | IDLE | 0.3 s |
| HEAT 20 °C | HEATING, flame confirmed by the owner | 0.7 s |
| OFF (from heat) | COOLDOWN, then IDLE | **240 s** after-run, same as with the Pro |

No fault. The heater accepted the default identity, which differs from its own Pro (`44 73 04` / `F0`).

Read-only diagnostics after ~14 min of heating: supply voltage 26.5 V, 1,676.8 operating hours,
fault memory empty.

With `room_sensor: heater` the heater regulates on its intake sensor (12.7 °C at start, colder than
the cabin), so it runs near full power. A cabin sensor (`room_sensor: controller`) is needed for
Pro-like comfort.

### EasyStart Pro plugged in, idle, screen dark — does not work

1. Component in CAN Standby, Pro plugged in: the Pro boots, sends its init burst and goes quiet ~18 s later.
2. Standby off: **the Pro starts transmitting again within the same second, screen still dark**.
   The component reports "Other controller on bus (0x60D ID 44 73 04)", CAN error-passive, RX queue full.
3. FAN_ONLY sent twice from the component: **the heater stays IDLE**. [HYPOTHESIS] the woken Pro keeps
   sending 0x54 Off on the same IDs, and the heater follows it.
4. Standby back on: the Pro goes quiet 6 s later.

**No fault stored**: the component's UDS fault-memory read was empty and the Pro's own fault menu showed
"no error" for the heater, after two ~30 s overlaps.

[HYPOTHESIS] The maintainer saw P000342 when the component cloned his own Pro's identity (`82 B6 09`
on both). Here the identities differed and no P000342 was stored. P000342 might be tied to a duplicate
0x60D identity rather than to two controllers as such. The overlaps here were short; a longer test is
needed before drawing a conclusion. Either way, the component cannot command the heater while an
idle Pro is plugged in.
