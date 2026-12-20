# Firmware tests (on the PC, no hardware)

```bash
pytest tests/firmware        # needs g++ and pytest; about 15 s
```

The **real** component sources (`espar_can.cpp`, `espar_can_coh.cpp`, `espar_can_pro.cpp`)
are built on the PC against small stand-in headers (`stubs/`) and run by `sim.cpp` with a
simulated clock and a simulated CAN bus. A scripted EasyStart Pro (or a recorded capture)
talks on that bus; the tests check every frame the firmware sends and every state it
publishes. Nothing in the component is changed for the tests.

What is checked:

| File | |
|---|---|
| `test_cohabitation.py` | the board as control unit 2: the exact request frames that worked on the heater (fan, heat, stop, setpoints, run times), 4 frames 150 ms apart, the change counter and the 3 tries, `0xF0` = the Pro's order, silence on a sleeping bus, clock and timer frames, roll call |
| `test_listening.py` | the 7 captures of `captures/d2-24v-easystart-pro/` replayed; heater states; the Pro's timers, clock, room temperature; flash storage; diagnostics |
| `conftest.py` → `check_safety()` | in every scenario: never a frame on the Pro's IDs, only unit-2 IDs, only **read** requests on UDS |

What these tests cannot tell: how a real Pro and a real heater react (timing on the wire,
MISMATCH, what the Pro accepts). **A change in what is sent on the bus still needs a test on
a heater**; a change in names, decoding or entities does not.

The YAML parts (frost protection, Wi-Fi power save) are not covered: they are compiled by
the CI only.

To see what the firmware does in a scenario, run the simulator by hand:

```bash
g++ -std=gnu++20 -w -Itests/firmware/stubs -Iesphome/components/espar_can tests/firmware/sim.cpp \
    esphome/components/espar_can/*.cpp -o /tmp/sim
printf 'boot\nrx 3000 60D 0D 10 45 73 04 20 70 00\nrx 3003 54 00 00 FE FF A8 02 00 00\nat 4000\n' | SIM_LOG=1 /tmp/sim
```
