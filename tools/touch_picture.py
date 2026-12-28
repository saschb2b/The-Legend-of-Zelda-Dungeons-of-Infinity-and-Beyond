#!/usr/bin/env python3
"""Draws game/touch/controls.png, the buttons for touch screens, with Chrome, and writes down which letters lie in it (letters.txt beside it).

  python3 tools/touch_picture.py [PICTURE]

touch_picture.html says how they look, with the glyphs of game/buttons/. The picture has places of 256 pixels, eight in a row: A, B, X, Y, L, R,
SELECT and START, which say PAUSE and BAG, STATUS and the ring of the stick, the same ones pressed, then the cross in its nine directions, at last the stick's knob,
the same pressed, and the light that runs around on its ring. TouchControls (engine/system/touch_controls.h) counts on these places. What the three buttons say is a
text of each language. So the picture has room for a word there, and above and below the first row the letters with which the game writes it: capitals of the
system's font, which was Noto Sans. TouchLetters (engine/system/touch_letters.h) counts on their places.
"""
import base64
import html
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HEAD = '''# The letters in controls.png, 64 in a row: how wide each is in thousandths of its size, and which one comes closer behind it, or keeps away.
# tools/touch_picture.py makes this file and the picture
'''


def inside(match):
    """The glyph as a part of the page, because Chrome takes no masks from other files."""
    return f'url(data:image/png;base64,{base64.b64encode((ROOT / "game/buttons" / match[1]).read_bytes()).decode()})'


def main():
    picture = Path(sys.argv[1] if len(sys.argv) > 1 else ROOT / 'game/touch/controls.png').resolve()
    with tempfile.TemporaryDirectory() as folder:
        page = Path(folder, 'page.html')
        page.write_text(re.sub(r'url\((\w+\.png)\)', inside, Path(__file__).with_suffix('.html').read_text()))
        for result in (f'--screenshot={picture}', '--dump-dom'):
            said = subprocess.run(['google-chrome', '--headless=new', '--password-store=basic', '--no-first-run', f'--user-data-dir={folder}/profile', '--hide-scrollbars',
                                   '--default-background-color=00000000', '--force-device-scale-factor=1', '--window-size=2048,1024',
                                   result, page.as_uri()], check=True, capture_output=True, text=True).stdout
    letters = html.unescape(re.search('<pre[^>]*>(.*?)</pre>', said, re.DOTALL)[1])
    picture.with_name('letters.txt').write_text(HEAD + letters + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
