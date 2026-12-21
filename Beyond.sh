#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
# Keep existing native installations and their saves. A fresh desktop needs only a browser.
if { [ "$#" = 0 ] || { [ "$#" = 2 ] && [ "$1" = --data-dir ]; }; } &&
   { ! command -v python3 >/dev/null || { ! command -v gmrunner >/dev/null && [ ! -x "$root/.build/gmrunner/gmrunner" ]; }; }; then
    url='https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/?play'
    if [ "$(uname -s)" = Darwin ]; then exec open "$url"; fi
    exec xdg-open "$url"
fi
exec python3 "$root/portable.py" play "$@"
