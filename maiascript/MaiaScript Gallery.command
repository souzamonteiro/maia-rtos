#!/bin/sh
set -eu
cd "$(dirname "$0")"
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
if ! python3 -c 'import tkinter' 2>/dev/null; then
    echo "This launcher needs Python 3 with Tk support. See desktop/README.md."
    exit 1
fi
exec make -j4 desktop
