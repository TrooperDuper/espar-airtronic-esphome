"""The board as control unit 2 next to an EasyStart Pro: what it sends, frame by frame.

The expected frames are the ones recorded from the Pro itself as unit 2 and replayed with
success on an Airtronic D2 24 V on 2026-12-13 (docs/cohabitation.md)."""
import pytest

from conftest import FAN, OFF, ROOM_18, check_safety, heat

# Known-good requests (0xF9). D1 = (change counter << 2) | state.
FAN_30_MIN = "09 02 1E 00 00 00 FE FF"      # counter 2, on
HEAT_19_30_MIN = "05 05 1E 00 00 00 BE 00"  # counter 1, on
STOP_FAN = "0C 00 FF FF 00 00 FE FF"        # counter 3, off
STOP_HEAT = "08 00 FF FF 00 00 FE FF"       # counter 2, off


def pro_event(counter, state=0):
    """The Pro's own event frame 0x5D, which carries the change counter."""
    return f"{(counter << 2) | state:02X} 00 FF FF 00 00 FE FF"


def pro_takes(b, t, order, until):
    """From t on, the Pro's 0x54 shows `order` (it took a request, or a button was pressed)."""
    b.rx = [r for r in b.rx if not (r[1] == 0x54 and r[0] >= t)]
    for ms in range(t - t % 100, until, 100):
        if ms + 3 >= t:
            b.frame(ms + 3, 0x54, f"{order} {ROOM_18} 00 00")


def bursts(frames):
    """Groups of identical frames sent in a row."""
    groups = []
    for f in frames:
        if groups and groups[-1][0].hex == f.hex and f.t - groups[-1][-1].t < 400:
            groups[-1].append(f)
        else:
            groups.append([f])
    return groups


# ── Silence ───────────────────────────────────────────────────────────────────
def test_silent_bus_nothing_is_sent(bench):
    """Bus asleep, nothing asked: the board never wakes it (10 minutes)."""
    r = bench().run(600_000)
    assert r.tx == []
    assert r.last("cohabitation_status") == "Standby"


def test_stop_on_a_sleeping_bus_sends_nothing(bench):
    """Off asked while everything is already off and asleep: nothing to stop, no wake-up."""
    b = bench()
    b.do(5000, "mode off")
    assert b.run(30_000).tx == []


def test_cohabitation_off_only_listens(bench):
    """Cohabitation off: no frame of unit 2, whatever the Pro and Home Assistant do."""
    b = bench(cohab=0, diag_standby=0)
    b.pro(3000, 20_000)
    b.heater(3000, 20_000)
    b.do(5000, "mode fan")
    b.do(8000, "clock 0 7 30 0")
    b.do(9000, "timer 1 62 7 0 1 19 30 0")
    b.do(10_000, "keepawake on")
    assert b.run(20_000).tx == []


# ── Next to an awake Pro ──────────────────────────────────────────────────────
def test_order_repeats_the_pro(bench):
    """0xF0 always repeats the Pro's 0x54 (D1-D4) and carries the Pro's room temperature."""
    b = bench(diag_standby=0)
    b.pro(3000, 8000, order=OFF)
    b.pro(8000, 14_000, order=heat(21))
    b.pro(14_000, 20_000, order=FAN)
    r = b.run(20_000)
    check_safety(r)
    f0 = r.sent(0xF0)
    assert len(f0) > 50
    for f in f0:
        last54 = [x for x in r.rx if x.id == 0x54 and x.t <= f.t][-1]
        assert f.data[:4] == last54.data[:4], f"0xF0 {f} differs from the Pro's order {last54}"
        assert f.hex[12:17] == ROOM_18
    # and Home Assistant shows what the Pro does
    assert r.mode(7000) == "off" and r.mode(13_000) == "heat" and r.mode(19_000) == "fan"
    assert [c for c in r.climate if c[1] == "heat"][-1][3] == 21.0
    assert r.last("remote_room_temperature") == "18.00"


def test_no_order_before_the_pro_is_heard(bench):
    """The Pro's NM is there but not its 0x54 yet: nothing on 0xF0-0xF3."""
    b = bench(diag_standby=0)
    for t in range(3000, 10_000, 100):
        b.frame(t, 0x60D, "0D 10 45 73 04 20 70 00")
    r = b.run(10_000)
    check_safety(r)
    assert not r.ids() & {0xF0, 0xF1, 0xF2, 0xF3}
    assert 0x613 in r.ids()   # but it shows up on the network


def test_goes_quiet_with_the_bus(bench):
    """When the Pro and the heater stop their NM, unit 2 stops at once: it never keeps the bus awake."""
    b = bench(diag_standby=0)
    b.pro(3000, 20_000)
    b.heater(3000, 20_000)
    r = b.run(120_000)
    check_safety(r)
    assert r.tx[-1].t < 20_500, f"still sending after the bus went to sleep: {r.tx[-1]}"
    assert r.last("cohabitation_status") == "Standby"


# ── Requests ──────────────────────────────────────────────────────────────────
def request_scenario(bench, command, pro_before, counter_before, pro_after, runtime=30):
    b = bench(diag_standby=0)
    b.frame(2990, 0x5D, pro_event(counter_before, 1 if pro_before != OFF else 0))
    b.pro(3000, 15_000, order=pro_before)
    b.heater(3000, 15_000)
    b.do(2000, f"runtime {runtime}")
    b.do(6000, command)
    if pro_after is not None:
        pro_takes(b, 6300, pro_after, 15_000)
    r = b.run(15_000)
    check_safety(r)
    return r


def test_fan_request(bench):
    r = request_scenario(bench, "mode fan", OFF, 1, FAN)
    f9 = r.sent(0xF9, start=5999)
    assert [f.hex for f in f9] == [FAN_30_MIN] * 4
    assert [b.t - a.t for a, b in zip(f9, f9[1:])] == [150, 150, 150]
    assert r.mode() == "fan"
    assert r.last("remaining_time") == "30.00"
    assert r.last("cohabitation_status") == "Present"


def test_heat_request(bench):
    r = request_scenario(bench, "mode heat 19", OFF, 3, heat(19))
    assert [f.hex for f in r.sent(0xF9, start=5999)] == [HEAT_19_30_MIN] * 4
    assert r.mode() == "heat"


def test_stop_fan_request(bench):
    r = request_scenario(bench, "mode off", FAN, 2, OFF)
    assert [f.hex for f in r.sent(0xF9, start=5999)] == [STOP_FAN] * 4
    assert r.mode() == "off"
    assert r.last("remaining_time") == "0.00"


def test_stop_heat_request(bench):
    r = request_scenario(bench, "mode off", heat(19), 1, OFF)
    assert [f.hex for f in r.sent(0xF9, start=5999)] == [STOP_HEAT] * 4


@pytest.mark.parametrize("celsius,word", [(8, "50 00"), (19, "BE 00"), (21, "D2 00"), (25, "FA 00"), (30, "2C 01"), (36, "68 01")])
def test_heat_setpoints(bench, celsius, word):
    r = request_scenario(bench, f"mode heat {celsius}", OFF, 3, heat(celsius))
    assert r.sent(0xF9, start=5999)[0].hex == f"05 05 1E 00 00 00 {word}"


@pytest.mark.parametrize("minutes,word", [(30, "1E 00"), (60, "3C 00"), (90, "5A 00"), (120, "78 00"), (480, "E0 01"), (720, "D0 02"), (0, "FF 7F")])
def test_run_times(bench, minutes, word):
    """The run time goes into D3-D4. 0 ("Unlimited") is sent as FF 7F, the Pro's own "∞"
    (its 0x5D `05 05 FF 7F 00 00 DC 00` and `0D 05 FF 7F 00 00 DC 00`, van, 2026-12-22)."""
    r = request_scenario(bench, "mode fan", OFF, 1, FAN, runtime=minutes)
    assert r.sent(0xF9, start=5999)[0].hex == f"09 02 {word} 00 00 FE FF"


def test_unlimited_run_has_no_countdown(bench):
    """A run without end: no remaining time (unknown), no countdown frame, no stop of ours."""
    b = bench(diag_standby=0)
    end = 4 * 60_000
    b.frame(2990, 0x5D, pro_event(1))
    b.pro(3000, end)
    b.heater(3000, end)
    b.do(2000, "runtime 0")
    b.do(6000, "mode fan")
    pro_takes(b, 6300, FAN, end)
    r = b.run(end)
    check_safety(r)
    assert [f.hex for f in r.sent(0xF9, start=5999)] == ["09 02 FF 7F 00 00 FE FF"] * 4
    assert r.sent(0xFA, start=6000) == []
    assert r.last("remaining_time") == "nan"
    assert r.mode() == "fan"


def test_the_pros_own_unlimited_run_has_no_remaining_time(bench):
    """The Pro starts a run with "∞" (frames heard in the van, 2026-12-22): remaining time unknown,
    then 720 min when the Pro is set to 720, then unknown again."""
    b = bench(diag_standby=0)
    b.pro(3000, 15_000, order=OFF)
    b.heater(3000, 15_000)
    pro_takes(b, 5000, heat(22), 15_000)
    b.frame(5000, 0x5D, "05 05 FF 7F 00 00 DC 00")
    b.frame(8000, 0x5D, "09 05 D0 02 00 00 DC 00")
    b.frame(11000, 0x5D, "0D 05 FF 7F 00 00 DC 00")
    r = b.run(15_000)
    check_safety(r)
    assert r.last("remaining_time", before=7900) == "nan"
    assert r.last("remaining_time", before=10900) == "720.00"
    assert r.last("remaining_time") == "nan"


def test_order_shows_the_request_only_while_the_pro_takes_it(bench):
    """During the request, 0xF0 shows it (0.7 s at most), then it repeats the Pro again."""
    r = request_scenario(bench, "mode fan", OFF, 1, None)   # the Pro never takes it
    for f in r.sent(0xF0):
        last54 = [x for x in r.rx if x.id == 0x54 and x.t <= f.t][-1]
        if f.data[:4] != last54.data[:4]:
            starts = [g[0].t for g in bursts(r.sent(0xF9, start=5999))]
            assert any(0 <= f.t - s <= 750 for s in starts), f"0xF0 {f} shows an order the Pro does not have"


def test_request_not_taken_is_tried_three_times_then_refused(bench):
    """The Pro ignores a request whose counter it already has: one try per counter value, then give up."""
    r = request_scenario(bench, "mode fan", OFF, 1, None)
    groups = bursts(r.sent(0xF9, start=5999))
    assert [len(g) for g in groups] == [4, 4, 4]
    assert [g[0].data[0] for g in groups] == [0x09, 0x0D, 0x05]      # counters 2, 3, 1
    assert all(g[0].hex[3:] == FAN_30_MIN[3:] for g in groups)
    assert r.last("cohabitation_status") == "Refused"
    assert r.mode() == "off"                                         # HA shows what the Pro really does


def test_request_wakes_a_sleeping_pro(bench):
    """Bus asleep: the board sends its NM first, the request only once the Pro's 0x54 is there."""
    b = bench(diag_standby=0)
    b.do(2000, "runtime 30")
    b.do(5000, "mode fan")
    b.pro(5400, 15_000)
    b.heater(5450, 15_000)
    pro_takes(b, 6000, FAN, 15_000)
    r = b.run(15_000)
    check_safety(r)
    assert r.sent(0x613)[0].t < 5200
    f9 = r.sent(0xF9, start=5001)   # (the settings burst also has a 0xF9, all zero)
    asked = [f for f in f9 if f.data[1] == 0x02]
    assert len(asked) == 4 and asked[0].t >= 5400
    assert r.mode() == "fan"


def test_request_without_a_pro_is_dropped(bench):
    """No Pro on the bus: the request is dropped after 6 s and the board goes quiet again."""
    b = bench(diag_standby=0)
    b.do(5000, "mode fan")
    r = b.run(120_000)
    check_safety(r)
    assert not [f for f in r.sent(0xF9) if f.data[1] == 0x02]
    assert "No remote" in r.values("cohabitation_status")
    assert r.tx[-1].t < 5000 + 16_000


def test_our_run_ends_with_a_stop_request(bench):
    """A run asked by the board is ended by the board: countdown every minute, stop at the end."""
    b = bench(diag_standby=0)
    end = 13 * 60_000
    b.frame(2990, 0x5D, pro_event(1))
    b.pro(3000, end)
    b.heater(3000, end)
    b.do(2000, "runtime 10")
    b.do(6000, "mode fan")
    pro_takes(b, 6300, FAN, end)
    pro_takes(b, 6000 + 10 * 60_000 + 1500, OFF, end)
    r = b.run(end)
    check_safety(r)
    countdown = bursts(r.sent(0xFA, start=6000))
    assert [g[0].data[0] for g in countdown] == [9, 8, 7, 6, 5, 4, 3, 2, 1]
    assert all(len(g) == 4 for g in countdown)
    stop = [f for f in r.sent(0xF9, start=6000 + 9 * 60_000)]
    assert [f.hex[3:] for f in stop] == [STOP_FAN[3:]] * 4
    assert stop[0].data[0] & 0x03 == 0
    assert r.mode() == "off"


def test_pro_started_run_is_not_ended_by_the_board(bench):
    """A run started on the Pro itself: the board follows it and never stops it."""
    b = bench(diag_standby=0)
    b.do(2000, "runtime 10")
    b.pro(3000, 5000)
    b.frame(5000, 0x5D, "09 05 1E 00 00 00 D2 00")
    b.pro(5001, 20 * 60_000, order=heat(21))
    b.heater(3000, 20 * 60_000, state="09 00 00 00")
    r = b.run(20 * 60_000)
    check_safety(r)
    assert not [f for f in r.sent(0xF9) if any(f.data[:4])], "the board asked something by itself"
    assert r.sent(0xFA, start=5000) == [] or all(not any(f.data) for f in r.sent(0xFA, start=5000))
    assert r.mode() == "heat"


# ── Clock and timers ──────────────────────────────────────────────────────────
def test_clock_frame(bench):
    """Friday 07:44:00 → 0x10B, 4 frames. B0 weekday, B1 minute + "set" flags, B2 second + counter, B3 hour."""
    b = bench(diag_standby=0)
    b.pro(3000, 10_000)
    b.do(5000, "clock 4 7 44 0")
    r = b.run(10_000)
    check_safety(r)
    assert [f.hex for f in r.sent(0x10B, start=5000)] == ["14 B3 40 27 10 07"] * 4


def test_timer_frame(bench):
    """Timer 1: Mon-Fri 07:00, heat 19 °C, 30 min, inactive → 0x103 (the Pro's own layout)."""
    b = bench(diag_standby=0)
    b.pro(3000, 10_000)
    b.do(5000, "timer 1 62 7 0 1 19 30 0")
    r = b.run(10_000)
    check_safety(r)
    assert [f.hex for f in r.sent(0x103, start=5000)] == ["BE 3E 27 00 01 1E 01 00"] * 4


def test_timer_active_fan_weekend(bench):
    b = bench(diag_standby=0)
    b.pro(3000, 10_000)
    b.do(5000, "timer 3 192 9 30 2 20 20 1")
    r = b.run(10_000)
    assert [f.hex for f in r.sent(0x105, start=5000)] == ["C8 C0 29 1E 02 94 01 00"] * 4


@pytest.mark.parametrize("command", [
    "timer 0 62 7 0 1 19 30 0", "timer 4 62 7 0 1 19 30 0",      # no such timer
    "timer 1 62 24 0 1 19 30 0", "timer 1 62 7 60 1 19 30 0",    # no such time
    "timer 1 62 7 0 3 19 30 0",                                  # mode not heat / fan
    "timer 1 62 7 0 1 7 30 0", "timer 1 62 7 0 1 26 30 0",       # setpoint out of 8-25.5 °C
    "timer 1 62 7 0 1 19 5 0", "timer 1 62 7 0 1 19 121 0",      # duration out of 10-120 min
])
def test_timer_out_of_range_is_refused(bench, command):
    b = bench(diag_standby=0)
    b.pro(3000, 10_000)
    b.do(5000, command)
    r = b.run(10_000)
    assert r.sent(0x103, start=5000) == [] and r.sent(0x104, start=5000) == [] and r.sent(0x105, start=5000) == []


def test_clock_set_by_itself_after_a_power_cut(bench):
    """The Pro restarts with its clock "not set": with a valid time the board sets it within a minute."""
    b = bench(diag_standby=0)
    b.do(1500, "rtc 1 18 5 30")                       # Sunday 18:05:30
    b.pro(3000, 70_000)
    b.frame(3050, 0x10A, "10 00 01 20 10 01")
    r = b.run(70_000)
    check_safety(r)
    sent = [f for f in r.sent(0x10B) if f.data[1] & 0x03 == 0x03]
    assert [f.hex for f in sent] == ["16 17 5E 32 10 07"] * 4
    assert r.last("remote_clock").startswith("Set (Sun 18:05")


def test_clock_not_set_without_a_valid_time(bench):
    b = bench(diag_standby=0)
    b.pro(3000, 200_000)
    b.frame(3050, 0x10A, "10 00 01 20 10 01")
    r = b.run(200_000)
    assert [f for f in r.sent(0x10B) if f.data[1] & 0x03 == 0x03] == []


def test_clock_left_alone_when_the_pro_has_it(bench):
    b = bench(diag_standby=0)
    b.do(1500, "rtc 1 18 5 30")
    b.pro(3000, 200_000)
    b.frame(3050, 0x10A, "14 B3 40 27 10 07")
    r = b.run(200_000)
    assert [f for f in r.sent(0x10B) if f.data[1] & 0x03 == 0x03] == []


# ── Roll call ─────────────────────────────────────────────────────────────────
def test_roll_call_is_answered(bench):
    """The Pro calls the roll (0x60D D2 bit 0): the board shows up and sends its settings."""
    b = bench(diag_standby=0)
    for t in range(3000, 9000, 100):
        b.frame(t, 0x60D, "0D 11 45 73 04 20 70 00")
    r = b.run(9000)
    check_safety(r)
    assert len(r.sent(0x613)) >= 50
    assert {0xF8, 0xF9, 0xFA, 0xFB, 0xFC, 0xFD, 0xFE, 0xFF, 0x100, 0x102, 0x103, 0x109, 0x10B} <= r.ids()


def test_mismatch_is_reported(bench):
    b = bench(diag_standby=0)
    b.pro(3000, 8000)
    for t in range(4000, 8000, 250):
        b.frame(t + 50, 0x66, "01 10 00 00 00 00 00 00")
    r = b.run(8000)
    assert "Mismatch" in r.values("cohabitation_status")
