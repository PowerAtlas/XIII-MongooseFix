"""Read the two logs from one continuous beach playthrough, without changing game files."""
import argparse
from datetime import datetime
from pathlib import Path
import re

if __package__:
    from .strand_runs import benchmarks, has_crash
else:
    from strand_runs import benchmarks, has_crash


def check_session(game, plugin):
    start = re.findall(r"Log file open, (\d+/\d+/\d+ \d+:\d+:\d+)", game)
    loaded = re.findall(r"Starting XIIIMongooseFix .*? at (\d+-\d+-\d+ \d+:\d+:\d+)", plugin)
    if len(start) != 1 or len(loaded) != 1 or abs((
        datetime.strptime(start[0], "%m/%d/%y %H:%M:%S") -
        datetime.fromisoformat(loaded[0])).total_seconds()) > 60:
        raise ValueError("Keine eindeutigen Startzeiten aus derselben Sitzung.")
    if has_crash(game, plugin):
        raise ValueError("Absturz im Protokoll.")
    maps = re.findall(r"MatchStarting for (Plage0[01])\.", game, re.I)
    if not re.search("00.*01", "".join(maps)):
        raise ValueError("Plage00 und anschließend Plage01 nicht nachgewiesen.")
    results = re.findall(r"Benchmark: (\d+ FPS - .+)", plugin)
    if not results or len(benchmarks(plugin)) != len(results):
        raise ValueError("Kein F10-Ergebnis im Protokoll.")
    return "\n".join(results)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    folder = parser.parse_args().game / "system"
    try:
        result = check_session((folder / "XIII.log").read_text(errors="replace"),
                               (folder / "plugins/XIIIMongooseFix.log").read_text(errors="replace"))
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print("Beide Strandabschnitte gestartet. Sichtprüfung und Abschluss im Spiel separat beurteilen.")
    print(result)
