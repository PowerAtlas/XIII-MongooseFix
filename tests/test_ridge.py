import os
from pathlib import Path
import unittest

from tools.ridge import trial


class Ridge(unittest.TestCase):
    @unittest.skipUnless(os.getenv("XIII_PLAGE01"), "requires local Steam beach map")
    def test_shared_vertices(self):
        path = Path(os.environ["XIII_PLAGE01"])
        before = path.read_bytes()
        self.assertEqual(trial(path), {47: 10.15625, 48: -12.5, 49: -12.5, 50: -12.5})
        self.assertEqual(path.read_bytes(), before)
