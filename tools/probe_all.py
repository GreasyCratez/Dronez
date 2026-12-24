"""Runs the probe's tests side by side.   python tools/probe_all.py [test ...]"""
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

root = Path(__file__).resolve().parents[1]
(root / "build").mkdir(exist_ok=True)
tests = sys.argv[1:] or ["rules", "tune", "alias", "feed", "season", "screen", "parts0", "parts1", "parts2",
                         "bank0", "bank1", "bank2", "bank3", "long0", "long1", "long2", "long3", "long4", "stress"]


def run(name):
    t = time.time()
    r = subprocess.run([str(root / "build/probe.exe"), name], cwd=root, capture_output=True, text=True, encoding="utf-8", errors="replace")
    return name, r.returncode, r.stdout + r.stderr, time.time() - t


bad = 0
with ThreadPoolExecutor(5) as pool:
    for name, code, text, secs in pool.map(run, tests):
        print("== %s: %s in %.0f s" % (name, "ok" if code == 0 else "FAILED", secs))
        print("\n".join(line for line in text.splitlines() if "all checks passed" not in line), flush=True)
        bad += code != 0
if not sys.argv[1:]:
    for alone in ("still", "speed"):                         # alone, or the timings mean nothing
        r = run(alone)
        print("== %s: %s" % (alone, "ok" if r[1] == 0 else "FAILED"))
        print(r[2])
        bad += r[1] != 0
print("probe_all: %s" % ("PASS" if not bad else "%d FAILED" % bad))
sys.exit(bad)
