import csv
from pathlib import Path
import tempfile
import unittest

from tools.strand_matrix import matrix


class StartMatrixTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.output = self.root / 'matrix.csv'
        for level in ('Plage00', 'Plage01'):
            for profile in range(6):
                for pack in range(3):
                    run = self.root / f'grid-{level}-{profile}-{pack}'
                    run.mkdir()
                    (run / 'game.log').write_text('')
                    (run / 'XIII.log').write_text(f'MatchStarting for {level}.Player')
                    (run / 'XIIIMongooseFix.log').write_text(
                        f'Generated overlay: {"on" if pack == 2 else "off"}\n'
                        f'Texture Pack: {"TexturesAI" if pack else "TexturesPC"}\n'
                        'Perf: frames=123 max_ms=4 p95_ms=2 hd_dds_bytes=1 '
                        'generated_dds_bytes=2 deferred=0 failures=0\n')
        self.run_dir = self.root / 'grid-Plage00-2-0'

    def test_flat_layout_and_legacy_repeat(self):
        matrix(self.root, self.output)
        with self.output.open() as stream:
            rows = list(csv.DictReader(stream))
        self.assertEqual(len(rows), 36)
        self.assertEqual(rows[6]['run'], self.run_dir.name)
        self.run_dir.rename(self.root / 'repeat0')
        matrix(self.root, self.output)
        with self.output.open() as stream:
            self.assertEqual(list(csv.DictReader(stream))[6]['run'], 'repeat0')

    def test_pending_pack_is_not_a_valid_start(self):
        with (self.run_dir / 'XIIIMongooseFix.log').open('a') as stream:
            stream.write('from the next launch')
        with self.assertRaisesRegex(ValueError, 'reliable startup'):
            matrix(self.root, self.output)

    def test_stock_packages_and_live_overlays(self):
        for mode in range(3):
            p = self.root / f'grid-Plage00-2-{mode}' / 'XIIIMongooseFix.log'
            p.write_text(f'Texture overlay: mode {mode}, separate DDS packs true\n'
                         'Texture Pack: TexturesPC\n' + p.read_text().splitlines(True)[-1])
        matrix(self.root, self.output)
        p.write_text(p.read_text() + 'Texture overlay: mode 0, separate DDS packs true\n')
        with self.assertRaisesRegex(ValueError, 'Check overlay'):
            matrix(self.root, self.output)
