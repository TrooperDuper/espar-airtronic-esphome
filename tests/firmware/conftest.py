"""Test bench for the espar_can firmware: the real component sources run on the PC
(see sim.cpp) next to a scripted EasyStart Pro. Run with:  pytest tests/firmware"""
import csv
import pathlib
import subprocess

import pytest

HERE = pathlib.Path(__file__).parent
COMPONENT = HERE.parent.parent / "esphome" / "components" / "espar_can"
CAPTURES = HERE.parent.parent / "captures" / "d2-24v-easystart-pro"
SOURCES = [HERE / "sim.cpp"] + [COMPONENT / f for f in ("espar_can.cpp", "espar_can_coh.cpp", "espar_can_pro.cpp")]

# IDs the board may send as control unit 2 (docs/cohabitation.md): NM 0x613, order
# 0xF0-0xF3, settings 0xF8-0x109 (0xF9 request, 0xFA countdown, 0x101 status, 0x103-0x105
# timers), clock 0x10B, and read-only diagnostics on 0x7A0.
UNIT2_IDS = {0x613, 0x10B, 0x7A0} | set(range(0xF0, 0xF4)) | set(range(0xF8, 0x10A))
# IDs of control unit 1 (the Pro): the board must never send on them next to a Pro.
UNIT1_IDS = {0x60D, 0x10A} | set(range(0x54, 0x58)) | set(range(0x5C, 0x6E))
# UDS on 0x7A0: read data (0x22), read fault memory (0x19) and the ISO-TP flow control (0x30).
UDS_READ_ONLY = {0x22, 0x19}

PRO_NM = "0D 10 45 73 04 20 70 00"
OFF, FAN = "00 00 FE FF", "01 02 FE FF"
ROOM_18 = "A8 02"   # (18.0 + 50) * 10 = 680 = 0x02A8


def heat(celsius):
    w = round(celsius * 10)
    return f"01 05 {w & 0xFF:02X} {w >> 8:02X}"


@pytest.fixture(scope="session")
def sim_binary(tmp_path_factory):
    out = tmp_path_factory.mktemp("sim") / "sim"
    cmd = ["g++", "-std=gnu++20", "-O1", "-w", f"-I{HERE / 'stubs'}", f"-I{COMPONENT}", *map(str, SOURCES), "-o", str(out)]
    subprocess.run(cmd, check=True)
    return out


class Frame:
    def __init__(self, t, can_id, data):
        self.t, self.id, self.data = t, can_id, data

    @property
    def hex(self):
        return " ".join(f"{b:02X}" for b in self.data)

    def __repr__(self):
        return f"{self.t} {self.id:03X} {self.hex}"


class Result:
    def __init__(self, text, rx):
        self.tx, self.pub, self.climate, self.rx = [], [], [], rx
        for line in text.splitlines():
            p = line.split(" ", 3)
            if p[0] == "TX":
                q = line.split()
                self.tx.append(Frame(int(q[1]), int(q[2], 16), [int(b, 16) for b in q[3:]]))
            elif p[0] == "PUB":
                self.pub.append((int(p[1]), p[2], p[3] if len(p) > 3 else ""))
            elif p[0] == "CLIMATE":
                q = line.split()
                self.climate.append((int(q[1]), q[2], q[3], float(q[4]), float(q[5])))

    def sent(self, can_id, start=0, end=10**12):
        return [f for f in self.tx if f.id == can_id and start <= f.t < end]

    def ids(self):
        return {f.id for f in self.tx}

    def last(self, entity, before=10**12):
        vals = [v for t, e, v in self.pub if e == entity and t <= before]
        return vals[-1] if vals else None

    def values(self, entity):
        return [v for t, e, v in self.pub if e == entity]

    def mode(self, before=10**12):
        vals = [c for c in self.climate if c[0] <= before]
        return vals[-1][1] if vals else None


class Bench:
    """A scenario: frames that arrive on the bus and Home Assistant actions, by time (ms)."""

    def __init__(self, binary, **options):
        self.binary, self.options = binary, options
        self.rx, self.actions = [], []

    def frame(self, t, can_id, data):
        self.rx.append((t, can_id, data))

    def do(self, t, command):
        self.actions.append((t, command))

    def pro(self, start, end, order=OFF, room=ROOM_18, nm=PRO_NM):
        """The Pro awake from start to end: NM and its order 0x54-0x57 every 100 ms."""
        for t in range(start, end, 100):
            self.frame(t, 0x60D, nm)
            self.frame(t + 3, 0x54, f"{order} {room} 00 00")
            self.frame(t + 4, 0x55, "10 27 00 00 00 00 00 00")
            self.frame(t + 5, 0x56, "10 27 00 00 00 00 00 00")
            self.frame(t + 6, 0x57, "00 00 FE FF FE FF 00 00")

    def heater(self, start, end, state="03 00 00 00", temp="63 02"):
        """The heater awake: NM 0x625 and its state 0x2C4 every 100 ms."""
        for t in range(start, end, 100):
            self.frame(t + 10, 0x625, "25 10 BB 7C 84 53 58 06")
            self.frame(t + 11, 0x2C4, f"{state} {temp} 00 00")

    def capture(self, name, offset=2000):
        """Replay a recorded capture (SavvyCAN CSV, time in microseconds). Returns its end time."""
        end = offset
        with open(CAPTURES / name) as f:
            for row in csv.reader(f):
                if not row or not row[0].isdigit():
                    continue
                n = int(row[5])
                end = offset + int(row[0]) // 1000
                self.frame(end, int(row[1], 16), " ".join(row[6:6 + n]))
        return end

    def run(self, until):
        lines = [f"opt {k} {int(v)}" for k, v in self.options.items()]
        rx = sorted(self.rx, key=lambda r: r[0])
        lines += [f"rx {t} {i:X} {d}" for t, i, d in rx]
        lines.append("boot")
        for t, command in sorted(self.actions, key=lambda a: a[0]):
            lines.append(f"at {t}")
            lines.append(command)
        lines.append(f"at {until}")
        out = subprocess.run([str(self.binary)], input="\n".join(lines) + "\n", capture_output=True, text=True, check=True)
        frames = [Frame(t, i, [int(b, 16) for b in d.split()]) for t, i, d in rx]
        return Result(out.stdout, frames)


@pytest.fixture
def bench(sim_binary):
    def make(**options):
        return Bench(sim_binary, **options)
    return make


def check_safety(result, cohabitation=True):
    """What must hold in EVERY scenario with a Pro on the bus."""
    for f in result.tx:
        assert f.id not in UNIT1_IDS, f"sent on an ID of the Pro (unit 1): {f}"
        if cohabitation:
            assert f.id in UNIT2_IDS, f"sent on an unknown ID: {f}"
        else:
            assert f.id == 0x7A0, f"listening only, yet sent: {f}"
        if f.id == 0x7A0:
            pci = f.data[0] >> 4
            assert pci in (0, 3), f"unexpected diagnostic frame type: {f}"
            if pci == 0:
                assert f.data[1] in UDS_READ_ONLY, f"UDS service that is not a read: {f}"
