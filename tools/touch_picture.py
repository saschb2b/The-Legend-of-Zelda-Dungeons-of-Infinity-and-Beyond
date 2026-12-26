#!/usr/bin/env python3
"""Draws game/touch/controls.png, the buttons for touch screens, with Chrome.

  python3 tools/touch_picture.py [PICTURE]

touch_picture.html says how they look, with the glyphs of game/buttons/. The picture has places of 256 pixels, eight in a row: A, B, X, Y, L, R,
SELECT and START, which say PAUSE and BAG, STATUS and the ring of the stick, the same ones pressed, then the cross in its nine directions, at last the stick's knob,
the same pressed, and the light that runs around on its ring. TouchControls (engine/system/touch_controls.h) counts on these places. The words are written in the system's font, which was Noto Sans.
"""
import base64
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def inside(match):
    """The glyph as a part of the page, because Chrome takes no masks from other files."""
    return f'url(data:image/png;base64,{base64.b64encode((ROOT / "game/buttons" / match[1]).read_bytes()).decode()})'


def main():
    picture = Path(sys.argv[1] if len(sys.argv) > 1 else ROOT / 'game/touch/controls.png').resolve()
    with tempfile.TemporaryDirectory() as folder:
        page = Path(folder, 'page.html')
        page.write_text(re.sub(r'url\((\w+\.png)\)', inside, Path(__file__).with_suffix('.html').read_text()))
        subprocess.run(['google-chrome', '--headless=new', '--no-first-run', f'--user-data-dir={folder}/profile', '--hide-scrollbars',
                        '--default-background-color=00000000', '--force-device-scale-factor=1', '--window-size=2048,1024',
                        f'--screenshot={picture}', page.as_uri()], check=True, capture_output=True)


if __name__ == '__main__':
    main()
