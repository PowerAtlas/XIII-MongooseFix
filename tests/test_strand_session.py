import unittest

from tools.strand_session import check_session


class StrandSession(unittest.TestCase):
    game = ("Log: Log file open, 12/14/26 12:39:32\n"
            "ScriptLog: MP-] MatchStarting for Plage00.XIIIPlayerController0\n"
            "ScriptLog: MP-] MatchStarting for Plage01.XIIIPlayerController0\n")
    plugin = ("[12:39:33.134] [info] Starting XIIIMongooseFix V2 DEV (2.0.0) at 2026-12-14 12:39:33\n"
              "[info] Benchmark: 923 FPS - Keep current settings, seconds=30.85 worst_p95_ms=2.01 "
              "max_ms=6.22 hd_bytes=4137152 generated_bytes=328564128 pressure=0\n")

    def test_route(self):
        self.assertIn("923 FPS", check_session(self.game, self.plugin))
        for game in (self.game.replace("Plage00", "Plage01"), self.game.replace("12/14", "12/13"),
                     self.game.replace("Plage01", "Plage00"), self.game + "Critical: General protection fault!"):
            with self.assertRaises(ValueError):
                check_session(game, self.plugin)

    def test_incomplete_or_failed_measurement(self):
        for log in ("", self.plugin.replace("30.85", "29.50"), self.plugin.split("hd_bytes")[0],
                    self.plugin + "CrashDump: exception", self.plugin.replace("2.01", "9.20")):
            with self.subTest(log=log), self.assertRaises(ValueError):
                check_session(self.game, log)

    def test_crash_in_either_log(self):
        for marker in ("Critical:", "Critical error:", "CrashDump: exception"):
            for game, plugin in ((self.game + marker, self.plugin), (self.game, self.plugin + marker)):
                with self.subTest(marker=marker), self.assertRaises(ValueError):
                    check_session(game, plugin)
