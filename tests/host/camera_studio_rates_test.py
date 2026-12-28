"""Counter-only Studio rate checks. No device or image dependencies."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "hardware/camera"))
from studio_rates import report

LOG = """IRQ done=237 views=236 ms=8110 fault=0
Record n=64 ms=7072 src_us=105978 avg_us grab=59301
CSI done=206 rearm=205 dropped=142 us=6887090 fault=0 early=64
Play n=64 ms=6694 src_us=105978 avg_us grab=0"""
BOUNDARY = """Record n=900 ms=60000 src_us=66667
CSI done=1800 rearm=1799 dropped=900 fault=0
Play n=900 ms=59951 src_us=66667"""


class StudioRates(unittest.TestCase):
    def test_measured(self):
        r = report(LOG)
        self.assertAlmostEqual(r["preview_fps"], 236000 / 8110)
        self.assertAlmostEqual(r["saved_fps"], 64000 / 7072)
        self.assertAlmostEqual(r["avi_fps"], 1000000 / 105978)
        self.assertAlmostEqual(r["playback_minus_last_deadline_ms"], 17.386)
        self.assertFalse(r["clip_average_meets_target"])

    def test_isolated_discards(self):
        self.assertNotIn("incomplete_frames", report(LOG))
        self.assertEqual(report(LOG.replace("early=64", "short=2"))["incomplete_frames"], 2)
        for field in ("short=103", "short=143", "short=2 short=1", "short=-1"):
            with self.subTest(field=field), self.assertRaises(ValueError):
                report(LOG.replace("early=64", field))

    def test_prepared_rows(self):
        self.assertNotIn("rows_prepared_per_transition", report(LOG))
        for rows in (0, 40, 360):
            text = LOG.replace("early=64", f"ahead={rows * 63}")
            self.assertEqual(report(text)["rows_prepared_per_transition"], rows)
        for value in ("1", "23040", "-8", "8 ahead=8"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                report(LOG.replace("early=64", "ahead=" + value))

    def test_boundary(self):
        self.assertTrue(report(BOUNDARY)["clip_average_meets_target"])
        for text in (BOUNDARY.replace("60000", "60001"), BOUNDARY.replace("66667", "66668")):
            self.assertFalse(report(text)["clip_average_meets_target"])

    def test_incomplete_or_inconsistent(self):
        for bad in (LOG + "\n" + LOG, LOG.split("Play")[0],
                    LOG.replace("Play n=64", "Play n=63"), LOG.replace("fault=0 early", "fault=1 early"),
                    LOG.replace("105978", "0"), LOG.replace("ms=7072", "ms=0"),
                    LOG.replace("dropped=142", "dropped=141"), LOG.replace("rearm=205", "rearm=200"),
                    LOG.replace("105978", "99999", 1)):
            with self.subTest(text=bad), self.assertRaises(ValueError):
                report(bad)


if __name__ == "__main__":
    unittest.main()
