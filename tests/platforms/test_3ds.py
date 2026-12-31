"""Check the SD layout with small synthetic headers. The real program is checked after linking in the package job."""

import hashlib
import io
import json
import runpy
import stat
import struct
import tempfile
import unittest
from pathlib import Path
from zipfile import ZipFile, ZipInfo

ROOT = Path(__file__).resolve().parents[2]
PORT = runpy.run_path(str(ROOT / 'platforms/3ds/release.py'))
VERSION = '3.0.0-beta.7'


def archive(files):
    stream = io.BytesIO()
    with ZipFile(stream, 'w') as package:
        for name, data in files.items():
            entry = ZipInfo(name)
            entry.external_attr = (stat.S_IFREG | 0o644) << 16
            package.writestr(entry, data)
    return stream.getvalue()


def sample():
    smdh = bytearray(0x36c0)
    smdh[:4] = b'SMDH'
    for pos, name in ((8, PORT['TITLE']), (136, 'New Nintendo 3DS - ' + VERSION), (392, 'Dungeons of Infinity')):
        smdh[pos:pos + len(name) * 2] = name.encode('utf-16-le')
    smdh[-1] = 1
    header = struct.pack('<4sHH9I', b'3DSX', 44, 8, 0, 0, 4, 4, 8, 4, 84, len(smdh), 0)
    return header + struct.pack('<6I', 1, 0, 0, 0, 0, 0) + bytes(16) + smdh


class ThreeDSTests(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.path = Path(work.name) / PORT['ASSET']
        self.files = {PORT['PROGRAM']: sample(), 'README.txt': b'Install', 'LICENSE.txt': b'GPL-3.0'}
        self.additions = {name: b'example' for name in ('additions.txt', 'base/sprites.txt', 'levels/data/data_d', 'levels/data/data_r')}
        self.files[PORT['PACK']] = archive(self.additions)
        self.sign()

    def sign(self):
        hashes = {name: hashlib.sha256(self.files[name]).hexdigest() for name in PORT['CONTENTS']}
        self.files[PORT['MANIFEST']] = json.dumps({'target': '3ds', 'version': VERSION, 'commit': 'a' * 40, 'rules': '01234567', 'sha256': hashes})

    def check(self, version=VERSION):
        self.path.write_bytes(archive(self.files))
        return PORT['check'](self.path, version)

    def test_exact_version_and_manifest(self):
        self.assertEqual(self.check()['rules'], '01234567')
        with self.assertRaises(ValueError):
            self.check('3.0.0')
        self.files['README.txt'] += b'changed'
        with self.assertRaisesRegex(ValueError, 'manifest'):
            self.check()

    def test_rules_in_the_manifest_match_the_artifact(self):
        self.path.with_name('rules.txt').write_text('12345678\n')
        with self.assertRaisesRegex(ValueError, 'rules'):
            self.check()

    def test_no_player_data_or_unexpected_files(self):
        for extra in ('3ds/beyond/zeldadoi.port', '3ds/beyond/savedata/Users', '../other'):
            self.files[extra] = b'wrong'
            with self.assertRaisesRegex(ValueError, 'Unexpected files'):
                self.check()
            del self.files[extra]
        for extra in ('data.win', 'sounds/Music_Level.ogg', '../pack', 'touch/controls.png', 'models/hero.glb'):
            self.files[PORT['PACK']] = archive({**self.additions, extra: b'wrong'})
            self.sign()
            with self.assertRaisesRegex(ValueError, 'Unexpected file in beyond.pack'):
                self.check()

    def test_reject_incomplete_or_wrong_executable_even_with_matching_hash(self):
        good = sample()
        for bad in (b'3DSX', good[:-16], good.replace(b'SMDH', b'0000'), good.replace(b'3DSX', b'ELF!'),
                    good.replace(VERSION.encode('utf-16-le'), b'?' * (2 * len(VERSION))), good[:44] + bytes(24) + good[68:]):
            self.files[PORT['PROGRAM']] = bad
            self.sign()
            with self.assertRaises(ValueError):
                self.check()


if __name__ == '__main__':
    unittest.main()
