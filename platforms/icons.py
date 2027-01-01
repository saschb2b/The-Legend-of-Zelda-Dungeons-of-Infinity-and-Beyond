#!/usr/bin/env python3
"""Draws the icons of all packages from the sign of the game, with Chrome, and Android's own drawing of it.

  python3 platforms/icons.py

platforms/sign.svg is the sign, web/sign.svg the same for 32 pixels and less.
"""
import re
import struct
import subprocess
import tempfile
import xml.etree.ElementTree as ElementTree
from pathlib import Path

HERE = Path(__file__).resolve().parent
SIGN, SMALL = HERE / 'sign.svg', HERE.parent / 'web/sign.svg'
BACK = 'background:radial-gradient(circle at 50% 42%,#1d4a63,#07131c 72%)'
SIZES = (16, 24, 32, 48, 64, 128, 256)
MAC = f'clip-path:inset(9.8% round 18%);{BACK}'  # a plate with a border around it, like the icons of other Mac apps
MAC_SIZES = {b'ic11': 32, b'ic12': 64, b'ic07': 128, b'ic13': 256, b'ic08': 256, b'ic14': 512, b'ic09': 512, b'ic10': 1024}
# The sign in one colour: the wall, in it a gate, in it the next one
PLAIN = ('M3 60V7H11.5V15H19.5V7H28V15H36V7H44.5V15H52.5V7H61V60zM12 60V39C12 27.95 20.95 19 32 19S52 27.95 52 39V60z'
         'M17 60V39C17 30.72 23.72 24 32 24S47 30.72 47 39V60zM22 56V41C22 35.48 26.48 31 32 31S42 35.48 42 41V56z'
         'M27 53V43C27 40.24 29.24 38 32 38S37 40.24 37 43V53z')


def draw(size, high, style='', kind='png', width=None):
    """The sign in the middle, so many hundredths as high as the picture."""
    sign = SMALL if size * high <= 32 * 100 else SIGN
    with tempfile.TemporaryDirectory() as folder:
        page, picture = Path(folder) / 'page.html', Path(folder) / f'picture.{kind}'
        page.write_text(f'<body style="margin:0"><div style="height:100vh;display:grid;place-items:center;{style}">'
                        f'<img src="{sign.as_uri()}" style="height:{high}vh"></div>')
        subprocess.run(['google-chrome', '--headless=new', '--password-store=basic', '--no-first-run', f'--user-data-dir={folder}/profile', '--hide-scrollbars',
                        '--default-background-color=00000000', '--force-device-scale-factor=1', f'--window-size={width or size},{size}',
                        f'--screenshot={picture}', page.as_uri()], check=True, capture_output=True)
        return picture.read_bytes()


def android(paths, note):
    """A drawing for Android: 108 wide and high, of which a phone shows at least the circle of 66 in the middle."""
    return ('<?xml version="1.0" encoding="utf-8"?>\n'
            f'<!-- {note}. Written by platforms/icons.py -->\n'
            '<vector xmlns:android="http://schemas.android.com/apk/res/android" xmlns:aapt="http://schemas.android.com/aapt"\n'
            '    android:width="108dp" android:height="108dp" android:viewportWidth="108" android:viewportHeight="108">\n'
            '    <group android:translateX="28.4" android:translateY="27.2" android:scaleX="0.8" android:scaleY="0.8">\n'
            + ''.join(paths) + '    </group>\n</vector>\n')


def android_paths(sign):
    """The paths of the sign's SVG in Android's words."""
    name = '{http://www.w3.org/2000/svg}'
    root, colours, paths = ElementTree.parse(sign).getroot(), {}, []
    for kind, places in (('linear', ('x1', 'startX', 'x2', 'endX', 'y1', 'startY', 'y2', 'endY')), ('radial', ('cx', 'centerX', 'cy', 'centerY', 'r', 'gradientRadius'))):
        for colour in root.iter(f'{name}{kind}Gradient'):
            lines = [f'<gradient android:type="{kind}" ' + ' '.join(f'android:{there}="{colour.get(here)}"' for here, there in zip(places[::2], places[1::2])) + '>']
            for stop in colour:
                clear = round(255 * float(stop.get('stop-opacity', 1)))
                shade = stop.get('stop-color') if clear == 255 else f'#{clear:02x}{stop.get("stop-color")[1:]}'
                lines.append(f'    <item android:offset="{stop.get("offset")}" android:color="{shade}" />')
            colours[f'url(#{colour.get("id")})'] = lines + ['</gradient>']
    for path in root.iter(f'{name}path'):
        line, inside = f'        <path android:pathData="{path.get("d")}"', []
        for here, there in (('stroke-width', 'strokeWidth'), ('stroke-linejoin', 'strokeLineJoin'), ('stroke-opacity', 'strokeAlpha'), ('stroke', 'strokeColor'), ('fill', 'fillColor')):
            value = path.get(here)
            if value in colours:
                inside += [f'            <aapt:attr name="android:{there}">'] + [' ' * 16 + part for part in colours[value]] + ['            </aapt:attr>']
            elif value not in (None, 'none'):
                line += f' android:{there}="{re.sub("^[.]", "0.", value)}"'
        paths.append(line + (' />\n' if not inside else '>\n' + '\n'.join(inside) + '\n        </path>\n'))
    return paths


def main():
    (HERE / '3ds/banner.png').write_bytes(draw(128, 78, BACK, width=256))
    for size in (192, 512):
        (HERE / f'browser/icon-{size}.png').write_bytes(draw(size, 60, BACK))
    (HERE / 'switch/icon.jpg').write_bytes(draw(256, 64, BACK, 'jpg'))
    (HERE / 'ios/Assets.xcassets/AppIcon.appiconset/icon.png').write_bytes(draw(1024, 60, BACK))
    pictures = [draw(size, 100) for size in SIZES]
    at = 6 + 16 * len(SIZES)
    entries = []
    for size, picture in zip(SIZES, pictures):
        entries.append(struct.pack('<4B2H2I', size % 256, size % 256, 0, 0, 1, 32, len(picture), at))
        at += len(picture)
    (HERE / 'windows/beyond.ico').write_bytes(struct.pack('<3H', 0, 1, len(SIZES)) + b''.join(entries + pictures))
    (HERE / 'linux/beyond.png').write_bytes(pictures[-1])
    drawn = {size: draw(size, 54, MAC) for size in set(MAC_SIZES.values())}
    parts = b''.join(kind + struct.pack('>I', 8 + len(drawn[size])) + drawn[size] for kind, size in MAC_SIZES.items())
    (HERE / 'macos/beyond.icns').write_bytes(b'icns' + struct.pack('>I', 8 + len(parts)) + parts)
    phone = HERE / 'apk/res/drawable'
    (phone / 'sign.xml').write_text(android(android_paths(SIGN), 'The sign of the game'))
    (phone / 'sign_plain.xml').write_text(android([f'        <path android:pathData="{PLAIN}" android:fillType="evenOdd" android:fillColor="#ffffff" />\n'],
                                                  'The sign in one colour, for the icons that Android 13 and later draws in those of the wallpaper'))


if __name__ == '__main__':
    main()
