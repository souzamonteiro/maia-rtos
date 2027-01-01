"""Extract the manual listings and check them with the checkout's compiler."""
import argparse
from pathlib import Path
import re
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
OUT = ROOT / 'build-ui/manual/examples'
EXAMPLE = re.compile(r'<!-- (run|reject|module) (\w+)(?: (\d+))? -->\n```cpp\n(.*?)\n```', re.S)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', type=Path, default=ROOT / 'build-ui/maiasc')
    parser.add_argument('--vm-library', type=Path, help='Static desktop VM library for GUI event checks')
    args = parser.parse_args()
    OUT.mkdir(parents=True, exist_ok=True)
    names = set()
    failed = []
    for path in sorted(HERE.glob('[0-9]*.md')):
        text = path.read_text(encoding='utf-8')
        cases = EXAMPLE.findall(text)
        if not cases or len(cases) != text.count('```cpp'):
            raise SystemExit(f'Unmarked or missing example in {path}')
        for mode, name, expected, code in cases:
            if name in names or (mode == 'run') != bool(expected):
                raise SystemExit(f'Invalid listing metadata for {name}')
            names.add(name)
            src = OUT / (name + '.ms')
            src.write_text(code + '\n', encoding='utf-8')
            obj = src.with_suffix('.mobj')
            cmd = [args.compiler.resolve(), src, '-I', 'lib']
            if mode == 'module':
                obj.unlink(missing_ok=True)
                cmd += ['-c', '-o', obj]
            elif mode == 'run':
                cmd += ['--run']
            result = subprocess.run(cmd, cwd=ROOT, text=True, capture_output=True, timeout=15)
            if mode == 'run':
                ok = (result.returncode == int(expected) and
                      result.stdout.strip().splitlines()[-1:] == [expected])
            elif mode == 'reject':
                ok = result.returncode != 0 and 'Error parsing' in result.stderr
            else:
                ok = (result.returncode == 0 and obj.is_file() and
                      obj.read_bytes().startswith(b'\x7fELF\x01\x01'))
            print('PASS' if ok else 'FAIL', name, mode, expected)
            if not ok:
                failed.append(name)
                print((result.stdout + result.stderr)[:500])
    if failed or not names:
        raise SystemExit(f'Check manual examples: {failed}')
    if args.vm_library:
        exe = OUT / 'events'
        subprocess.run(['c++', '-std=c++17', '-Idesktop', '-Idesktop/native',
                        HERE / 'events.cpp', args.vm_library.resolve(), '-o', exe],
                       cwd=ROOT, check=True)
        with tempfile.TemporaryDirectory() as settings:
            subprocess.run([exe, settings], cwd=OUT, check=True, timeout=15)
    print(f'{len(names)} examples checked')


if __name__ == '__main__':
    main()
