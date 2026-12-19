"""Estimate beach pilot margins from one uncapped, fixed-settings MongooseFix log."""
import argparse
import math
import re
from pathlib import Path

try:
    from strand_runs import ALLOCATION_FAILURE, perf_fields  # run as a script from tools/
except ImportError:
    from tools.strand_runs import ALLOCATION_FAILURE, perf_fields  # imported as tools.headroom


def measure(path, target, reserve, warmup, dxvk_log=None):
    if dxvk_log is not None:
        text = dxvk_log.read_text(errors="replace")
        for marker in (ALLOCATION_FAILURE, "DxvkSubmissionQueue: Timeout", "LLVM ERROR:", "VK_ERROR_DEVICE_LOST",
                       "VK_ERROR_OUT_OF_DEVICE_MEMORY", "VK_ERROR_OUT_OF_HOST_MEMORY"):
            if marker in text:
                raise ValueError(f"Renderer error ({marker}). Exclude this run from comparisons.")
    rows = []
    for line in path.read_text(errors="replace").splitlines():
        if "CrashDump: exception" in line:
            raise ValueError("Crash recorded. Exclude this run from comparisons.")
        if rows and any(key in line for key in ("Display: ", "Generated overlay:", "Texture overlay:", "MSAA:", "Shader: ")):
            raise ValueError("Renderer settings changed during measurement. Use a single configuration.")
        if "Perf: frames=" in line:
            row = {k: float(v) for k, v in perf_fields(line)}
            required = {"frames", "mean_ms", "p95_ms", "max_ms", "hd_dds_bytes",
                        "generated_dds_bytes", "deferred", "failures"}
            if not required <= row.keys():
                raise ValueError("Incomplete Perf row. Use the U04 pressure-test build.")
            if (not all(math.isfinite(v) for v in row.values()) or row["frames"] < 1
                    or row["mean_ms"] <= 0 or not 0 < row["p95_ms"] <= row["max_ms"]):
                raise ValueError("Invalid Perf timing. Check for an incomplete log.")
            rows.append(row)
    warm = rows[warmup:]
    if len(warm) < 3:
        raise ValueError("Need at least three complete windows after warmup.")
    fps = 1000 * sum(r["frames"] for r in warm) / sum(r["mean_ms"] * r["frames"] for r in warm)
    p95 = max(r["p95_ms"] for r in warm)
    margins = {
        "mean frame time": 100 * (1 - target / fps),
        "frame time": 100 * (1 - p95 * target / 1000),
        # Budgets mirror the C++ caches in source/d3d8to9/hd_textures.cpp (1 GiB generated,
        # 128 MiB HD); tests/test_shared_constants.py fails if one side changes.
        "generated cache": 100 * (1 - max(r["generated_dds_bytes"] for r in rows) / (1024 << 20)),
        "HD cache": 100 * (1 - max(r["hd_dds_bytes"] for r in rows) / (128 << 20)),
    }
    print(f"{path.name}  {len(warm)} warm windows  {fps:.1f} fps  worst window p95 {p95:.2f} ms")
    print(f'Peak {max(r["max_ms"] for r in rows):.2f} ms including startup, '
          f'{max(r["max_ms"] for r in warm):.2f} ms after warmup')
    print(f"At {target} fps with {reserve:g}% reserve, p95 must stay at or below "
          f"{1000 * (1 - reserve / 100) / target:.2f} ms")
    for label, value in margins.items():
        print(f"{label} margin {value:.1f}%")
    print(f'Deferred {rows[-1]["deferred"]:.0f}  failed {rows[-1]["failures"]:.0f}')
    return min(margins.values()) >= reserve and not any(r["deferred"] or r["failures"] for r in rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--dxvk-log", type=Path, help="DXVK log from the same run for timeout checks")
    parser.add_argument("--target", type=int, default=60)
    parser.add_argument("--reserve", type=float, default=25)
    parser.add_argument("--warmup", type=int, default=2, help="first windows to omit from timing")
    args = parser.parse_args()
    if args.target < 1 or not 0 <= args.reserve < 100 or args.warmup < 0:
        parser.error("Choose positive FPS, 0 to <100 percent reserve and nonnegative warmup.")
    try:
        ok = measure(args.log, args.target, args.reserve, args.warmup, args.dxvk_log)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    print("Within pilot margins" if ok else "Below pilot margins")
    raise SystemExit(0 if ok else 1)
