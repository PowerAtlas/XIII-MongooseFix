import contextlib
import io
import tempfile
import unittest
from pathlib import Path

from tools.headroom import measure


class HeadroomTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.log = Path(folder.name) / "game.log"
        self.dxvk = Path(folder.name) / "dxvk.log"
        self.dxvk.write_text("info: initialised")
        self.row = ("Perf: frames=300 mean_ms=10 p95_ms=12.50 max_ms=22 "
                    "hd_dds_bytes=0 generated_dds_bytes=805306368 deferred=0 failures=0\n")

    def check_run(self, content):
        self.log.write_text(content)
        with contextlib.redirect_stdout(io.StringIO()):
            return measure(self.log, 60, 25, 2, self.dxvk)

    def test_exact_limits(self):
        self.assertTrue(self.check_run(self.row * 5))
        for before, after in (("12.50", "12.51"), ("805306368", "805306369"),
                              ("failures=0", "failures=1"), ("deferred=0", "deferred=1")):
            self.assertFalse(self.check_run(self.row * 4 + self.row.replace(before, after)))

    def test_slow_outliers_reduce_average(self):
        self.assertFalse(self.check_run(self.row.replace("mean_ms=10", "mean_ms=13") * 5))

    def test_invalid_windows(self):
        for content in (self.row * 4, self.row * 5 + "Display: 640x480",
                        self.row * 5 + "CrashDump: exception", self.row.replace("mean_ms=10", "mean_ms=0") * 5):
            with self.assertRaises(ValueError):
                self.check_run(content)

    def test_failed_driver(self):
        self.dxvk.write_text("err: DxvkSubmissionQueue: Timeout occured, GPU likely hung.")
        with self.assertRaisesRegex(ValueError, "Renderer error"):
            self.check_run(self.row * 5)

    def test_driver_allocation_failure_without_dump(self):
        self.dxvk.write_text("err:   DxvkMemoryAllocator: Memory allocation failed")
        with self.assertRaisesRegex(ValueError, "Renderer error"):
            self.check_run(self.row * 5)

    def test_independent_overlay_change(self):
        with self.assertRaisesRegex(ValueError, "settings changed"):
            self.check_run(self.row * 2 + "Texture overlay: mode 2, separate DDS packs true\n" + self.row * 4)
