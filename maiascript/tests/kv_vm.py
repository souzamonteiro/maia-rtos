"""Exercise MaiaScript KV bindings across VM processes without user files."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
vm = Path(sys.argv[1]).resolve()
fixtures = root.parent / "tests/hardware"
with tempfile.TemporaryDirectory() as tmp:
    base = Path(tmp)
    settings = base / "VM settings"
    card = base / "SD"
    settings.mkdir()
    card.mkdir()
    image = settings / "maia.kv"
    rw = ("--kv", settings)
    ro = ("--kv-ro", settings)

    def compile_module(name, source):
        subprocess.run([root / "build-ui/maiasc", source, "-I", "lib", "-c", "-o",
                        base / (name + ".mobj")], cwd=root, check=True, timeout=30)

    def run(name, code, *options, diagnostic=""):
        result = subprocess.run([vm, base / (name + ".mobj"), *options], cwd=base,
                                env=dict(os.environ, SDL_VIDEODRIVER="dummy"),
                                text=True, capture_output=True, timeout=20)
        if result.returncode != code or diagnostic not in result.stderr:
            sys.exit(f"{name}: expected {code}, got {result.returncode}\n"
                     f"{result.stdout}{result.stderr}")

    for action in ("set", "get", "remove", "check_removed"):
        compile_module(action, fixtures / f"maia_kv_device_{action}.ms")
    compile_module("library", root / "tests/pairs/33_maia_kv/main.ms")
    compile_module("values", root / "tests/kv_values.ms")
    run("library", 42)
    run("values", 42)
    run("set", 0)
    run("check_removed", 42)
    assert not image.exists()
    run("set", 0, "--sd-ro", card, *rw)
    assert image.stat().st_size == 16384
    original = image.read_bytes()
    run("get", 42, *ro)
    run("remove", 5, *ro)
    run("get", 1, *rw, "--sd", base, diagnostic="outside /sd")
    run("get", 1, *rw, *rw, diagnostic="Usage:")
    assert image.read_bytes() == original
    run("get", 42, *rw, "--sd", card)
    run("remove", 42, *rw)
    run("check_removed", 42, *ro)
    run("library", 42, *rw)
    run("values", 42, *rw)
    assert not list(card.iterdir())
print("PASS KV device fixtures, guest strings, process isolation and persistent settings")
