"""Check the Tab5 clock probe without SDL events or a physical clock fixture."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time

root = Path(__file__).resolve().parents[1]
vm = Path(sys.argv[1]).resolve()
compiler = root / "build-ui/maiasc"
source = root / "tests/clock_values.ms"


def measure(command):
    start = time.monotonic()
    result = subprocess.run(command, cwd=root, capture_output=True, text=True, timeout=10)
    elapsed = time.monotonic() - start
    match = re.search(r"^work=(\d+) sleep=(\d+) delay=(\d+)$", result.stdout, re.M)
    if result.returncode != 42 or not match:
        sys.exit(f"Clock probe failed: {result!r}")
    work, sleep, delay = map(int, match.groups())
    if not work or sleep < 40 or delay < 30 or elapsed < 0.070:
        sys.exit(f"Expected real waits and instruction progress, got {match.group()} in {elapsed}s")
    return work


with tempfile.TemporaryDirectory() as directory:
    module = Path(directory) / "clock.mobj"
    subprocess.run([compiler, source, "-I", "lib", "-c", "-o", module],
                   check=True, cwd=root, timeout=30)
    count = measure([vm, module, "--console"])
    if count != measure([compiler, source, "-I", "lib", "--run"]):
        sys.exit("Cycle counts differ between the two RV32 interpreters")
    print(f"PASS elapsed time and {count} guest instructions on both execution paths")
