"""Build the offline book from Markdown using Pandoc and a Chromium browser."""
from pathlib import Path
import argparse
import shutil
import subprocess
import tempfile

here = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--html-only', action='store_true')
parser.add_argument('--browser', default=shutil.which('chromium') or shutil.which('google-chrome')
                    or '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome')
args = parser.parse_args()
out = here.parents[1] / 'build-ui/manual'
out.mkdir(parents=True, exist_ok=True)
html = out / 'MaiaScript-Native.html'
subprocess.run(['pandoc', '--from=markdown-smart', '--to=html5', '--standalone',
                '--toc', '--toc-depth=2', '--syntax-highlighting=none', '--number-sections',
                '-M', 'title=MaiaScript Native', '-M', 'lang=en',
                '-M', 'subtitle=Programming guide · Language reference · Application development',
                '-M', 'date=MaiaRTOS edition • 31 December 2026 • RV32',
                '--css=book.css', '--embed-resources', '-o', html,
                '01-programming.md', '02-language.md', '03-applications.md',
                'library-index.md'], cwd=here, check=True)
print(html)
if not args.html_only:
    with tempfile.TemporaryDirectory() as profile:
        pdf = html.with_suffix('.pdf')
        subprocess.run([args.browser, '--headless', '--disable-background-networking',
                        '--no-first-run', '--no-default-browser-check', '--disable-extensions',
                        '--user-data-dir=' + profile, '--no-pdf-header-footer',
                        '--print-to-pdf=' + str(pdf), html.as_uri()], check=True, timeout=90)
        print(pdf)
