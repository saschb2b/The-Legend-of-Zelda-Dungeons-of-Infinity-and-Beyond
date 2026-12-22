import hashlib
import io
import json
import re
import tempfile
import unittest
from contextlib import redirect_stderr
from pathlib import Path
from unittest.mock import patch
from zipfile import ZipFile

import install
import portable
from platforms import desktop
from platforms.android.build import main as build_android, version_code
from tests.host.test_install import binary_patch


def digest(data):
    return hashlib.sha256(data).hexdigest()


class PortableTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.zip = self.root / 'original game.zip'
        self.out = self.root / 'export'
        game = io.BytesIO()
        with ZipFile(game, 'w') as inner:
            for name in sorted(install.GAME_FILES):
                inner.writestr('assets/' + name, b'ABC')
            inner.writestr('lib/arm64-v8a/libyoyo.so', b'never copy this')
        with ZipFile(self.zip, 'w') as outer:
            outer.writestr('zeldadoi/zeldadoi.port', game.getvalue())
            outer.writestr('zeldadoi/license/notice.txt', b'notice')
        delta = binary_patch([(3, 0, 0)], b'\1\1\1', b'', 3)
        self.manifest = dict(upstream_sha256=digest(self.zip.read_bytes()), version='1.0.0',
                             original_game_sha256=digest(b'ABC'), patched_game_sha256=digest(b'BCD'),
                             patched_game_size=3, patch_sha256=digest(delta))
        (self.root / 'patches').mkdir()
        (self.root / 'patches/game.droid.bsdiff').write_bytes(delta)
        self.save_manifest()
        self.enterContext(patch.object(portable, 'PAYLOAD', self.root))

    def save_manifest(self):
        (self.root / 'manifest.json').write_text(json.dumps(self.manifest))

    @patch('portable.gmrunner.adapt', return_value=b'converted')
    def test_target_layouts_and_runtime_separation(self, adapt):
        for target, path in [('android', 'gmrunner/Beyond'), ('switch', 'switch/gmrunner/games/Beyond'),
                             ('desktop', 'Beyond'), ('ios', 'Beyond'), ('web', 'Beyond'),
                             ('ps4', 'games/beyond'), ('ps5', 'games/beyond')]:
            with self.subTest(target=target):
                out = self.out / target
                portable.export(target, out, self.zip)
                game = out / path
                self.assertEqual((game / 'data/data_d').read_bytes(), b'ABC')
                self.assertEqual((game / 'license/notice.txt').read_bytes(), b'notice')
                self.assertFalse(list(out.rglob('*.so')))
                if target.startswith('ps'):
                    self.assertEqual((game / 'game.win').read_bytes(), b'BCD')
                    self.assertIn('/app0/games/beyond/game.win', (out / 'boot.gml').read_text())
                else:
                    self.assertEqual((game / 'data.win').read_bytes(), b'converted')
                    config = (game / 'gmrunner.ini').read_bytes()
                    self.assertEqual(b'map_a = gp_face2' in config, target == 'switch')
        self.assertEqual(adapt.call_count, 5)
        adapt.assert_called_with(b'BCD')

    def test_every_checksum_precedes_publication(self):
        for field in ('upstream_sha256', 'patch_sha256', 'original_game_sha256', 'patched_game_sha256'):
            with self.subTest(field=field), patch.dict(self.manifest, {field: '0' * 64}):
                self.save_manifest()
                with self.assertRaisesRegex(ValueError, 'checksum mismatch'):
                    portable.export('ps4', self.out, self.zip)
                self.assertFalse(self.out.exists())
                self.assertFalse(list(self.root.glob('.beyond-*')))

    def test_does_not_replace_an_existing_export(self):
        self.out.mkdir()
        (self.out / 'Users').write_bytes(b'save')
        with self.assertRaises(FileExistsError):
            portable.export('desktop', self.out, self.zip)
        self.assertEqual((self.out / 'Users').read_bytes(), b'save')

    @patch('portable.gmrunner.adapt', return_value=b'converted')
    @patch('portable.subprocess.call', return_value=0)
    def test_play_reuses_data_and_preserves_saves_across_versions(self, call, adapt):
        runner = self.root / 'my runner'
        portable.play(self.out, self.zip, runner)
        save = self.out / 'savedata/Users'
        save.write_bytes(b'keep me')
        portable.play(self.out, None, runner)
        adapt.assert_called_once()
        self.manifest['version'] = '1.0.1'
        self.save_manifest()
        portable.play(self.out, self.zip, runner)
        self.assertEqual(adapt.call_count, 2)
        self.assertEqual(save.read_bytes(), b'keep me')
        self.assertEqual(len(list(self.out.glob('game-*'))), 2)
        self.assertEqual(call.call_args.args[0][-2:], ['--save-dir', save.parent.as_posix()])

    @patch('portable.gmrunner.adapt', return_value=b'converted')
    @patch('portable.subprocess.call', return_value=0)
    def test_first_launch_downloads_once_without_an_input(self, call, adapt):
        self.manifest['upstream_url'] = self.zip.as_uri()
        self.save_manifest()
        with patch('portable.download', wraps=portable.download) as download:
            portable.play(self.out, None, 'runner')
            portable.play(self.out, None, 'runner')
        download.assert_called_once()
        self.assertEqual(download.call_args.args[0], self.manifest['upstream_url'])
        self.assertEqual(download.call_args.args[2], self.manifest['upstream_sha256'])
        self.assertEqual(call.call_count, 2)
        adapt.assert_called_once()

    def test_bad_paths_fail_before_extraction(self):
        for name in ('../game', 'data/../../file', 'data/C:/file', 'data/a\\b', 'unrelated'):
            with self.subTest(name=name), ZipFile(io.BytesIO(), 'w') as game:
                game.writestr('assets/' + name, b'bad')
                with self.assertRaisesRegex(ValueError, 'Unexpected asset path'):
                    install.assets(game)

    @patch('portable.gmrunner.adapt', return_value=b'converted')
    def test_failed_runner_download_discards_staging_directory(self, _adapt):
        with patch('portable.urllib.request.urlopen', return_value=io.BytesIO(b'wrong')):
            with self.assertRaisesRegex(ValueError, 'checksum mismatch'):
                portable.export('switch', self.out, self.zip, with_runner=True)
        self.assertFalse(self.out.exists())
        self.assertFalse(list(self.root.glob('.beyond-*')))

    def test_vita_requires_external_armv7_and_copies_only_the_library(self):
        template = self.root / 'blank.apk'
        with self.assertRaisesRegex(ValueError, 'vita-template'):
            portable.export('vita', self.out, self.zip)
        library = 'lib/armeabi-v7a/libyoyo.so'
        for marker in (b'\x02', b'\x01'):
            lib = b'\x7fELF' + marker + b'\x01' + bytes(12) + b'\x28\x00'
            with ZipFile(template, 'w') as apk:
                apk.writestr(library, lib)
                apk.writestr('assets/other', b'unrelated')
            if marker == b'\x02':
                with self.assertRaisesRegex(ValueError, '32-bit ARM'):
                    portable.export('vita', self.out, self.zip, vita_template=template)
                continue
            portable.export('vita', self.out, self.zip, vita_template=template)
            with ZipFile(self.out / 'data/gms/Beyond/game.apk') as result:
                self.assertEqual(result.read(library), lib)
                self.assertEqual(result.read('assets/game.droid'), b'BCD')
                self.assertNotIn('assets/other', result.namelist())


class DistributionTests(unittest.TestCase):
    def test_android_release_preparation_rejects_mismatched_tags_and_signing_keys(self):
        cases = [
            (['--prepare-release', 'v2.1.1'], 'Release tag must match'),
            (['--prepare-release', 'v2.1.0', '--keystore', 'local.p12'], 'not allowed with argument'),
        ]
        for args, message in cases:
            errors = io.StringIO()
            with (
                self.subTest(args=args),
                patch('sys.argv', ['build', *args]),
                redirect_stderr(errors),
                patch.object(portable, 'payload', return_value=({'version': '2.1.0'}, b'')),
                patch.object(portable, 'archive') as archive,
            ):
                with self.assertRaises(SystemExit) as result:
                    build_android()
                self.assertEqual(result.exception.code, 2)
                self.assertIn(message, errors.getvalue())
                archive.assert_not_called()

    def test_launcher_contains_patch_and_both_entry_points(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / 'Beyond.zip'
            desktop.write_archive(path)
            with ZipFile(path) as archive:
                manifest = json.loads(archive.read('recomplauncher.json'))
                engine = {name for name in archive.namelist() if name.startswith('engine/')}
                self.assertEqual(set(archive.namelist()) - engine, set(desktop.FILES) | set(manifest['start']['program']))
                # The launcher can build the native player from its own copy of the source.
                self.assertLessEqual({'engine/CMakeLists.txt', 'engine/LICENSE', 'engine/BEYOND.md', 'engine/game/hd2d.c'}, engine)
                self.assertFalse(manifest.get('inputs'))
                self.assertEqual(manifest['start']['args'], ['--data-dir', '{data}'])
                self.assertIn('installer/patches/game.droid.bsdiff', archive.namelist())
                self.assertTrue(archive.getinfo('Beyond.sh').external_attr >> 16 & 0o111)
                self.assertFalse(any(name.endswith(('.win', '.so', '.droid', '.zip', '.exe', '.apk'))
                                     for name in archive.namelist()))

    def test_recompa_and_obtainium_use_the_game_apk(self):
        manifest = json.loads((desktop.ROOT / 'recompa.json').read_text())
        self.assertEqual(manifest['kind'], 'port')
        self.assertEqual(manifest['name'], 'Dungeons of Infinity and Beyond')
        self.assertNotIn('assets', manifest)
        self.assertRegex('doi-beyond-installer.apk', manifest['asset_pattern'])
        self.assertIsNone(re.search(manifest['asset_pattern'], 'doi-beyond-installer-debug.apk'))
        app = (desktop.ROOT / 'platforms/android/AndroidManifest.xml').read_text()
        self.assertIn(f'android:label="{manifest["name"]}"', app)
        self.assertIn('android:name=".GameActivity"', app)
        self.assertNotIn('EXTERNAL_STORAGE', app)
        source = (desktop.ROOT / 'platforms/android/Installer.java').read_text()
        self.assertNotIn('ACTION_OPEN_DOCUMENT', source)
        self.assertNotIn('ACTION_CREATE_DOCUMENT', source)
