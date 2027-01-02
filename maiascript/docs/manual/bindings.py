"""Inventory literal module imports and services in the native and VM sources."""
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]


def names(path, pattern):
    return set(re.findall(pattern, (ROOT / path).read_text(encoding="utf-8"), re.M))


def imports(path):
    return names(path, r"^\s*extern\s+[\w.*]+\s+(\w+)\s*\(")


def declarations(directory):
    return set().union(*(imports(p) for p in (ROOT / directory).rglob("*.ms")))


library = declarations("maiascript/lib")
app_sources = list((ROOT / "maiascript/apps").glob("*/main.ms"))
# An application may use only library imports and declare no externs.
apps = declarations("maiascript/apps")
loader = names("components/exec/elf_loader.c", r'strcmp\(symbol_name, "(\w+)"\)')
loader = {name for name in loader if not name.startswith("__")}
compat = names("components/exec/legacy_host_compat.c", r'strcmp\(name, "(\w+)"\)')
fs = names("boards/m5stack/tab5/maiascript_fs.c", r'\{ "(host_fs_\w+)",')
kv = names("boards/m5stack/tab5/maiascript_kv.c", r'mnm_register_symbol\("(host_kv_\w+)"')
runtime = "maiascript/desktop/runtime.cpp"
vm = names(runtime, r'hooks\["(\w+)"\]') | names(runtime, r'draw\("(\w+)",')
vm.update(names("maiascript/include/guest_clock.hpp", r'hooks\["(\w+)"\]'))
for group in names(runtime, r'for \(auto name : \{([^}]+)\}\)'):
    vm.update(re.findall(r'"(\w+)"', group))
native = loader | compat | fs | kv
if not all((library, app_sources, loader, compat, fs, kv, vm)):
    sys.exit("A binding source is empty. Review source patterns before publishing.")

rows = [
    "# MaiaScript module bindings",
    "",
    "Generated with `python3 maiascript/docs/manual/bindings.py`. CI uses `--check`.",
    "The table compares literal symbol names in source. It excludes compiler helpers",
    "and C APIs outside the module interface. An entry does not prove signature",
    "compatibility, successful execution or availability in every firmware build.",
    "Application declarations are direct externs, independent of imports.",
    "",
    f"Of {len(native)} native service names, {len(native & library)} occur in the library",
    f"and {len(native & vm)} have a desktop hook. See the [application guide](03-applications.md)",
    "for simulated behavior. VM cycles count instructions. Display sync is a no-op. VM file",
    "access uses --notes, --sd or --sd-ro. Persistent settings use --kv or --kv-ro.",
    "VM argument checks serve the pointer self-test.",
    "",
    "| Symbol | Library extern | App extern | Native source | VM hook |",
    "| --- | --- | --- | --- | --- |",
]
for name in sorted(native | library | apps | vm):
    providers = [label for label, group in (("Loader", loader), ("Compatibility", compat),
                 ("Tab5 FS", fs), ("Tab5 KV", kv)) if name in group]
    lib, app, hook = ("yes" if name in group else "—" for group in (library, apps, vm))
    rows.append(f"| `{name}` | {lib} | {app} | {', '.join(providers) or '—'} | {hook} |")
output = HERE / "bindings.md"
text = "\n".join(rows) + "\n"
if "--check" in sys.argv:
    if output.read_text(encoding="utf-8") != text:
        sys.exit("Review changes and regenerate bindings.md with bindings.py")
else:
    output.write_text(text, encoding="utf-8")
