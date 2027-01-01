"""Exercise native console imports without a working SDL video driver."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
vm = Path(sys.argv[1]).resolve()
expected = "MaiaScript\n-42\nready\n-7 42 ff AB A OK %\n-007 0000002A\ncount=19\ndone\n"


def check(source, output="", code=42, error="", options=("--console",)):
    subprocess.run([root / "build-ui/maiasc", source, "-I", "lib", "-c", "-o", module],
                   check=True, cwd=root, timeout=30)
    result = subprocess.run([vm, module, *options], cwd=folder, capture_output=True,
                            env=dict(os.environ, SDL_VIDEODRIVER="unavailable"),
                            text=True, encoding="utf-8", timeout=15)
    if result.returncode != code or output != result.stdout or error not in result.stderr:
        sys.exit(f"{source}: expected {code}, {output!r}, {error!r}, got {result!r}")


with tempfile.TemporaryDirectory() as folder:
    module = Path(folder) / "console.mobj"
    check(root / "tests/console_values.ms", expected)
    check(root / "tests/console_values.ms", expected, options=("--console", "--sd-ro", folder))
    check(root / "tests/pairs/17_printf/main.ms", "Format test: int=42, hex=ff, char=A, str=PASS\n")
    floats = root / "tests/printf_float.ms"
    lines = ("1.250000\n-17 2.50 ok -3.5\n1.0 2.0 3.0 4 5.25 end\n"
             "1 2 3 4 5 6.5 7\n1.5 2.5 3.5 4.5 5.5 6.5 7.5\n")
    check(floats, lines)
    emulated = subprocess.run([root / "build-ui/maiasc", floats, "-I", "lib", "--run"],
                              cwd=root, capture_output=True, text=True, timeout=30)
    if emulated.returncode != 42 or emulated.stdout != lines + "42\n":
        sys.exit(f"Unexpected compiler printf output: {emulated!r}")
    source = Path(folder) / "probe.ms"
    source.write_text(r'''import maia.sys;
i32 main() {
    print(0);
    println(0);
    sys.printFloat(1.25);
    printf("%i %.2f %u\n", -17, 2.5, -1);
    if (printf("%s", "ação") != 6) { return 1; }
    return 42;
}
''', encoding="utf-8")
    check(source, "\n1.250000\n-17 2.50 4294967295\nação")
    source.write_text('import maia.sys;\ni32 main() { printf("x",1,2,3,4,5,6,7,8); return 42; }')
    rejected = subprocess.run([root / "build-ui/maiasc", source, "-I", "lib", "-o", module],
                              cwd=root, capture_output=True, text=True, timeout=30)
    if not rejected.returncode or "invalid printf argument count" not in rejected.stderr:
        sys.exit(f"Excess arguments must fail at compile time: {rejected!r}")
    for statement, error in [
        ('printf("bad%n", 1)', "Unsupported printf format"),
        ('printf("bad%")', "Incomplete printf format"),
        ('printf("%99999999d", 1)', "Excessive printf width"),
        ('printf("%.10f", 1.0)', "Excessive printf width or precision"),
        ('printf("%d%d%d%d%d%d%d%d")', "Too many printf arguments"),
        ('printf(0)', "Null printf format"),
        ('printf("%s", 0)', "Null printf string"),
        ('printf("%s", 65536)', "Invalid text address"),
        ('puts(0)', "Null puts string"),
        ('print(-1)', "Invalid text address"),
        ('println(65536)', "Invalid text address"),
    ]:
        source.write_text('import maia.sys;\ni32 main() { ' + statement + '; return 42; }\n')
        check(source, code=1, error=error)
    check(root / "tests/console_values.ms", code=1, error="Usage:", options=("--console", "--notes"))
print("PASS console output, byte counts, format limits and headless execution")
