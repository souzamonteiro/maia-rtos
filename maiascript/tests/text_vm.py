"""Run the Tab5 text module and exercise guest-only address boundaries."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
vm = Path(sys.argv[1]).resolve()


def check(source, expected, diagnostic="", option=None, output=None):
    subprocess.run([root / "build-ui/maiasc", source, "-I", "lib", "-c", "-o", module],
                   check=True, cwd=root, timeout=30)
    result = subprocess.run([vm, module] + ([option] if option else []), cwd=folder, env=dict(os.environ, SDL_VIDEODRIVER="dummy"),
                            capture_output=True, text=True, timeout=15)
    if (result.returncode != expected or diagnostic not in result.stderr or
            (output is not None and result.stdout != output)):
        sys.exit(f"{source}: expected {expected} {diagnostic}, got {result.returncode}\n"
                 f"{result.stdout}{result.stderr}")


with tempfile.TemporaryDirectory() as folder:
    module = Path(folder) / "text.mobj"
    check(root / "tests/text_values.ms", 42)
    check(root / "tests/copy_touch.ms", 42, output="poll=0 x=0 y=0\n")
    check(root / "tests/copy_touch.ms", 42, option="--console", output="poll=-1 x=0 y=0\n")
    check(root / "tests/touch_samples.ms", 42, output="pressed=0 released=100 unavailable=0\n")
    check(root / "tests/touch_events.ms", 0, option="--touch-test", output=(
        "1 1 180 220 1\n0 1 180 220 1\n3 1 280 290 1\n2 0 280 290 0\n0 0 280 290 0\n"))
    source = Path(folder) / "boundary.ms"
    # Only the VM has this 64 KiB memory layout. Never deploy these probes.
    for expression, code, error in [
        ('strncmp(end, "a", 1) + 42', 42, ""),
        ('strncmp(end, "b", 2) + 43', 42, ""),
        ('strncmp(outside, outside, 0) + 42', 42, ""),
        ('strncmp(end, "a", 2)', 1, "Invalid text address"),
        ('strcmp("a", outside)', 1, "Invalid text address"),
        ('strlen(end)', 1, "Unterminated string"),
        ('strlen(outside)', 1, "Invalid text address"),
    ]:
        source.write_text('import maia.text;\ni32 main() { string end = 65535; '
                          'string outside = 65536; end[0] = 97; return ' + expression + '; }\n')
        check(source, code, error)
    invalid = "Invalid guest buffer range"
    for body, error in [
        ("strncpy(dst, end, 1); return dst[0];", ""),
        ("end[0] = 0; strncpy(dst, end, 2); return 42 + dst[1];", ""),
        ('strncpy(end, "Z", 1); return end[0] - 48;', ""),
        ("strncpy(outside, outside, 0); return 42;", ""),
        ("strncpy(dst, end, 2); return 42;", invalid),
        ('strncpy(end, "X", 2); return 42;', invalid),
        ('strncpy(dst, "X", -1); return 42;', invalid),
        ("strncpy(dst, outside, 1); return 42;", invalid),
        ("strncpy(end, end, 1); return 42;", "Overlapping strncpy ranges"),
    ]:
        source.write_text("import maia.text;\ni32 main() { string end = 65535; "
                          "string outside = 65536; u8[2] dst; dst[1] = 1; end[0] = 42; " + body + " }\n")
        check(source, 1 if error else 42, error, option="--console")
print("PASS text, bounded copies, guest limits and SDL touch polling")
