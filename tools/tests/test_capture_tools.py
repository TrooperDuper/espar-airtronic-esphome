"""
Tests for tools/esphome_log_to_csv.py and tools/capture_summary.py.

Standard library only:
  python -m unittest discover -s tools/tests -v
"""

import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import capture_summary as cs  # noqa: E402
import esphome_log_to_csv as l2c  # noqa: E402

CAPTURES = ROOT / "captures"
PRO_ALONE = CAPTURES / "normal-operation" / "phase1-controller-standalone-passive-1.csv"
FULL_CYCLE = CAPTURES / "normal-operation" / "phase2-heat-66f-full-cycle.csv"
PRO_SESSION = CAPTURES / "easystart-pro-session" / "easystart-pro-75f-part01.csv"

# A log as `esphome logs` prints it: colours, boot noise, stats, frames.
SAMPLE_LOG = """\
[21:14:01.002][I][app:100]: Running through setup()...
\x1b[0;32m[21:14:01.050][I][esp32_can:085]: CAN bus configured in LISTEN_ONLY mode (passive, no ACKs)\x1b[0m
\x1b[0;32m[21:14:05.120][I][csv:061]: 1520345,0000060D,false,Rx,0,8,0D,10,82,B6,09,20,70,00,\x1b[0m
[21:14:05.130][I][csv:061]: 1530345,00000054,false,Rx,0,8,00,00,FE,FF,FE,FF,00,00,
[21:14:05.131][I][csv:061]: 1530400,0000010A,false,Rx,0,6,10,00,01,20,10,01,
[21:14:05.140][I][stats:012]: 12.3 frames/s, 42 frames total
[21:14:05.150][I][csv:061]: 1540345,000002C4,false,Rx,0,8,03,00,
[21:14:05.160][I][csv:061]: 1550345,00000625,false,Rx,0,2,00,10,
"""


class LogToCsvTest(unittest.TestCase):
    def test_keeps_only_frames_and_rebases_time(self):
        rows = list(l2c.convert(SAMPLE_LOG.splitlines()))
        self.assertEqual(rows[0], l2c.HEADER)
        self.assertEqual(rows[1], "0,0000060D,false,Rx,0,8,0D,10,82,B6,09,20,70,00,")
        self.assertEqual(rows[2], "10000,00000054,false,Rx,0,8,00,00,FE,FF,FE,FF,00,00,")
        self.assertEqual(rows[3], "10055,0000010A,false,Rx,0,6,10,00,01,20,10,01,")
        # truncated 0x2C4 line (LEN 8, 2 bytes) is dropped; stats line is dropped
        self.assertEqual(rows[4], "30000,00000625,false,Rx,0,2,00,10,")
        self.assertEqual(len(rows), 5)

    def test_output_is_readable_by_capture_summary(self):
        with tempfile.TemporaryDirectory() as d:
            out = Path(d) / "c.csv"
            out.write_text("\n".join(l2c.convert(SAMPLE_LOG.splitlines())) + "\n")
            s = cs.summarize(out)
        self.assertEqual(s.frames, 4)
        self.assertEqual(s.controller_ids, {0x82B609: 1})
        self.assertEqual(s.unknown_ids, [])

    def test_marks_are_collected_on_the_frame_clock(self):
        log = [
            "[x][I][mark:080]: 1000,1",                      # before first frame → 0
            "[x][I][csv:061]: 5000,00000054,false,Rx,0,2,01,02,",
            "\x1b[0;32m[x][I][mark:080]: 2505000,2\x1b[0m",
            "[x][I][csv:061]: 3005000,00000054,false,Rx,0,2,00,00,",
        ]
        marks = []
        rows = list(l2c.convert(log, marks))
        self.assertEqual(len(rows), 3)
        self.assertEqual(marks, [(1, 0), (2, 2500000)])

    def test_extended_and_lowercase(self):
        line = "[x][I][csv:1]: 5,18feef00,true,Rx,0,1,ab,"
        self.assertEqual(l2c.parse_line(line), (5, "18FEEF00,true,Rx,0,1,AB,"))


class CaptureSummaryTest(unittest.TestCase):
    """Run the summary on the project's own captures (S3 B2L, 12 V)."""

    def test_pro_alone_has_full_init_burst_and_no_heater(self):
        s = cs.summarize(PRO_ALONE)
        self.assertEqual(s.init_burst_ids, cs.INIT_IDS)
        self.assertFalse(set(s.ids) & cs.HEATER_IDS)
        self.assertEqual(set(s.controller_ids), {0x82B609})

    def test_full_cycle_has_both_sides(self):
        s = cs.summarize(FULL_CYCLE)
        self.assertTrue(cs.HEATER_IDS <= set(s.ids))
        self.assertTrue(cs.CONTROLLER_IDS <= set(s.ids))
        self.assertEqual(s.unknown_ids, [])
        self.assertEqual(s.uds_frames, 0)

    def test_controller_id_masks_toggle_bit(self):
        # this session sends 83 B6 09 (D3 bit 0 set); same controller as 82 B6 09
        s = cs.summarize(PRO_SESSION)
        self.assertEqual(set(s.controller_ids), {0x82B609})

    def test_fault_memory_read_is_decoded(self):
        # 19 02 08 answer with two codes, the second active (multi-frame ISO-TP)
        rows = [
            "0,000007A0,false,Rx,0,8,03,19,02,08,AA,AA,AA,AA,",
            "1,0000073C,false,Rx,0,8,10,0B,59,02,09,00,01,15,",
            "2,000007A0,false,Rx,0,8,30,00,14,AA,AA,AA,AA,AA,",
            "3,0000073C,false,Rx,0,8,21,08,00,01,29,09,55,55,",
        ]
        with tempfile.TemporaryDirectory() as d:
            f = Path(d) / "c.csv"
            f.write_text(l2c.HEADER + "\n" + "\n".join(rows) + "\n")
            s = cs.summarize(f)
        self.assertEqual(s.uds_frames, 4)
        self.assertEqual(s.fault_memory, [[("P000115", False), ("P000129", True)]])

    def test_dtc_answer_single_frame_empty(self):
        msgs = list(cs.isotp_messages([[0x03, 0x59, 0x02, 0x09, 0xAA]]))
        self.assertEqual(msgs, [bytes([0x59, 0x02, 0x09])])
        self.assertEqual(cs.decode_dtc_answer(msgs[0]), [])

    def test_unknown_id_is_reported(self):
        with tempfile.TemporaryDirectory() as d:
            f = Path(d) / "c.csv"
            f.write_text(l2c.HEADER + "\n"
                         "0,0000060E,false,Rx,0,8,0D,10,D6,74,04,20,70,00,\n"
                         "1,00000054,false,Rx,0,8,00,00,FE,FF,FE,FF,00,00,\n")
            s = cs.summarize(f)
        self.assertEqual(s.unknown_ids, [0x60E])
        self.assertEqual(cs.sender(0x60E), "UNKNOWN")


if __name__ == "__main__":
    unittest.main()
