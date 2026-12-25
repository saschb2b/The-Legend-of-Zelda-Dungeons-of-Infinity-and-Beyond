#!/usr/bin/env python3
"""Draws the icons of the packages from the sign of the game, with Chrome.

  python3 platforms/icons.py web/key.svg

Android draws the sign by itself (platforms/apk/res/drawable/sign.xml), so whoever changes it has to change that file, too.
"""
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
BACK = 'background:radial-gradient(circle at 50% 42%,#1d4a63,#07131c 72%)'
SIZES = (16, 24, 32, 48, 64, 128, 256)
MAC = f'clip-path:inset(9.8% round 18%);{BACK}'  # a plate with a border around it, like the icons of other Mac apps
MAC_SIZES = {b'ic11': 32, b'ic12': 64, b'ic07': 128, b'ic13': 256, b'ic08': 256, b'ic14': 512, b'ic09': 512, b'ic10': 1024}


def draw(sign, size, high, style='', kind='png'):
    """A square picture with the sign in its middle, so many hundredths as high as the picture."""
    with tempfile.TemporaryDirectory() as folder:
        page, picture = Path(folder) / 'page.html', Path(folder) / f'picture.{kind}'
        page.write_text(f'<body style="margin:0"><div style="height:100vh;display:grid;place-items:center;{style}">'
                        f'<img src="{sign.as_uri()}" style="height:{high}vh"></div>')
        subprocess.run(['google-chrome', '--headless=new', '--no-first-run', f'--user-data-dir={folder}/profile', '--hide-scrollbars',
                        '--default-background-color=00000000', '--force-device-scale-factor=1', f'--window-size={size},{size}',
                        f'--screenshot={picture}', page.as_uri()], check=True, capture_output=True)
        return picture.read_bytes()


def main():
    sign = Path(sys.argv[1]).resolve()
    for size in (192, 512):
        (HERE / f'browser/icon-{size}.png').write_bytes(draw(sign, size, 60, BACK))
    (HERE / 'switch/icon.jpg').write_bytes(draw(sign, 256, 60, BACK, 'jpg'))
    pictures = [draw(sign, size, 100) for size in SIZES]
    at = 6 + 16 * len(SIZES)
    entries = []
    for size, picture in zip(SIZES, pictures):
        entries.append(struct.pack('<4B2H2I', size % 256, size % 256, 0, 0, 1, 32, len(picture), at))
        at += len(picture)
    (HERE / 'windows/beyond.ico').write_bytes(struct.pack('<3H', 0, 1, len(SIZES)) + b''.join(entries + pictures))
    (HERE / 'linux/beyond.png').write_bytes(pictures[-1])
    drawn = {size: draw(sign, size, 52, MAC) for size in set(MAC_SIZES.values())}
    parts = b''.join(kind + struct.pack('>I', 8 + len(drawn[size])) + drawn[size] for kind, size in MAC_SIZES.items())
    (HERE / 'macos/beyond.icns').write_bytes(b'icns' + struct.pack('>I', 8 + len(parts)) + parts)


if __name__ == '__main__':
    main()
