"""Summarize isolated Plage01 DXVK launches with one completed benchmark each."""
import csv
from pathlib import Path
import re
import sys

# Minimum measured seconds of a valid benchmark window.
# Equals BeachBenchmark::measureMs / 1000 in source/d3d8to9/benchmark.hpp;
# tests/test_shared_constants.py fails if the two drift apart.
MIN_MEASURE_SECONDS = 30

# Key=value pairs of one "Perf: frames=..." log line, as written by
# source/d3d8to9/hd_textures.cpp. Shared by headroom.py and strand_matrix.py.
def perf_fields(line):
    return re.findall(r"(\w+)=([\d.]+)", line)


def one(pattern, text):
    matches = set(re.findall(pattern, text))
    if len(matches) != 1:
        raise ValueError(f"Missing or inconsistent {pattern}")
    return matches.pop()


# DXVK may report an allocation failure before a dump can be written.
ALLOCATION_FAILURE = "DxvkMemoryAllocator: Memory allocation failed"


def has_crash(*logs):
    return any(marker in log for log in logs
               for marker in ("Critical:", "Critical error:", "CrashDump: exception", ALLOCATION_FAILURE))


def benchmarks(log):
    results = re.findall(r"Benchmark: (\d+) FPS - (.+?), seconds=([\d.]+) worst_p95_ms=([\d.]+) "
                         r"max_ms=([\d.]+) hd_bytes=(\d+) generated_bytes=(\d+) pressure=([01])$", log, re.M)
    for result in results:
        _, _, seconds, p95, peak, *_ = result
        if not (MIN_MEASURE_SECONDS <= float(seconds) < float("inf") and 0 < float(p95) <= float(peak) < float("inf")):
            raise ValueError("Incomplete or corrupt timings")
    return results


def read_run(folder):
    log, driver, game = [(folder / name).read_text(errors="replace")
                         for name in ("XIIIMongooseFix.log", "game.log", "XIII.log")]
    if "MatchStarting for Plage01." not in game or has_crash(driver, log, game) or any(
            term in driver + log + game for term in
            ("VK_ERROR_", "Queue: Timeout", "LLVM ERROR:",
             "Benchmark: Cancelled")):
        raise ValueError("Invalid launch or renderer error")
    gpu, version = one(r"Creating device:\s+info:\s+(.+?):\s+info:\s+Driver\s+: (.+)", driver)
    res = one(r"Display: (\d+x\d+).*vsync off", log)
    modes = set()
    for message in re.findall(r"MSAA: (.*)", log):
        active = re.fullmatch(r"([248])x(?: on the internal target)?", message)
        if not active and message != "off":
            raise ValueError(f"MSAA fallback or unconfirmed mode: {message}")
        modes.add(active[1] if active else "0")
    if len(modes) > 1:
        raise ValueError("Inconsistent MSAA mode")
    aa = modes.pop() if modes else "0"
    edge = one(r"maximum mip edge (\d+)", log)
    results = benchmarks(log)
    if len(results) != 1 or log.count("Benchmark: Running") != 1:
        raise ValueError("Expected one completed benchmark")
    fps, advice, seconds, p95, peak, hd, generated, pressure = results[0]
    return dict(run=folder.name, gpu=gpu, driver=version, render=res, msaa=aa,
                detail=edge, seconds=seconds, fps=fps, worst_p95_ms=p95, max_ms=peak,
                hd_bytes=hd, generated_bytes=generated, pressure=pressure, advice=advice)


if __name__ == "__main__":
    if not sys.argv[1:]:
        sys.exit("Pass one or more run directories")
    runs = [read_run(Path(name)) for name in sys.argv[1:]]
    writer = csv.DictWriter(sys.stdout, fieldnames=runs[0], lineterminator="\n")
    writer.writeheader()
    writer.writerows(runs)
