"""Run the Tab5 buffer module and exercise guest-only address boundaries."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
vm = Path(sys.argv[1]).resolve()


def check(source, expected, diagnostic=""):
    subprocess.run([root / "build-ui/maiasc", source, "-I", "lib", "-c", "-o", module],
                   check=True, cwd=root, timeout=30)
    result = subprocess.run([vm, module], cwd=folder, env=dict(os.environ, SDL_VIDEODRIVER="dummy"),
                            capture_output=True, text=True, timeout=15)
    if result.returncode != expected or diagnostic not in result.stderr:
        sys.exit(f"{source}: expected {expected} {diagnostic}, got {result.returncode}\n"
                 f"{result.stdout}{result.stderr}")


with tempfile.TemporaryDirectory() as folder:
    module = Path(folder) / "buffer.mobj"
    check(root / "tests/buffer_values.ms", 42)
    source = Path(folder) / "boundary.ms"
    # VM-only address probes. Never send these modules to a device.
    invalid = "Invalid guest buffer range"
    overlap = "Overlapping memcpy ranges"
    for body, error in [
        ("memset(65535, 42, 1); return last[0];", ""),
        ("memcpy(65535, 65534, 1); return last[0];", ""),
        ("memmove(65534, 65533, 2); return last[0];", ""),
        ("return memcmp(65535, 65534, 0) + 42;", ""),
        ("memset(0, 1, 0); memcpy(0, 0, 0); memmove(0, 0, 0); return memcmp(0, 0, 0) + 42;", ""),
        ("return memcpy(65535, 65532, 2);", invalid),
        ("return memcpy(65532, 65535, 2);", invalid),
        ("return memmove(65536, 65534, 1);", invalid),
        ("return memmove(65534, -1, 1);", invalid),
        ("return memset(65535, 0, 2);", invalid),
        ("return memset(65534, 0, -1);", invalid),
        ("return memcmp(65535, 65533, 2);", invalid),
        ("return memcmp(65533, 65535, 2);", invalid),
        ("return memcpy(65534, 0, 1);", invalid),
        ("return memcpy(65533, 65534, 2);", overlap),
        ("return memcpy(65534, 65533, 2);", overlap),
        ("return memcpy(65534, 65534, 1);", overlap),
    ]:
        source.write_text("import maia.buffer;\ni32 main() { u8* last = 65535; "
                          "memset(65534, 42, 1); " + body + " }\n")
        check(source, 1 if error else 42, error)
print("PASS byte buffers, overlapping spans and guest memory limits")
