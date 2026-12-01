"""Run one headless game, or replay the level-one balance scenarios."""

from __future__ import annotations

import json
import subprocess
import sys

from ..main import main


def regression() -> int:
    cases = (
        ("no towers", "LOSE", []),
        ("two arrow towers", "WIN", ["--build", "5", "5", "--build", "11", "7"]),
    )
    passed = True
    for name, expected, builds in cases:
        proc = subprocess.run(
            [sys.executable, "-m", "engine.tools.headless_run",
             "--level", "1", "--seed", "0", *builds],
            capture_output=True, encoding="utf-8", check=False,
        )
        if proc.returncode or not proc.stdout:
            print(f"{name}: {proc.stderr.strip()}", file=sys.stderr)
            passed = False
            continue

        *lines, outcome = proc.stdout.splitlines()
        waves = {}
        result = None
        for event in map(json.loads, lines):
            kind = event["type"]
            if kind == "wave":
                counts = waves[event["wave"]] = {"kill": 0, "leak": 0}
            elif kind in ("kill", "leak"):
                counts[kind] += 1
            elif kind == "result":
                result = event
        if result is None:
            print(f"{name}: missing result", file=sys.stderr)
            passed = False
            continue

        print(f"{name}: {outcome} (expected {expected})")
        for index, counts in waves.items():
            print(f"  wave {index}: kills={counts['kill']}, leaks={counts['leak']}")
        print(f"  gold={result['gold_left']}, hp={result['hp_left']}, ticks={result['tick']}")
        passed &= outcome == expected and len(waves) == 3
    return 0 if passed else 1


def run(argv=None) -> int:
    args = list(sys.argv[1:] if argv is None else argv)
    if args == ["--regression"]:
        return regression()
    return main(["--headless", *args])


if __name__ == "__main__":
    sys.exit(run())
