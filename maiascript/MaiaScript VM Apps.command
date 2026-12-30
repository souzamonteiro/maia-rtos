#!/bin/sh
set -eu
cd "$(dirname "$0")"
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
while true; do
    printf '\nMaiaScript VM\n\n'
    printf '  1  Widget Gallery\n  2  Selectors\n  3  Meters\n  4  Keys\n'
    printf '  5  Notes\n  6  Scientific Calculator\n  7  Alarm\n  0  Exit\n\n'
    printf 'Choose an application [0-7] '
    read -r choice || exit 0
    case "$choice" in
        0) exit 0 ;;
        1) app=gallery ;;
        2) app=selectors ;;
        3) app=meters ;;
        4) app=keys ;;
        5) app=notes ;;
        6) app=scicalc ;;
        7) app=alarm ;;
        *) continue ;;
    esac
    make "vm-$app" || printf 'Unable to run %s. See the error above.\n' "$app"
done
