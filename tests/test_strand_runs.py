from pathlib import Path
import tempfile
import unittest

from tools.strand_runs import read_run


class LaunchTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        (self.folder / "game.log").write_text(
            "Creating device:\ninfo:  Test GPU:\ninfo:    Driver   : example 1.0\n")
        (self.folder / "XIII.log").write_text("MatchStarting for Plage01.Player")
        self.log = self.folder / "XIIIMongooseFix.log"
        self.data = ("Display: 1920x1080 borderless, vsync off\nGenerated: maximum mip edge 2048\n"
                     "Benchmark: Running\nBenchmark: 120 FPS - Keep current settings, seconds=30.12 "
                     "worst_p95_ms=10.72 max_ms=64.50 hd_bytes=10 generated_bytes=20 pressure=0\n")
        self.log.write_text(self.data)

    def test_device_and_samples(self):
        self.assertEqual(read_run(self.folder)["gpu"], "Test GPU")
        self.assertEqual(read_run(self.folder)["msaa"], "0")
        self.log.write_text("MSAA: 4x on the internal target\n" + self.data)
        self.assertEqual(read_run(self.folder)["msaa"], "4")

    def test_reject_msaa_fallback(self):
        for message in ("4x asked for, the device supports none of it",
                        "4x asked for, 2x is the highest the device supports\nMSAA: 2x",
                        "4x failed (0x1234), retrying without MSAA for this session"):
            with self.subTest(message=message), self.assertRaisesRegex(ValueError, "MSAA fallback"):
                self.log.write_text(self.data + "MSAA: " + message)
                read_run(self.folder)
        self.log.write_text(self.data + "MSAA: off")
        self.assertEqual(read_run(self.folder)["msaa"], "0")

    def test_invalid_runs(self):
        for data in (self.data * 2, self.data.replace("30.12", "29.88"),
                     self.data + "CrashDump: exception", self.data + "DxvkSubmissionQueue: Timeout",
                     self.data + "MSAA: 2x\nMSAA: 4x", self.data + "Benchmark: Cancelled"):
            with self.subTest(data=data), self.assertRaises(ValueError):
                self.log.write_text(data)
                read_run(self.folder)

    def test_crash_in_either_log(self):
        for marker in ("Critical:", "Critical error:", "CrashDump: exception"):
            for path in (self.folder / "XIII.log", self.log):
                original = path.read_text()
                path.write_text(original + marker)
                with self.subTest(path=path, marker=marker), self.assertRaises(ValueError):
                    read_run(self.folder)
                path.write_text(original)

    def test_driver_allocation_failure_without_dump(self):
        with (self.folder / "game.log").open("a") as log:
            log.write("err:   DxvkMemoryAllocator: Memory allocation failed")
        with self.assertRaisesRegex(ValueError, "renderer error"):
            read_run(self.folder)
