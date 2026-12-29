#!/usr/bin/env python3
"""Good files for the programs in this folder to begin with, because nobody guesses a picture or an archive.

seeds.py OUT    makes OUT/NAME/… for each program, from what lies in this checkout
"""
import base64
import io
import json
import random
import re
import struct
import sys
import zipfile
import zlib
from pathlib import Path

CHECKOUT = Path(__file__).resolve().parents[3]
ENGINE, GAME = CHECKOUT / 'engine', CHECKOUT / 'game'


class Seeds:
    def __init__(self, out):
        self.out = out
        self.dice = random.Random(5)

    def put(self, program, name, content):
        folder = self.out / program
        folder.mkdir(parents=True, exist_ok=True)
        (folder / re.sub('[ /]', '-', name)).write_bytes(content if isinstance(content, bytes) else content.encode('latin-1', 'replace'))

    def saves(self):
        """The files of players as they are, and what is packed in them."""
        for file in sorted((ENGINE / 'tests/players').rglob('*')):
            if not file.is_file() or file.name.startswith('.'):
                continue
            content, name = file.read_bytes(), f'{file.parent.name}-{file.name}'
            self.put('save', name, b'\0' + content)
            for number, found in enumerate(re.findall(rb'data="([^"]+)"', content)):
                try:
                    packed = base64.b64decode(found)
                    text = zlib.decompress(packed).rstrip(b'\0')
                except (ValueError, zlib.error):  # some of these files are broken on purpose
                    continue
                self.put('unzip', f'{name}-{number}', b'\1\x40' + packed[2:-4])
                self.put('json', f'{name}-{number}', b'\x20' + text)
        self.put('save', 'options', b'\1[Display]\r\nHD2D="0"\r\n# a remark\r\n\r\n[Audio]\r\nMusicVol=0.9\r\n')

    def home(self):
        for kind in range(8):
            body = b'Robin' if kind <= 2 else b'buttons' if kind == 6 else b''
            self.put('home', str(kind), struct.pack('<4sBB4BQ', b'BNDY', 4, kind, 2, 4, 8, 11, 42) + body)

    def texts(self):
        for name, text in {'numbers': '[0,-1,1.5,1e300,-2e-300,12345678901234567890]', 'texts': r'["a\u00e4\ud83d\ude00\n\"","\/"]',
                           'inside': '[[[[{"a":{"b":[null,true,false]}}]]]]', 'spaces': ' {\n "a" : 1 ,\t"a":2 }\r\n'}.items():
            self.put('json', name, b'\x05' + text.encode())
        file = {'name': 'Game.zip', 'state': 'uploaded', 'size': 1234, 'digest': 'sha256:' + 'a' * 64, 'browser_download_url': 'https://a.b/Game.zip'}
        self.put('releases', 'two', json.dumps([
            {'tag_name': 'v3.1.0', 'html_url': 'https://a.b/', 'body': '## Ten\n\n- A "quote"', 'assets': [file]},
            {'tag_name': 'v3.0.0-beta.2', 'prerelease': True, 'assets': [file]}]))
        self.put('notes', 'all', ('# One\n## Two\n### Three\n* point\n1. first\n[a link](https://a.b) ![picture](x.png)\n<details><summary>More</summary>\n'
                                  '<img src="x">\n`code` **bold** \u201cquote\u201d \u2013 \u00e4\n').encode())
        self.put('answer', 'led', 'HTTP/1.1 302 Found\r\nLocation: https://b/\r\n\r\nHTTP/2 206 \r\nContent-Range: bytes 5-9/10\r\ncontent-length: 5\r\n')
        self.put('answer', 'led away', 'HTTP/1.1 302 Found\r\nlocation: http://b/\r\n\r\nHTTP/1.1 200 OK\r\nContent-Length: 5\r\n')
        self.put('answer', 'address', 'http://localhost:80/x')
        self.put('options', 'some', '--saves\nx\n--screen\n320x240\n--input\n430:1:434,600:13:604\n--set\noPlayer.x=5@3\n--touch\n160:1:2:3:4\n--film\n1:2:3\n/game')
        self.put('options', 'more', '--fingers\n1:0.5:0.5:9\n--hdr\n203:1000\n--keys\n1:2:3\n--turn\n1,2,3\n--controller\nxbox\n--pixels\n2\n--seed\n1')

    def statistics(self):
        tests = (ENGINE / 'tests/app_statistics.cpp').read_text(encoding='utf-8')
        for number, found in enumerate(re.findall(r'R"\((.*?)\)"', tests, re.S)[:40]):
            self.put('statistics', f'test {number}', b'\0\x20{"cache":"abc.def","sessionId":1}' + found.encode())

    def packed(self):
        """Every kind of block: as it is, with the fixed table and with one of its own."""
        kinds = {'as it is': (0, b'hello world' * 20), 'fixed': (1, b'abc'), 'own': (9, b'the quick brown fox ' * 300), 'noise': (9, self.dice.randbytes(900)),
                 'zeros': (9, bytes(20000))}
        for name, (level, content) in kinds.items():
            packer = zlib.compressobj(level, zlib.DEFLATED, -15)
            self.put('unzip', name, b'\1\x40' + packer.compress(content) + packer.flush())
            self.put('unzip', name + ' to be packed', b'\0\0' + content)
        for name, method in (('stored', zipfile.ZIP_STORED), ('deflated', zipfile.ZIP_DEFLATED)):
            contents = io.BytesIO()
            with zipfile.ZipFile(contents, 'w', method) as archive:
                for path, text in {'folder/README.txt': b'Read this. ' * 30, 'folder/The game': self.dice.randbytes(300), 'folder/': b'', 'empty': b''}.items():
                    archive.writestr(path, text)
                archive.comment = b'a comment'
            self.put('archive', name, b'\x08' + contents.getvalue())

    def pictures(self):
        for file in sorted(GAME.rglob('*.png'), key=lambda file: file.stat().st_size)[:20]:
            self.put('picture', file.name, b'\0' + file.read_bytes())
        for kind in range(5):
            rows = bytes(self.dice.choice((0, 1, 2, 3, 4, 200)) for _ in range(600))
            self.put('picture', f'type {kind}', bytes([1, 7, 9, kind, 30]) + bytes(range(30)) + bytes([6, 1, 2, 3, 4, 5, 6, 1]) + rows)

    def models(self):
        """Both complete carvings and ordinary GLBs reach the shared reader."""
        for file in sorted((GAME / 'models').glob('*/*.glb')):
            self.put('models', file.name, b'\0' + file.read_bytes())
        self.put('models', 'repair', b'\1' + (GAME / 'models/everywhere/watcher.glb').read_bytes())

    def sounds(self):
        for file in sorted(GAME.rglob('*.ogg'), key=lambda file: file.stat().st_size)[:4]:
            self.put('sounds', file.name, b'\1' + file.read_bytes())
            self.put('sounds', file.name + ' mended', b'\2' + file.read_bytes()[:20000])
        two = struct.pack('<III', 2, 24, 36) + bytes(4) + struct.pack('<I4s', 4, b'abcd') + struct.pack('<I4s', 4, b'efgh')
        chunk = struct.pack('<4sI', b'AUDO', len(two)) + two
        self.put('sounds', 'group', b'\0' + struct.pack('<4sI', b'FORM', len(chunk)) + chunk)

    def devices(self):
        handhelds = ('# Nintendo layout\n0300000001,Pad,a:b0,b:b1,x:b2,y:b3,platform:Linux,\n'
                     '030000005e0400008e02000014010000,Xbox 360,a:b1,b:b0,platform:Windows,\n').encode()
        for name in ('Xbox 360 Controller', 'Steam Deck Controller 12345678', 'retrogame_joypad'):
            facts = bytes([1]) + struct.pack('<II', 0x45E, 0x28E) + bytes([0, 1, 2, 0, len(name)]) + name.encode() + bytes([20]) + b'a:b0,b:b1,x:b2,y:b3,,'
            self.put('controllers', name, facts + b'\x05RG35X' + b'0' * 32 + bytes([46, 0x42, 7]) + bytes(44) + handhelds)
        descriptor = bytes.fromhex('0600ff0901a101150026ff00750895400901810209019102c0')
        words = (len(descriptor) + 3) // 4
        self.put('devices', 'steam', bytes([words]) + descriptor.ljust(words * 4, b'\0') + b'DRIVER=hid-generic\nHID_ID=0003:000028DE:00001304\nHID_NAME=Valve\n'
                 b'HID_PHYS=usb-0000:00:14.0-1/input2\nHID_UNIQ=ABC\n')

    def kept(self):
        """What the program keeps for its next start."""
        self.put('shaders', 'some', bytes(range(200)))
        head = bytes([2, 3]) + b'abc' + bytes([2]) + b'xy' + bytes([1, 2, 0]) + b'a' + bytes([0]) + b'b'
        for number, value in enumerate(([9, 12], [6, 1], [7, 2, 2, 10, 11], [8, 0, 2, 10, 11], [3, 1, 2], [5] + [0] * 8)):
            self.put('cache', f'value {number}', head + bytes(value))

    def original(self):
        """These two files are lists of changes, see game.cpp and additions.cpp."""
        for number in range(4):
            self.put('game', f'change {number}', bytes([0, number * 5, 40, number, 0, 0, 100, 1]))
            self.put('additions', f'change {number}', struct.pack('<I', number * 1000) + b'x')


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__.strip())
    seeds = Seeds(Path(sys.argv[1]))
    for make in (seeds.saves, seeds.texts, seeds.home, seeds.statistics, seeds.packed, seeds.pictures, seeds.models, seeds.sounds, seeds.devices, seeds.kept, seeds.original):
        make()


if __name__ == '__main__':
    main()
