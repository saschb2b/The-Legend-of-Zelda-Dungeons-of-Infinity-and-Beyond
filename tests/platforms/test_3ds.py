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


def installer(pack, icon, version, *, network=True, ssl=True):
    """Keep the offsets of the single-title CIA, with synthetic payloads and no game data."""
    app = bytearray(0xc00)
    for i, (name, data) in enumerate(((b'.code', b'program' + pack), (b'banner', b'CBMD'), (b'icon', icon), (b'logo', b'logo'))):
        struct.pack_into('<8sII', app, 0xa00 + i * 16, name, len(app) - 0xc00, len(data))
        struct.pack_into('32s', app, 0xc00 - (i + 1) * 32, hashlib.sha256(data).digest())
        app.extend(data + bytes(-len(data) % 512))
    title = PORT['TITLE_ID']
    struct.pack_into('<4sIQ', app, 0x100, b'NCCH', len(app) // 512, title)
    struct.pack_into('<Q', app, 0x118, title)
    struct.pack_into('<Q', app, 0x400, title)
    if network:
        struct.pack_into('<2Q', app, 0x240, 0x0004013000002e02, 0x0004013000002f02)
    struct.pack_into('<8s8s', app, 0x450, b'soc:U', b'ssl:C' if ssl else b'')
    struct.pack_into('<II', app, 0x1a0, 5, len(app) // 512 - 5)
    app[0x150:0x15a] = b'CTR-H-DOIB'
    head = bytearray(0x3900)
    struct.pack_into('<IHHIIIIQ', head, 0, 0x2020, 0, 0, 0xa00, 0x350, 0xb34, 0x3ac0, len(app))
    head[32] = 128
    for offset, field, number in ((0x2a40, 0x1dc, 0x1e6), (0x2dc0, 0x18c, 0x1dc)):
        struct.pack_into('>Q', head, offset + field, title)
        struct.pack_into('>H', head, offset + number, version)
    struct.pack_into('>H', head, 0x2dc0 + 0x1de, 1)
    struct.pack_into('>HHQ32s', head, 0x2dc0 + 0xb08, 0, 0, len(app), hashlib.sha256(app).digest())
    return head + app + bytes(0x400) + icon


class ThreeDSTests(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.path = Path(work.name) / PORT['ASSET']
        self.files = {PORT['PROGRAM']: sample(), 'README.txt': b'Install', 'LICENSE.txt': b'GPL-3.0'}
        self.additions = {name: b'example' for name in ('additions.txt', 'setup/scene.png', 'base/sprites.txt', 'levels/data/data_d', 'levels/data/data_r')}
        self.additions.update(dict.fromkeys(PORT['models'](), b'model'))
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

    def test_title_matches_launcher_including_pack_and_version(self):
        self.check()
        cia = self.path.with_name(PORT['CIA'])
        icon = sample()[-0x36c0:]
        pack = self.files[PORT['PACK']]
        good = installer(pack, icon, 0x0c00)
        cia.write_bytes(good)
        PORT['check_cia'](cia, self.path, VERSION)
        self.assertEqual(PORT['title_version']('3.3.1'), 0x0c31)
        self.assertEqual(PORT['title_version']('0.0.0'), 0)
        with self.assertRaises(ValueError):
            PORT['title_version']('3.3.16')
        for data in (good[:-4], good + b'extra', good.replace(b'program', b'damaged'), installer(b'other', icon, 0x0c00),
                     installer(pack, icon, 0x0c01), installer(pack, bytes(len(icon)), 0x0c00)):
            cia.write_bytes(data)
            with self.assertRaises(ValueError):
                PORT['check_cia'](cia, self.path, VERSION)

    def test_home_menu_needs_services_for_setup(self):
        cia = self.path.with_name(PORT['CIA'])
        for missing in ('network', 'ssl'):
            with self.subTest(missing=missing):
                cia.write_bytes(installer(self.files[PORT['PACK']], sample()[-0x36c0:], 0x0c00, **{missing: False}))
                with self.assertRaisesRegex(ValueError, 'network services'):
                    PORT['check_cia'](cia, self.path, VERSION)

    def test_rules_in_the_manifest_match_the_artifact(self):
        self.path.with_name('rules.txt').write_text('12345678\n')
        with self.assertRaisesRegex(ValueError, 'rules'):
            self.check()

    def test_title_needs_the_forest(self):
        del self.additions['setup/scene.png']
        self.files[PORT['PACK']] = archive(self.additions)
        self.sign()
        with self.assertRaisesRegex(ValueError, 'Missing'):
            self.check()

    def test_runtime_models(self):
        declared = {line[5:] for line in (ROOT / 'game/additions.txt').read_text(encoding='utf-8').splitlines() if line.startswith('file models/')}
        self.assertEqual(PORT['models'](), declared)
        for missing in ('models/temple/idol.glb', 'models/palette.json'):
            self.files[PORT['PACK']] = archive({name: data for name, data in self.additions.items() if name != missing})
            self.sign()
            with self.assertRaisesRegex(ValueError, 'Missing or repeated additions'):
                self.check()

    def test_no_player_data_or_unexpected_files(self):
        for extra in ('3ds/beyond/zeldadoi.zip', '3ds/beyond/zeldadoi.port', '3ds/beyond/savedata/Users', '../other'):
            self.files[extra] = b'wrong'
            with self.assertRaisesRegex(ValueError, 'Unexpected files'):
                self.check()
            del self.files[extra]
        for extra in ('data.win', 'sounds/Music_Level.ogg', '../pack', 'touch/controls.png', 'setup/controls.png', 'models/hero.glb', 'models/temple/hero.glb'):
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
