"""Guard the constants that exist on both the C++ and the Python side of the
pilot: if one side changes, this test fails instead of letting the two drift
apart silently (review finding: duplicated cross-language constants)."""
import unittest
from pathlib import Path

from tools import strand_patch, strand_runs

ROOT = Path(__file__).resolve().parents[1]


class SharedConstants(unittest.TestCase):
    def test_actor_hashes_match_costumes_sh(self):
        sh = (ROOT / 'tools/costumes.sh').read_text()
        self.assertEqual(len(strand_patch.ACTORS), 4)
        for actor in strand_patch.ACTORS:
            key = actor.rsplit('/', 1)[-1].removesuffix('.dds')
            self.assertIn(key, sh)

    def test_probe_hash_in_shore_pass_and_export(self):
        self.assertIn('318AB160747C9E1F', (ROOT / 'source/d3d8to9/shore_pass.inl').read_text())
        self.assertIn('318AB160747C9E1F', (ROOT / 'tools/strand_export.py').read_text())

    def test_cache_budgets_match_cpp(self):
        cpp = (ROOT / 'source/d3d8to9/hd_textures.cpp').read_text()
        py = (ROOT / 'tools/headroom.py').read_text()
        self.assertIn('128u << 20', cpp)
        self.assertIn('(128 << 20)', py)
        self.assertIn('1024u << 20', cpp)
        self.assertIn('(1024 << 20)', py)

    def test_benchmark_log_format_matches_parser(self):
        inl = (ROOT / 'source/d3d8to9/benchmark.inl').read_text()
        for field in ('seconds=%.2f', 'worst_p95_ms=%.2f', 'max_ms=%.2f', 'hd_bytes=%zu',
                      'generated_bytes=%zu', 'pressure=%d'):
            self.assertIn(field, inl)
        line = ('Benchmark: 60 FPS - Keep current settings, seconds=30.00 '
                'worst_p95_ms=2.00 max_ms=5.00 hd_bytes=123 generated_bytes=456 pressure=0')
        results = strand_runs.benchmarks(line)
        self.assertEqual(results, [('60', 'Keep current settings', '30.00', '2.00', '5.00',
                                      '123', '456', '0')])

    def test_measure_seconds_match_cpp(self):
        import re
        hpp = (ROOT / 'source/d3d8to9/benchmark.hpp').read_text()
        py = (ROOT / 'tools/strand_runs.py').read_text()
        measure_ms = int(re.search(r'measureMs = (\d+)', hpp).group(1))
        min_seconds = int(re.search(r'MIN_MEASURE_SECONDS = (\d+)', py).group(1))
        self.assertEqual(measure_ms / 1000, min_seconds)

    def test_profile_names_match_matrix(self):
        import ast
        import re
        h = (ROOT / 'source/graphics/profiles.h').read_text()
        names = re.findall(r'\{ "(\w+)",', h)
        matrix = (ROOT / 'tools/strand_matrix.py').read_text()
        listed = re.search(r"enumerate\((\[[^\]]*\])\)", matrix).group(1)
        self.assertEqual(names, ast.literal_eval(listed))

    def test_actor_numbers_match_uv_tool(self):
        import re
        sh = (ROOT / 'tools/costumes.sh').read_text()
        rs = (ROOT / 'tools/strand_uv.rs').read_text()
        sh_actors = set(re.search(r'for actor in ([\d ]+);', sh).group(1).split())
        rs_actors = set(re.findall(r'"(\d)" =>', rs))
        self.assertEqual(sh_actors, rs_actors)

    def test_gallery_page_size_matches(self):
        import re
        ui = (ROOT / 'source/ui/gallery.inl').read_text()
        d3d = (ROOT / 'source/d3d8to9/gallery.inl').read_text()
        page = int(re.search(r'pageSize = (\d+)', ui).group(1))
        limit = int(re.search(r'previewQueueLimit = (\d+)', d3d).group(1))
        self.assertEqual(page, limit)

    def test_both_probe_hashes_in_shore_pass(self):
        inl = (ROOT / 'source/d3d8to9/shore_pass.inl').read_text()
        self.assertIn('318AB160747C9E1F', inl)
        self.assertIn('563DBFBF28E1A578', inl)

    def test_log_markers_exist_in_cpp_sources(self):
        # Markers the Python tools parse; each must exist in the C++ source that writes it.
        markers = {
            'source/d3d8to9/hd_textures.cpp': ['Perf: frames='],
            'source/graphics/msaa.ixx': ['MSAA: '],
            'source/display/display.ixx': ['Display: '],
            'source/core/texturepack.ixx': ['Texture overlay: mode ', 'separate DDS packs ', 'Texture Pack: '],
            # Status() prepends "Benchmark: "; the tools match "Benchmark: Running"/"... Cancelled"
            'source/d3d8to9/benchmark.inl': ['"Benchmark: %s"', 'Running - ', 'Cancelled - '],
        }
        for name, fragments in markers.items():
            text = (ROOT / name).read_text()
            for fragment in fragments:
                self.assertIn(fragment, text, f'{fragment} missing in {name}')


if __name__ == '__main__':
    unittest.main()
