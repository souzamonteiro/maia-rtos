"""Run the Tab5 text module and exercise guest-only address boundaries."""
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
    module = Path(folder) / "text.mobj"
    check(root / "tests/text_values.ms", 42)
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
print("PASS text module, bounded comparisons and guest memory limits")
