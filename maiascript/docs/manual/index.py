"""Collect single-line library signatures for the source index."""
from pathlib import Path
import re
import sys

here = Path(__file__).resolve().parent
lib = here.parents[1] / 'lib'
output = here / 'library-index.md'
lines = ['# Library signature index', '',
         'Use this appendix to look up spellings, parameters and return types. '
         'It lists single-line definitions by source file, including helpers. '
         'Class members are indented under their class. A line beginning with extern '
         'requires a matching runtime service. Forwarding files are omitted. '
         'Consult the application guide for availability and simulated services. '
         'Overloads in this index reflect source declarations only.', '']
for path in sorted(lib.rglob('*.ms')):
    entries = []
    for line in path.read_text(encoding='utf-8').splitlines():
        string = line.strip()
        if string.startswith('extern '):
            entries.append(string)
        elif re.match(r'^(class|namespace|struct) \w+ *\{', string):
            entries.append(line.split('{')[0].rstrip())
        elif re.match(r'^(?:Result<[^>]+>|[\w.*]+) \w+\([^()]*\) *(?:const *)?\{', string):
            entries.append(line.split('{')[0].rstrip())
        elif re.match(r'^const i32 \w+ = ', string):
            entries.append(line.split(';')[0])
    if entries:
        lines.extend(['## lib/' + path.relative_to(lib).as_posix(), '', '```text',
                      *entries, '```', ''])
text = '\n'.join(lines)
if '--check' in sys.argv:
    if output.read_text(encoding='utf-8') != text:
        sys.exit('Library signatures changed. Review python3 docs/manual/index.py output.')
else:
    output.write_text(text, encoding='utf-8')
