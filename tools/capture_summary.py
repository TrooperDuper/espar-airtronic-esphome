#!/usr/bin/env python3
"""
capture_summary.py — one-page overview of a capture CSV.

For each CAN ID: frame count, who sends it (when known), DLC, number of
distinct payloads and the most common payload. Also reports:
  - the controller identity in 0x60D D3–D5 (D3 bit 0 masked: it toggles),
  - whether the init burst (0x5C–0x6D, 0x10A) is present,
  - IDs that are not in the known map (new frames worth a look),
  - any traffic on the UDS diagnostic IDs (0x7A0 / 0x73C), and the stored
    fault codes when someone (e.g. the EasyStart Pro's fault menu) read the
    fault memory during the capture (ReadDTCInformation 19 02 answers).

Usage:
  python tools/capture_summary.py captures/normal-operation/phase2-heat-66f-full-cycle.csv
  python tools/capture_summary.py --json capture.csv
"""

import argparse
import csv
import json
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from pathlib import Path

HEATER_IDS = {0x2C4, 0x2C5, 0x2C6, 0x625}
CONTROLLER_IDS = {0x54, 0x55, 0x56, 0x57, 0x60D, 0x65}
INIT_IDS = set(range(0x5C, 0x6E)) - {0x65} | {0x10A}
UDS_IDS = {0x7A0, 0x73C}
KNOWN_IDS = HEATER_IDS | CONTROLLER_IDS | INIT_IDS | UDS_IDS


def sender(can_id: int) -> str:
    if can_id in HEATER_IDS:
        return "heater"
    if can_id in CONTROLLER_IDS:
        return "controller"
    if can_id in INIT_IDS:
        return "controller (init)"
    if can_id in UDS_IDS:
        return "diagnostics"
    return "UNKNOWN"


@dataclass
class IdStats:
    count: int = 0
    dlcs: Counter = field(default_factory=Counter)
    payloads: Counter = field(default_factory=Counter)


@dataclass
class Summary:
    frames: int
    ids: dict[int, IdStats]
    controller_ids: Counter
    init_burst_ids: set[int]
    unknown_ids: list[int]
    uds_frames: int
    fault_memory: list[list[tuple[str, bool]]] = field(default_factory=list)

    def to_dict(self) -> dict:
        return {
            "frames": self.frames,
            "ids": {
                f"0x{i:03X}": {
                    "sender": sender(i),
                    "count": s.count,
                    "dlc": sorted(s.dlcs),
                    "distinct_payloads": len(s.payloads),
                    "most_common_payload": s.payloads.most_common(1)[0][0],
                }
                for i, s in sorted(self.ids.items())
            },
            "controller_ids": {f"{k:06X}": v for k, v in self.controller_ids.most_common()},
            "init_burst_complete": INIT_IDS <= self.init_burst_ids,
            "init_burst_missing": [f"0x{i:03X}" for i in sorted(INIT_IDS - self.init_burst_ids)],
            "unknown_ids": [f"0x{i:03X}" for i in self.unknown_ids],
            "uds_frames": self.uds_frames,
            "fault_memory_reads": [
                [{"code": c, "active": a} for c, a in read] for read in self.fault_memory
            ],
        }


def read_rows(path: Path):
    """Yield (can_id, data_bytes) for every frame row of a capture CSV."""
    with path.open(newline="") as f:
        for row in csv.reader(f):
            if not row or row[0].strip() == "Time Stamp":
                continue
            while row and row[-1].strip() == "":
                row.pop()
            try:
                can_id = int(row[1], 16)
                n = int(row[5])
            except (ValueError, IndexError):
                continue
            data = [int(b, 16) for b in row[6:6 + n]]
            yield can_id, data


def isotp_messages(frames):
    """Reassemble ISO-TP messages from (can_id, data) frames of one CAN ID.

    Yields complete payloads. Bytes past the announced length are dropped
    (the heater leaves buffer leftovers there, see docs/uds-diagnostics.md).
    """
    buf, need = None, 0
    for data in frames:
        if not data:
            continue
        kind = data[0] >> 4
        if kind == 0:                      # single frame
            n = data[0] & 0x0F
            yield bytes(data[1:1 + n])
            buf = None
        elif kind == 1 and len(data) >= 2:  # first frame
            need = ((data[0] & 0x0F) << 8) | data[1]
            buf = bytearray(data[2:])
        elif kind == 2 and buf is not None:  # consecutive frame
            buf.extend(data[1:])
            if len(buf) >= need:
                yield bytes(buf[:need])
                buf = None


def decode_dtc_answer(msg: bytes) -> list[tuple[str, bool]] | None:
    """Decode a ReadDTCInformation answer (59 02 <mask> {code[3] status}...).

    Returns [(P-code, active_now)], or None if `msg` is not such an answer.
    """
    if len(msg) < 3 or msg[0] != 0x59 or msg[1] != 0x02:
        return None
    out = []
    for i in range(3, len(msg) - 3, 4):
        code = msg[i:i + 3]
        out.append(("P" + code.hex().upper(), bool(msg[i + 3] & 0x01)))
    return out


def summarize(path: Path) -> Summary:
    ids: dict[int, IdStats] = defaultdict(IdStats)
    controller_ids: Counter = Counter()
    uds_answers: list[list[int]] = []
    frames = 0
    for can_id, data in read_rows(path):
        if can_id == 0x73C:
            uds_answers.append(data)
        frames += 1
        s = ids[can_id]
        s.count += 1
        s.dlcs[len(data)] += 1
        s.payloads[" ".join(f"{b:02X}" for b in data)] += 1
        if can_id == 0x60D and len(data) >= 5:
            controller_ids[((data[2] & 0xFE) << 16) | (data[3] << 8) | data[4]] += 1
    return Summary(
        frames=frames,
        ids=dict(ids),
        controller_ids=controller_ids,
        init_burst_ids=set(ids) & INIT_IDS,
        unknown_ids=sorted(set(ids) - KNOWN_IDS),
        uds_frames=sum(ids[i].count for i in UDS_IDS if i in ids),
        fault_memory=[d for d in map(decode_dtc_answer, isotp_messages(uds_answers)) if d is not None],
    )


def print_summary(path: Path, s: Summary) -> None:
    print(f"{path}: {s.frames:,} frames, {len(s.ids)} IDs\n")
    print(f"{'ID':>6}  {'sender':<18} {'count':>7}  {'DLC':<5} {'payloads':>8}  most common payload")
    for i, st in sorted(s.ids.items()):
        dlc = ",".join(str(d) for d in sorted(st.dlcs))
        payload, _ = st.payloads.most_common(1)[0]
        print(f" 0x{i:03X}  {sender(i):<18} {st.count:>7}  {dlc:<5} {len(st.payloads):>8}  {payload}")
    print()
    if s.controller_ids:
        ids = ", ".join(f"{k:06X} ({v})" for k, v in s.controller_ids.most_common())
        print(f"Controller identity (0x60D D3–D5, D3 bit 0 masked): {ids}")
    else:
        print("Controller identity: no 0x60D frame")
    missing = INIT_IDS - s.init_burst_ids
    if not s.init_burst_ids:
        print("Init burst: absent (capture started after power-up?)")
    elif missing:
        print("Init burst: partial, missing " + ", ".join(f"0x{i:03X}" for i in sorted(missing)))
    else:
        print("Init burst: complete")
    if s.unknown_ids:
        print("NEW / unknown IDs: " + ", ".join(f"0x{i:03X}" for i in s.unknown_ids))
    else:
        print("Unknown IDs: none")
    print(f"UDS diagnostic frames (0x7A0/0x73C): {s.uds_frames}")
    for n, read in enumerate(s.fault_memory, 1):
        codes = ", ".join(f"{c}{' (ACTIVE)' if a else ''}" for c, a in read) or "empty"
        print(f"Fault memory read #{n}: {codes}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("capture", type=Path)
    parser.add_argument("--json", action="store_true", help="Print JSON instead of text")
    args = parser.parse_args()
    s = summarize(args.capture)
    if args.json:
        print(json.dumps(s.to_dict(), indent=2))
    else:
        print_summary(args.capture, s)


if __name__ == "__main__":
    main()
