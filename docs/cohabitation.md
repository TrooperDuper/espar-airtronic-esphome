# Cohabitation with an EasyStart Pro — the node as control unit 2

> [!NOTE]
> Tested on one installation only: **Airtronic D2 24 V** (25.2726.01.5001 0E, software 05.05.10) with an
> **EasyStart Pro** (SW 2:00:20:00, HW Z003 R1) and a **Waveshare ESP32-S3-RS485-CAN**, December 2026.
> Everything below was seen on that bus. Points marked [UNCONFIRMED] are readings that fit what was seen
> but were not proven by a contradicting test.

The EasyStart system accepts two control units on one CAN bus (Eberspächer: "Pro + Pro" and
"Pro + Web" are supported; unit 1 and unit 2 are defined at the first commissioning). The
`espar_can` component can be that **unit 2**: the Pro stays plugged in and in charge, Home
Assistant asks the Pro, and the Pro runs the heater and shows it on its screen.

Firmware: [`esphome/espar-heater-cohabitation.yaml`](../esphome/espar-heater-cohabitation.yaml).
Code: [`espar_can_coh.cpp`](../esphome/components/espar_can/espar_can_coh.cpp) (unit 2),
[`espar_can_pro.cpp`](../esphome/components/espar_can/espar_can_pro.cpp) (the Pro's frames decoded).

## What works

| Function | How | Result |
|---|---|---|
| Fan on / off | request on `0xF9` | the Pro shows it and runs it within 0.5 s (4 of 4) |
| Heat with setpoint and duration | request on `0xF9` | heat 19, 21, 25, 30 °C, 30–720 min taken; setpoint changes during a run taken |
| Stop | request on `0xF9` | heat and fan stopped; normal cooldown |
| Clock | `0x10B` | the Pro takes the time at once |
| Timer 1–3 | `0x103`–`0x105` | written into the Pro (checked in its menu) |
| Bus sleep | roll-call answer | the bus still falls asleep |
| Pro power cut, node powered | roll-call answer | pairing kept, no MISMATCH (2026-12-22) |
| Diagnostics | UDS read-only on `0x7A0` | read while the Pro runs the heater, no error on the Pro |

Not proven yet: an **active** timer written by the node that starts a run by itself (tried once,
before the rule "0xF0 repeats the Pro" existed: the Pro started the timer, the heater did not —
very probably because the node's `0xF0` still said Off).

## Setup (registering the node)

1. Flash the firmware with cohabitation on and let it run.
2. Power-cycle the Pro (or wait): it shows **MISMATCH — OK: Regroup** (code P001701, "change
   device at CAN bus").
3. Confirm. The Pro calls the roll, the node answers, then the commissioning questions follow
   (temperature sensor: keep *control unit*).

To remove the node: switch cohabitation off, power-cycle the Pro, confirm the MISMATCH.
A silent unit 2 also gives MISMATCH at the Pro's next power-up, so the node answers the roll
call by itself.

**Power cuts:** when the Pro alone loses power and the node stays powered, the pairing is kept: the
node answers the roll call and no MISMATCH appears (seen 2026-12-22; the Pro had lost its clock and
timers, the node set the clock again). With a silent node the Pro shows MISMATCH about 14 s after its
power-up (measured the same evening). Not tested with the current firmware: the Pro and the node losing power together (same fuse). With earlier firmware that gave MISMATCH every time, and the regroup had to be confirmed again by hand. [UNCONFIRMED]
Possible next step: the node as unit 1 and the Pro as unit 2, so that a power cut re-pairs by itself. Swapping the roles worked on 13/12; what is missing is the room temperature:
unit 1 must send one (without it the heater went into "Emergency run"), and reading the Pro's
sensor when the Pro is unit 2 is not done yet. [UNCONFIRMED]

## CAN network management (NM)

Every node sends `0x600 + node` while it wants the bus awake, every 100 ms.

| Byte | Meaning |
|---|---|
| D1 | node number |
| D2 | `0x10` active wake-up; bit 0 = repeat-message request ("roll call") |
| D3 bit 0 | `0` just powered / regrouping, `1` running (D3–D8 otherwise: identity and type) |

| Node | NM ID | Who |
|---|---|---|
| `0D` | `0x60D` | control unit 1 (the Pro) — identity in D3–D5, e.g. `44 73 04` |
| `13` | `0x613` | control unit 2 |
| `25` | `0x625` | heater 1 |
| `26` | `0x626` | heater 2 (its status then moves to `0x2CE`–`0x2D0`) |

Power-up of a Pro: `0D 10 44` ~4 s → `0D 11 44` ~6 s (roll call) → `0D 11 45` ~2 s → quiet.
Wake-up by a button: `0D 10 45` ~4 s. The bus sleeps when no node sends NM any more; any frame
wakes the Pro (its screen stays off) and the heater.

## Unit 1 / unit 2

Unit 2 uses the frames of unit 1 shifted by **+0x9C**, and its own clock:

| Unit 1 (Pro) | Unit 2 | Content |
|---|---|---|
| `0x60D` | `0x613` | NM |
| `0x54`–`0x57` | `0xF0`–`0xF3` | order (mode, setpoint, room temperature) |
| `0x5C`–`0x6D` | `0xF8`–`0x109` | settings; `0x5D` → `0xF9` = request / event |
| `0x5E` | `0xFA` | countdown of a run (minutes left + counter, 4 frames every 60 s) |
| `0x65` | `0x101` | status (room value) |
| `0x66` | `0x102` | regroup state |
| `0x67`–`0x69` | `0x103`–`0x105` | timers 1–3 |
| `0x10A` | `0x10B` | clock |

How this was found: a node posing as unit 1 with a **lower identity** (`02 00 00` against the
Pro's `44 73 04`) made the real Pro start as unit 2 and send all of the above (2026-12-13). The
Pro then gave the unit-2 requests by hand and they were recorded. [UNCONFIRMED] the lowest
identity keeps unit 1 (seen once each way: with a higher identity the Pro stayed unit 1 and
restarted itself ~35 s later).

**A unit does not listen to its own IDs.** Every attempt to change the Pro through unit-1 IDs
was ignored: clock on `0x10A`, timer on `0x67`, fan on `0x54` from another node. The same data
on the unit-2 IDs was taken at once.

## Request frame `0xF9` (unit 2) / `0x5D` (unit 1)

| Byte | Meaning |
|---|---|
| D1 | `(counter << 2) \| state` — counter 1→2→3→1 per request, state 0 off, 1 on, 3 started by a timer |
| D2 | mode: `05` heat, `02` fan, `00` stop |
| D3–D4 | duration, minutes, LE (`D0 02` = 720); `FF 7F` = no end ("∞" on the Pro, its own `0x5D 05 05 FF 7F 00 00 DC 00` heard on 2026-12-22; no `0x5E` countdown during such a run) |
| D5–D6 | `00 00` |
| D7–D8 | setpoint, 0.1 °C LE (`BE 00` = 19.0 °C); `FE FF` = none |

Examples: fan 30 min `09 02 1E 00 00 00 FE FF`, stop fan `0C 00 FF FF 00 00 FE FF`,
heat 19 °C 30 min `05 05 1E 00 00 00 BE 00`, stop heat `08 00 FF FF 00 00 FE FF`.
Sent 4 times, 150 ms apart. The Pro's own events use the same frame and the same counter
(power-up `04 …`, timer start `0F 02 0A 00 …`).

**A request whose counter equals the last one is ignored** (a second heat request with a new
setpoint changed nothing). The node follows the counter from every `0x5D` / `0xF9` it hears and,
if the Pro's `0x54` does not follow within ~1 s, sends again with the next counter (3 tries).

## Rules for unit 2

1. **`0xF0` repeats the Pro's `0x54`** (mode and setpoint) whenever the node is not asking for
   something; it shows the request for at most 0.7 s. Two different orders on the bus make the
   heater start and stop over and over (seen: 37 s of 09 ↔ 03, fuel pump clicking).
2. **`0xF0` D5–D6 carries the Pro's room temperature.** With `FF FF` ("no value") a run asked by
   unit 2 ran as "Emergency run" (the heater regulated on its own sensor).
3. **Nothing on `0xF0` until the Pro's `0x54` has been heard** (after a wake-up or a reboot), so
   a run in progress never sees an "Off" from unit 2.
4. Answer the roll call (`0x60D` D2 bit 0, or D3 bit 0 = 0) with NM `0x613` and the settings
   frames; send NM only around a wake-up, a roll call or a request, then let the bus sleep.
5. The unit that starts a run sends its countdown and stops it at the end.
6. Never flash while the heater runs (the node goes silent for ~15 s mid-run: stop seen).

## Regroup and MISMATCH

- `0x66` = `01 10`, `02 10`, `03 10`… (4 frames each, once a second) while a MISMATCH waits on
  the Pro's screen. At the end of a regroup, `0x66` D1 = regroup counter (`05`, `06`, `07`).
- MISMATCH appears when a control unit is added or missing (seen with node `13`, and after
  many numbers in `01`–`1F` at once; node `0E` alone was never counted), or when the heater moved
  to heater 2. The Pro's own code: P001701.
- At the end of the commissioning the Pro sends its settings once with "changed" flags (e.g.
  `0x63` `9E 01 01 01`, timers with counter 1). These are not new settings.

## Clock and timers

Clock `0x10A` / `0x10B`, 6 bytes: B0 bits 0–2 weekday (Monday = 0, `0x10 |`), B1 bits 2–7
minute and bits 0/1 = weekday set / time set, B2 bits 0–5 second and bits 6–7 change counter,
B3 `0x20 | hour`, B4 `10`, B5 `07` (after a change; `01` at power-up). The Pro restarts at
Monday 00:00 "not set" after a power cut.

Timers `0x67`–`0x69` / `0x103`–`0x105`: B0 setpoint 0.1 °C, B1 weekdays (bit 1 Monday … bit 7
Sunday), B2 `0x20 | hour`, B3 minute, B4 mode (01 heat, 02 fan), B5 bit 7 active + minutes,
B6 change counter, B7 `00`. Factory value: `BE 3E 27 00 01 1E 00 00` (Mon–Fri 07:00, heat
19 °C, 30 min, inactive). The heater does not run timers by itself: the Pro does.

## Tried and settled (December 2026)

| Test | Result |
|---|---|
| Node posing as a second Pro on `0x60D` / `0x54` (clone, same or other identity) | the Pro wakes and sends Off; Off wins; no cohabitation |
| Fan on `0x54` with NM on `0x60E` (node `0E`) | ignored (unit-1 ID) |
| Fan on `0x50`–`0x53`, `0x58`–`0x5B` | no reaction, with or without the Pro |
| Clock / timer on `0x10A` / `0x67` (all flag combinations, exact Pro layout) | ignored by the Pro |
| NM on every node number `01`–`FF` | `20`–`2F` move the heater to heater 2 (`0x626`, `0x2CE`); many numbers in `01`–`1F` at once: heater alert (`0x2C4` D3 `04` / D4 `80`) and P000342; one number alone: no reaction |
| `0x63` D3 `00` / `01` | `01` = room value available (9 of 9 Pro power-ups); no effect on the Pro |
| Read of every UDS identifier `0000`–`FFFF` (read-only `0x22`) | 59 answers (`F18B`–`F1F5`, `FD00`–`FD46`, `FEFF`); no ADR / "single control unit" flag |

Fault codes left by these tests (all cleared with the Pro's workshop menu): P000307 (CAN error
in the heater), P000440 (control unit timeout), P000342 (too many control units), P00030A on the
Pro (two testers at once on `0x7A0`).

## Open

- The node as **unit 1** with the Pro as unit 2 (either one could then be unplugged).
- "Other CU" as temperature source in the commissioning (a room value sent by the node).
- An active timer written by the node, with the rules above.
