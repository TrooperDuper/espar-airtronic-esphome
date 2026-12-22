"""What the board reads from the bus, and the recorded captures replayed through it."""
import pytest

from conftest import CAPTURES, FAN, OFF, check_safety, heat

CAPTURE_FILES = sorted(p.name for p in CAPTURES.glob("*.csv"))


# ── Recorded captures (Airtronic D2 24 V + EasyStart Pro, the board not on the bus) ──
@pytest.mark.parametrize("name", CAPTURE_FILES)
def test_capture_listening_only_sends_nothing(bench, name):
    b = bench(cohab=0, diag_standby=0)
    end = b.capture(name)
    assert b.run(end + 5000).tx == []


@pytest.mark.parametrize("name", CAPTURE_FILES)
def test_capture_listening_with_diagnostics_only_reads(bench, name):
    """Diagnostics while listening: only read requests on 0x7A0, nothing else."""
    b = bench(cohab=0, diag_standby=1)
    end = b.capture(name)
    r = b.run(end + 5000)
    check_safety(r, cohabitation=False)


@pytest.mark.parametrize("name", CAPTURE_FILES)
def test_capture_next_to_the_pro(bench, name):
    """As unit 2 next to the recorded Pro: only unit-2 IDs, the Pro's order repeated, and
    never a request, a clock or a timer that nobody asked for."""
    b = bench(cohab=1, diag_standby=1)
    end = b.capture(name)
    r = b.run(end + 5000)
    check_safety(r)
    orders = [x for x in r.rx if x.id == 0x54]
    for f in r.sent(0xF0):
        before = [x for x in orders if x.t <= f.t]
        assert before, f"0xF0 sent before any 0x54 of the Pro: {f}"
        assert f.data[:4] == before[-1].data[:4], f"0xF0 {f} differs from the Pro's order {before[-1]}"
    assert not [f for f in r.sent(0xF9) if any(f.data[:6])], "a request nobody asked for"
    assert not [f for f in r.sent(0x10B) if f.data[1] & 0x03], "a clock setting nobody asked for"
    for timer in (0x103, 0x104, 0x105):
        assert all(f.data[6] == 0 for f in r.sent(timer)), "a timer nobody asked for"


def test_capture_fan_run_is_followed(bench):
    """03-fan-on: the Pro starts the fan with its button; Home Assistant shows it."""
    b = bench(cohab=1, diag_standby=0)
    end = b.capture("03-fan-on.csv")
    r = b.run(end)
    assert "fan" in [c[1] for c in r.climate]
    assert "FAN" in r.values("heater_state")
    assert r.last("remote_room_temperature") is not None


def test_capture_heat_run_is_followed(bench):
    b = bench(cohab=1, diag_standby=0)
    end = b.capture("05-setpoints-start-heat.csv")
    r = b.run(end)
    assert "heat" in [c[1] for c in r.climate]
    assert "HEATING" in r.values("heater_state") or "STARTUP" in r.values("heater_state")


# ── Heater state (0x2C4 D1) ───────────────────────────────────────────────────
@pytest.mark.parametrize("d1,text", [("03", "IDLE"), ("02", "STARTUP"), ("08", "INIT"), ("09", "HEATING"),
                                      ("21", "FAN"), ("01", "COOLDOWN"), ("0B", "FAULT")])
def test_heater_state_text(bench, d1, text):
    b = bench(cohab=0, diag_standby=0)
    b.heater(3000, 5000, state=f"{d1} 00 00 00")
    r = b.run(5000)
    assert r.last("heater_state") == text


def test_wake_up_frame_is_named(bench):
    """The heater's first frame after a wake-up has D1 = 00: "WAKING", not "UNKNOWN"."""
    b = bench(cohab=0, diag_standby=0)
    b.heater(3000, 5000)                                  # idle, then the bus falls asleep
    b.frame(60_000, 0x2C4, "00 00 00 00 FE FF 00 00")     # wake-up: first frame
    b.heater(60_200, 62_000)
    assert b.run(62_000).values("heater_state") == ["IDLE", "WAKING", "IDLE"]


@pytest.mark.parametrize("name", CAPTURE_FILES)
def test_capture_has_no_unknown_heater_state(bench, name):
    b = bench(cohab=0, diag_standby=0)
    end = b.capture(name)
    assert "UNKNOWN" not in b.run(end).values("heater_state")


def test_regulating_temperature(bench):
    b = bench(cohab=0, diag_standby=0)
    b.heater(3000, 5000, temp="63 02")      # 0x0263 = 611 → 11.1 °C
    assert b.run(5000).last("regulating_temperature") == "11.10"


# ── The Pro's settings ────────────────────────────────────────────────────────
@pytest.mark.parametrize("frame,text", [
    ("BE 3E 27 00 01 1E 00 00", "Mon-Fri 07:00, heat 19.0 C, 30 min, off"),
    ("BE 3E 27 00 01 9E 01 00", "Mon-Fri 07:00, heat 19.0 C, 30 min, on"),
    ("C8 C0 29 1E 02 94 01 00", "Sat-Sun 09:30, fan, 20 min, on"),
    ("D7 FE 26 00 01 78 02 00", "Every day 06:00, heat 21.5 C, 120 min, off"),
    ("BE 0A 37 2D 01 1E 03 00", "Mon Wed 23:45, heat 19.0 C, 30 min, off"),
    ("BE 00 27 00 01 1E 01 00", "No day 07:00, heat 19.0 C, 30 min, off"),
])
def test_timer_text(bench, frame, text):
    b = bench(cohab=0, diag_standby=0)
    b.frame(3000, 0x68, frame)
    r = b.run(4000)
    assert r.last("timer_2") == text
    assert r.last("timer_active") == ("on" if text.endswith(", on") else "off")


def test_room_temperature_and_setpoint(bench):
    b = bench(cohab=0, diag_standby=0)
    b.pro(3000, 4000, order=heat(21), room="B2 02")   # 0x02B2 = 690 → 19.0 °C
    b.pro(4000, 5000, order=FAN, room="B2 02")
    r = b.run(5000)
    assert r.last("remote_room_temperature") == "19.00"
    assert r.last("remote_setpoint", before=3900) == "21.00"
    assert r.last("remote_setpoint") == "nan"          # no setpoint in fan mode


def test_event_and_countdown_frames_are_shown_raw(bench):
    """The Pro's 0x5D / 0x5E as hex text, published on change only."""
    b = bench(cohab=0, diag_standby=0)
    for t in (3000, 3150, 3300, 3450):
        b.frame(t, 0x5D, "09 05 1E 00 00 00 D2 00")
    b.frame(4000, 0x5E, "1E 00 01 00 00 00 00 00")
    b.frame(5000, 0x5D, "0C 00 FF FF 00 00 FE FF")
    r = b.run(6000)
    assert r.values("remote_event_frame") == ["09 05 1E 00 00 00 D2 00", "0C 00 FF FF 00 00 FE FF"]
    assert r.values("remote_countdown_frame") == ["1E 00 01 00 00 00 00 00"]
    assert r.tx == []


def test_clock_text(bench):
    b = bench(cohab=0, diag_standby=0)
    b.frame(3000, 0x10A, "10 00 01 20 10 01")
    b.frame(4000, 0x10A, "14 B3 40 27 10 07")
    r = b.run(5000)
    assert r.values("remote_clock") == ["Not set", "Set (Fri 07:44 when last set)"]


def test_timers_and_clock_survive_a_reboot(bench):
    """The Pro sends its timers only at power-up or when one is set: they are kept in flash."""
    b = bench(cohab=0, diag_standby=0)
    b.frame(3000, 0x67, "BE 3E 27 00 01 9E 01 00")
    b.frame(3010, 0x10A, "14 B3 40 27 10 07")
    b.do(10_000, "boot")
    r = b.run(12_000)
    after = [(e, v) for t, e, v in r.pub if t >= 10_000]
    assert ("timer_1", "Mon-Fri 07:00, heat 19.0 C, 30 min, on") in after
    assert ("remote_clock", "Set (Fri 07:44 when last set)") in after
    assert ("timer_active", "on") in after


# ── Diagnostics: reads only ───────────────────────────────────────────────────
def test_bus_kept_awake_until_the_after_run_is_over(bench):
    """The Pro stops its NM while the heater still says "after-run" (0x2C4 03 08; van, 2026-12-22
    23:51, the state stayed COOLDOWN): unit 2 keeps the bus awake until the heater says it is at
    rest (03 00), 5 s more for the last values, then goes quiet."""
    b = bench(cohab=1, diag_standby=1)
    b.pro(3000, 10_000)                               # the Pro is ready to sleep at 10 s
    b.heater(3000, 60_000, state="03 08 00 00")       # after-run until 60 s
    b.heater(60_000, 70_000, state="03 00 00 00")     # at rest
    r = b.run(120_000)
    check_safety(r)
    nm = [f.t for f in r.sent(0x613)]
    gaps = [b_ - a_ for a_, b_ in zip(nm, nm[1:]) if 10_000 < a_ < 60_000]
    assert nm and max(gaps) < 1500, "NM stopped during the after-run"
    assert 62_000 < nm[-1] < 68_000, f"last NM at {nm[-1]}"
    assert r.last("heater_state", before=59_000) == "COOLDOWN"
    assert r.last("heater_state") == "IDLE"


def test_after_run_hold_ends_after_10_minutes(bench):
    """A heater that never leaves its after-run does not keep the bus awake for ever."""
    b = bench(cohab=1, diag_standby=1)
    b.pro(3000, 10_000)
    b.heater(3000, 900_000, state="03 08 00 00")
    r = b.run(900_000)
    check_safety(r)
    assert 590_000 < r.sent(0x613)[-1].t < 615_000


def test_no_hold_when_the_heater_is_at_rest(bench):
    """Heater at rest: unit 2 stops its NM with the Pro, as before."""
    b = bench(cohab=1, diag_standby=1)
    b.pro(3000, 10_000)
    b.heater(3000, 60_000)
    r = b.run(120_000)
    check_safety(r)
    assert r.sent(0x613)[-1].t < 12_500


def test_refresh_reads_only(bench):
    """"Refresh": the bus is woken as unit 2 and the heater is asked read-only questions."""
    b = bench(cohab=1, diag_standby=1)
    b.do(5000, "refresh")
    b.pro(5300, 40_000)
    b.heater(5350, 40_000)
    r = b.run(60_000)
    check_safety(r)
    asked = [f.hex[:11] for f in r.sent(0x7A0)]
    assert "03 19 02 08" in asked and len(asked) >= 5      # fault memory read, and the values
    assert r.tx[-1].t < 45_000, "the refresh kept the bus awake"
