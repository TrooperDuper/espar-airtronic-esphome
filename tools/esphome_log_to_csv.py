#!/usr/bin/env python3
"""
esphome_log_to_csv.py — turn the log of esphome/espar-capture-*.yaml into a
capture CSV in the same SavvyCAN format as captures/.

The capture firmware logs one line per CAN frame on the "csv" tag, e.g.

  [21:14:05.120][I][csv:061]: 1520345,0000060D,false,Rx,0,8,0D,10,82,B6,09,20,70,00,

Everything else in the log (boot messages, "stats" lines, colour codes) is
dropped. Timestamps are rebased so the first frame is at 0 µs.

Marker lines ("[mark:..]: <µs>,<n>", from the firmware's "Repère" button) are
written next to the CSV as <output>.marks.txt, one "n,µs" line each, on the
same rebased clock as the frames.

Usage:
  esphome logs espar-capture-waveshare-s3.yaml | tee session.log
  python tools/esphome_log_to_csv.py session.log captures/d2-24v/power-up.csv
  python tools/esphome_log_to_csv.py - out.csv < session.log
"""

import argparse
import re
import sys
from pathlib import Path
from typing import Iterable, Iterator

HEADER = "Time Stamp,ID,Extended,Dir,Bus,LEN,D1,D2,D3,D4,D5,D6,D7,D8"

ANSI_RE = re.compile(r"\x1b\[[0-9;]*m")
CSV_LINE_RE = re.compile(
    r"\[csv(?::\d+)?\]:\s*"
    r"(?P<ts>\d+),(?P<id>[0-9A-Fa-f]{1,8}),(?P<ext>true|false),Rx,0,(?P<len>\d),"
    r"(?P<data>(?:[0-9A-Fa-f]{2},){0,8})\s*$"
)


MARK_LINE_RE = re.compile(r"\[mark(?::\d+)?\]:\s*(?P<ts>\d+),(?P<n>\d+)\s*$")


def parse_mark(line: str) -> tuple[int, int] | None:
    """Return (timestamp_us, marker_number) for a marker line, else None."""
    m = MARK_LINE_RE.search(ANSI_RE.sub("", line.rstrip("\r\n")))
    return (int(m["ts"]), int(m["n"])) if m else None


def parse_line(line: str) -> tuple[int, str] | None:
    """Return (timestamp_us, rest_of_row) for a frame line, else None."""
    m = CSV_LINE_RE.search(ANSI_RE.sub("", line.rstrip("\r\n")))
    if not m:
        return None
    n = int(m["len"])
    data = [b.upper() for b in m["data"].split(",") if b]
    if len(data) != n:
        return None  # truncated line (log overflow): drop it
    can_id = int(m["id"], 16)
    rest = f"{can_id:08X},{m['ext']},Rx,0,{n}," + "".join(f"{b}," for b in data)
    return int(m["ts"]), rest


def convert(lines: Iterable[str], marks: list[tuple[int, int]] | None = None) -> Iterator[str]:
    """Yield the CSV header, then one row per frame with rebased timestamps.

    If `marks` is given, (marker_number, rebased_µs) tuples are appended to it.
    A marker pressed before the first frame is placed at 0.
    """
    yield HEADER
    t0 = None
    pending: list[tuple[int, int]] = []
    for line in lines:
        mark = parse_mark(line)
        if mark is not None:
            if marks is not None:
                ts, n = mark
                if t0 is None:
                    pending.append((n, ts))
                else:
                    marks.append((n, max(ts - t0, 0)))
            continue
        parsed = parse_line(line)
        if parsed is None:
            continue
        ts, rest = parsed
        if t0 is None:
            t0 = ts
            if marks is not None:
                marks.extend((n, max(mts - t0, 0)) for n, mts in pending)
        yield f"{ts - t0},{rest}"


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("input", help="ESPHome log file, or - for stdin")
    parser.add_argument("output", type=Path, help="Capture CSV to write")
    args = parser.parse_args()

    src = sys.stdin if args.input == "-" else open(args.input, encoding="utf-8", errors="replace")
    marks: list[tuple[int, int]] = []
    with src, args.output.open("w", newline="") as out:
        count = -1
        for count, row in enumerate(convert(src, marks)):
            out.write(row + "\n")
    print(f"{max(count, 0):,} frames → {args.output}")
    if marks:
        marks_path = args.output.with_name(args.output.name + ".marks.txt")
        marks_path.write_text("".join(f"{n},{ts}\n" for n, ts in marks))
        for n, ts in marks:
            print(f"  repère {n} à {ts / 1e6:.1f} s")
        print(f"{len(marks)} repères → {marks_path}")


if __name__ == "__main__":
    main()
