import io
import json
import struct
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from zipfile import ZipFile

import build
import install
from tests.host.test_install import make_payload, package


class InstallIntegrationTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.payload = self.root / 'payload'
        self.upstream = self.root / 'upstream.zip'
        self.upstream.write_bytes(package(b'original game'))
        self.manifest = make_payload(self.payload, b'original game', b'patched game', self.upstream.read_bytes())
        self.ports = self.root / 'ports'
        self.game = self.ports / install.GAME_DIR
        # A release before 2.3.0, with GameMaker's player.
        (self.game / 'savedata').mkdir(parents=True)
        (self.game / 'savedata/Users').write_bytes(b'precious save')
        (self.game / 'save-schema.txt').write_text('3\n')
        (self.game / 'gmloader.json').write_text('{"save_dir":"savedata"}')
        (self.game / 'gmloadernext.aarch64').write_bytes(b'old player')
        (self.game / 'lib/arm64-v8a').mkdir(parents=True)
        (self.game / 'lib/arm64-v8a/libm.so').write_bytes(b'old library')
        with ZipFile(self.game / 'zeldadoi.port', 'w') as port:
            port.writestr('assets/game.droid', b'existing game')
        (self.ports / install.LAUNCHER).write_text('existing launcher')
        self.addCleanup(patch.stopall)
        patch.object(install, 'ROOT', self.payload).start()
        patch.object(install.gmrunner, 'adapt', lambda game: b'adapted ' + game).start()
        patch.object(install, 'ensure_game_stopped').start()

    def run_install(self, refresh=True):
        (self.payload / 'manifest.json').write_text(json.dumps(self.manifest))
        with patch.object(install, 'refresh_artwork'):
            install.install(self.ports, self.upstream, refresh)

    def port(self):
        with ZipFile(self.game / 'zeldadoi.port') as port:
            return port.read('assets/game.droid')

    def assert_preserved(self):
        self.assertEqual((self.game / 'savedata/Users').read_bytes(), b'precious save')
        self.assertEqual(self.port(), b'existing game')
        self.assertEqual((self.game / 'gmloadernext.aarch64').read_bytes(), b'old player')
        self.assertEqual((self.ports / install.LAUNCHER).read_text(), 'existing launcher')
        self.assertFalse(list(self.ports.glob('.doi-install-*')))

    def test_install_and_reinstall_replace_the_player_and_preserve_saves(self):
        for _ in range(2):
            self.run_install()
            self.assertEqual({path.relative_to(self.game).as_posix() for path in self.game.rglob('*') if path.is_file()}, {
                install.PLAYER, 'savedata/Users', 'save-schema.txt', 'save-backups/before-own-player.zip',
                'license/GPL-3.0.txt', *install.PACKAGE_FILES,
                'game/data.win', 'game/gmrunner.ini', 'game/patch-version.txt',
                *(f'game/{name}' for name in install.GAME_FILES - {'game.droid'}),
                'README.md', 'gameinfo.xml', 'patch-version.txt', 'controller.py', 'updater.py', 'install.py', 'gmrunner.py'})
            self.assertEqual((self.game / 'game/data.win').read_bytes(), b'adapted patched game')
            self.assertEqual((self.game / 'game/audiogroup1.dat').read_bytes(), b'unchanged audiogroup1.dat')
            self.assertEqual((self.game / 'savedata/Users').read_bytes(), b'precious save')
            for name in ('patch-version.txt', 'game/patch-version.txt'):
                self.assertEqual((self.game / name).read_text(), '1.6.0\n')
            for program in (self.game / install.PLAYER, self.game / 'tools/splash', self.ports / install.LAUNCHER):
                self.assertTrue(program.stat().st_mode & 0o111)
            with ZipFile(self.game / 'save-backups/before-own-player.zip') as archive:
                self.assertEqual(archive.read('Users'), b'precious save')

    def test_an_update_run_by_an_old_release_gets_the_files_it_checks(self):
        self.run_install(refresh=False)
        self.assertEqual(self.port(), b'patched game')
        self.assertEqual(json.loads((self.game / 'gmloader.json').read_text()), {'save_dir': 'savedata'})
        self.assertFalse((self.game / 'gmloadernext.aarch64').exists())
        self.assertFalse((self.game / 'lib').exists())
        # The launcher removes them. Later updates come from the new release and need neither.
        (self.game / 'zeldadoi.port').unlink()
        (self.game / 'gmloader.json').unlink()
        self.run_install(refresh=False)
        self.assertFalse((self.game / 'zeldadoi.port').exists())

    def test_inventory_migration_backup_survives_reinstallation(self):
        (self.game / 'save-schema.txt').unlink()
        self.manifest['save_schema'] = 2
        self.run_install()
        backup = self.game / 'save-backups/before-inventory-v1.zip'
        original_backup = backup.read_bytes()
        with ZipFile(backup) as archive:
            self.assertEqual(archive.read('Users'), b'precious save')
        (self.game / 'savedata/Users').write_bytes(b'new schema save')
        self.run_install()
        self.assertEqual(backup.read_bytes(), original_backup)
        self.assertEqual((self.game / 'savedata/Users').read_bytes(), b'new schema save')
        self.assertEqual((self.game / 'save-schema.txt').read_text(), '2\n')

    def test_every_checksum_failure_keeps_the_existing_install(self):
        for field in ('patch_sha256', 'player_sha256', 'upstream_sha256', 'original_game_sha256', 'patched_game_sha256'):
            with self.subTest(field=field):
                digest = self.manifest[field]
                self.manifest[field] = '0' * 64
                with self.assertRaisesRegex(ValueError, 'checksum mismatch'):
                    self.run_install()
                self.assert_preserved()
                self.manifest[field] = digest

    def test_content_upgrade_backs_up_schema_two_saves_once(self):
        (self.game / 'save-schema.txt').write_text('2\n')
        self.run_install()
        backup = self.game / 'save-backups/before-content-v3.zip'
        snapshot = backup.read_bytes()
        with ZipFile(backup) as archive:
            self.assertEqual(archive.read('Users'), b'precious save')
        (self.game / 'savedata/Users').write_bytes(b'Topaz and challenge settings')
        self.run_install()
        self.assertEqual(backup.read_bytes(), snapshot)
        self.assertEqual((self.game / 'savedata/Users').read_bytes(), b'Topaz and challenge settings')
        self.assertEqual((self.game / 'save-schema.txt').read_text(), '3\n')

    def test_running_game_blocks_the_install(self):
        install.ensure_game_stopped.side_effect = RuntimeError('Close the game')
        with self.assertRaisesRegex(RuntimeError, 'Close the game'):
            self.run_install()
        self.assert_preserved()


class HandheldPlayerTests(unittest.TestCase):
    def program(self, libraries, glibc, machine=183):
        """The parts of an ELF program that the check reads: one loaded segment with its dynamic section."""
        names = b'\0' + b'\0'.join(name.encode() for name in libraries) + f'\0GLIBC_2.17\0GLIBC_2.{glibc}\0'.encode()
        start, table = 176, 176 + len(names)
        dynamic = b''.join(struct.pack('<qQ', 1, names.index(name.encode())) for name in libraries)
        dynamic += struct.pack('<qQ', 5, 0x400000 + start) + bytes(16)
        header = b'\x7fELF\x02\x01' + bytes(12) + struct.pack('<HI', machine, 1) + struct.pack('<2Q', 0, 64)
        header = header[:32] + struct.pack('<Q', 64) + bytes(14) + struct.pack('<2H', 56, 2)
        header = header.ljust(64, b'\0')
        size = table + len(dynamic)
        header += struct.pack('<2I6Q', 1, 5, 0, 0x400000, 0, size, size, 4096)
        header += struct.pack('<2I6Q', 2, 6, table, 0x400000 + table, 0, len(dynamic), len(dynamic), 8)
        return header + names + dynamic

    def test_only_programs_every_handheld_can_start_pass(self):
        from platforms.portmaster.build import verify
        good = self.program(['libc.so.6', 'libSDL2-2.0.so.0'], 27)
        self.assertEqual(verify(good), good)
        for program, reason in ((self.program(['libc.so.6'], 27, machine=62), 'arm64'), (b'#!/bin/sh', 'arm64'),
                                (self.program(['libc.so.6', 'libavcodec.so.58'], 27), 'libavcodec'),
                                (self.program(['libc.so.6'], 34), 'glibc 2.34')):
            with self.subTest(reason=reason), self.assertRaisesRegex(ValueError, reason):
                verify(program)


class BuildTests(unittest.TestCase):
    def test_runner_rejects_a_function_table_without_locals(self):
        def game(payload):
            chunk = b'FUNC' + struct.pack('<I', len(payload)) + payload
            return b'FORM' + struct.pack('<I', len(chunk)) + chunk
        functions = struct.pack('<I', 3) + bytes(3 * 12)
        with self.assertRaisesRegex(ValueError, 'locals table is missing'):
            build.verify_runner_format(game(functions))
        build.verify_runner_format(game(functions + struct.pack('<I', 0)))
        with self.assertRaisesRegex(ValueError, 'truncated'):
            build.verify_runner_format(game(functions + struct.pack('<I', 1)))

    def test_compiler_zero_exit_without_completion_marker_fails(self):
        with tempfile.TemporaryDirectory() as temporary, patch.object(build, 'BUILD', Path(temporary)):
            tool = Path(temporary) / 'fake-compiler'
            tool.write_text('#!/bin/sh\necho "Script exception"\nexit 0\n')
            tool.chmod(0o755)
            with self.assertRaisesRegex(RuntimeError, 'Compiler failed'):
                build.run_umt(tool, Path('fixture'), 'apply.csx', sentinel='compiled')

    def test_cached_download_is_verified(self):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / 'cached.zip'
            path.write_bytes(b'corrupt cache')
            with patch('urllib.request.urlopen') as network:
                with self.assertRaisesRegex(ValueError, 'checksum mismatch'):
                    build.download('https://example.invalid/archive', path, '0' * 64)
                network.assert_not_called()

    def test_failed_download_leaves_no_cache_entry(self):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / 'cached.zip'
            with patch('urllib.request.urlopen', return_value=io.BytesIO(b'bad download')):
                with self.assertRaisesRegex(ValueError, 'checksum mismatch'):
                    build.download('https://example.invalid/archive', path, '0' * 64)
            self.assertFalse(path.exists())
            self.assertFalse(path.with_suffix('.download').exists())


class ReleaseTests(unittest.TestCase):
    def test_archive_contains_only_the_patch_installer_allowlist(self):
        import package_release
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            for name in (*package_release.PAYLOAD_FILES, package_release.INSTALLER_LAUNCHER):
                path = package_release.source(root, name)
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(name)
            (root / 'game.droid').write_bytes(b'game must not ship')
            (root / 'runtime-tests.droid').write_bytes(b'test build must not ship')
            first, second = root / 'a.zip', root / 'b.zip'
            package_release.write_archive(root, first)
            package_release.write_archive(root, second)
            self.assertEqual(first.read_bytes(), second.read_bytes())
            with ZipFile(first) as archive:
                self.assertEqual(set(archive.namelist()), {
                    package_release.INSTALLER_LAUNCHER,
                    *(package_release.PAYLOAD_DIR + '/' + name for name in package_release.PAYLOAD_FILES),
                })
                for program in (package_release.INSTALLER_LAUNCHER, package_release.PAYLOAD_DIR + '/beyond.aarch64'):
                    self.assertTrue(archive.getinfo(program).external_attr >> 16 & 0o111)
            with self.assertRaises(FileExistsError):
                package_release.write_archive(root, first)

    def test_instrumented_build_cannot_be_released(self):
        from package_release import validate_production
        for name in (b'oNovaTests', b'NovaTestInput', b'oNovaVillageTest', b'oNovaStage'):
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, 'Instrumented'):
                validate_production(b'FORM' + name + b'\0')
