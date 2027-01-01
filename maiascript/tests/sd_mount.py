"""Run a freshly compiled RV32 file client on two isolated SD mounts."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
vm = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as tmp:
    base = Path(tmp)
    module = base / "client.mobj"
    subprocess.run([root / "build-ui/maiasc", "tests/sd_mount.ms", "-I", "lib",
                    "-c", "-o", module], cwd=root, check=True, timeout=30)
    card = base / "SD card"
    (card / "data").mkdir(parents=True)
    (card / "input.txt").write_bytes(b"ABCDEF")
    (base / "outside").write_bytes(b"outside")
    for option, expected in [("--sd-ro", 43), ("--sd", 42)]:
        result = subprocess.run([vm, module, option, card], timeout=20,
                                env=dict(os.environ, SDL_VIDEODRIVER="dummy"))
        if result.returncode != expected:
            sys.exit(f"{option} returned {result.returncode}, expected {expected}")
        assert (card / "input.txt").read_bytes() == b"ABCDEF"
        remaining = list((card / "data").iterdir())
        assert not remaining, remaining
        assert (base / "outside").read_bytes() == b"outside"
print("PASS RV32 read-only and writable SD mounts")
