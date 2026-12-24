"""The handheld package: installed by hand, and by the updater of version 2.2.4, as a device does it."""
import hashlib
import importlib.util
import io
import itertools
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from contextlib import ExitStack, contextmanager
from pathlib import Path
from unittest.mock import patch
from zipfile import ZipFile

from platforms import build

OLD_VERSION = Path(__file__).parent / 'version-2.2.4'
HANDHELD = build.HERE / 'handheld'
SAVE = b'three hearts and a lamp'


def zipped(files):
    data = io.BytesIO()
    with ZipFile(data, 'w') as archive:
        for name, content in files.items():
            archive.writestr(name, content)
    return data.getvalue()


def sha256(data):
    return hashlib.sha256(data).hexdigest()


ORIGINAL = zipped({'assets/game.droid': b'the original game'})
PORTMASTER = zipped({'zeldadoi/zeldadoi.port': ORIGINAL, 'zeldadoi/gmloadernext.aarch64': b'a player'})


def package(folder, version='2.3.0', program='#!/bin/sh\necho "started with $SDL_GAMECONTROLLERCONFIG"\n'):
    """The package of a release, with a program that only says that it runs."""
    (folder / 'program').write_text(program)
    small = {'upstream_url': build.PORTMASTER['upstream_url'], 'upstream_sha256': sha256(PORTMASTER)}
    with patch.object(build, 'PORTMASTER', small), patch.object(build, 'ORIGINAL_GAME', (sha256(b'the original game'), 17)), \
            patch('builtins.print'):
        return build.handheld(version, folder / 'program', folder)


class PowerLoss(BaseException):
    pass


@contextmanager
def power_loss(stop, *functions):
    """Ends what happens inside before the call number `stop` of these functions. What it gives is only true if that never came."""
    calls, whole = itertools.count(1), []

    def counted(function):
        def call(*args, **options):
            if next(calls) == stop:
                raise PowerLoss
            return function(*args, **options)
        return call

    with ExitStack() as patches:
        for owner, name in functions:
            patches.enter_context(patch.object(owner, name, counted(getattr(owner, name))))
        try:
            yield whole
            whole.append(True)
        except PowerLoss:
            pass


class Kept(tempfile.TemporaryDirectory):
    """Nobody clears away the folder of a program that ends with the power."""

    def __exit__(self, kind, *rest):
        if kind is PowerLoss:
            self._finalizer.detach()
        else:
            super().__exit__(kind, *rest)


class Device(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        self.ports = self.root / 'roms/ports'
        self.ports.mkdir(parents=True)
        self.game = self.ports / 'zeldadoi-beyond'
        self.launcher = self.ports / build.LAUNCHER
        self.package = package(self.root)
        control = self.root / 'data/PortMaster'
        control.mkdir(parents=True)
        (control / 'control.txt').write_text(
            f'directory="{str(self.root / "roms")[1:]}"\nCFW_NAME=Test\nESUDO=\nGPTOKEYB="true"\nget_controls() {{ sdl_controllerconfig="$CONTROLLER"; }}\n'
            'pm_platform_helper() { :; }\npm_finish() { echo finished; }\npm_message() { echo "message: $1"; }\npm_message_end() { :; }\n'
            'pm_show_error() { echo "error: $1"; }\n')

    def start(self, script, controller='number,name,a:b0,b:b1,x:b2,platform:Linux,'):
        result = subprocess.run(['bash', str(script)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=60,
                                env={**os.environ, 'XDG_DATA_HOME': str(self.root / 'data'), 'CONTROLLER': controller})
        return result.stdout

    def copy_installer(self):
        with ZipFile(self.package) as archive:
            archive.extractall(self.ports)

    def install(self, *options):
        return subprocess.run([sys.executable, str(self.ports / 'zeldadoi-beyond-installer/install.py'), '--ports-dir', str(self.ports),
                               '--no-refresh', *options], capture_output=True, text=True, timeout=60)

    def old_version(self, game=None):
        """What version 2.2.4 leaves on a device."""
        game = game or self.game
        for name, content in {
                'gmloadernext.aarch64': b'#!/bin/sh\necho the old version started\n', 'gmloader.json': b'{"save_dir":"savedata"}', 'patch-version.txt': b'2.2.4\n',
                'save-schema.txt': b'3\n', 'lib/arm64-v8a/libm.so': b'a library', 'tools/splash': b'#!/bin/sh\n', 'log.txt': b'text',
                'zeldadoi.port': zipped({'assets/game.droid': b'the changed game'}), 'savedata/Users': SAVE, 'savedata/options.ini': b'[Audio]',
                'save-backups/before-content-v3.zip': b'older saves'}.items():
            (game / name).parent.mkdir(parents=True, exist_ok=True)
            (game / name).write_bytes(content)
        for name in ('updater.py', 'install.py', 'controller.py'):
            shutil.copy(OLD_VERSION / name, game)
        shutil.copy(OLD_VERSION / build.LAUNCHER, self.launcher)

    def assert_installed(self):
        self.assertEqual((self.game / 'savedata/Users').read_bytes() if (self.game / 'savedata/Users').exists() else SAVE, SAVE)
        self.assertEqual(self.launcher.read_bytes(), (HANDHELD / build.LAUNCHER).read_bytes())
        for name in ('gmloadernext.aarch64', 'lib', 'tools', 'updater.py', 'install.py', 'controller.py'):
            self.assertFalse((self.game / name).exists(), name)
        self.assertEqual({p.name for p in self.ports.iterdir()} - {'zeldadoi-beyond-installer', 'Install ' + build.LAUNCHER},
                         {'zeldadoi-beyond', build.LAUNCHER})


class InstallTests(Device):
    def test_the_package_installs_and_starts_the_game(self):
        self.copy_installer()
        output = self.start(self.ports / ('Install ' + build.LAUNCHER))
        self.assertIn('message: Installing', output)
        self.assertIn('started with number,name,a:b0,b:b1', output)
        self.assertTrue(output.endswith('finished\n'))
        self.assert_installed()
        self.assertEqual({p.name for p in self.game.iterdir()},
                         {'beyond.aarch64', 'cover.png', 'gameinfo.xml', 'README.md', 'LICENSE', 'savedata', 'save-schema.txt'})
        self.assertEqual((self.game / 'LICENSE').read_text(), build.licenses())
        self.assertIn('started', self.start(self.launcher))

    def test_a_handheld_with_letters_as_on_a_switch_swaps_a_and_b(self):
        self.copy_installer()
        self.install()
        output = self.start(self.launcher, '# Nintendo Layout\nnumber,name,a:b1,b:b0,x:b3,platform:Linux,')
        self.assertIn('number,name,b:b1,a:b0,x:b3', output)

    def test_it_takes_the_place_of_version_2_2_4(self):
        self.old_version()
        self.copy_installer()
        result = self.install()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assert_installed()
        self.assertFalse((self.game / 'zeldadoi.port').exists())  # it was changed, the program loads the original again
        self.assertFalse((self.game / 'gmloader.json').exists())
        self.assertEqual((self.game / 'save-backups/before-content-v3.zip').read_bytes(), b'older saves')
        with ZipFile(self.game / 'save-backups/before-2.3.0.zip') as backup:
            self.assertEqual(backup.read('Users'), SAVE)

    def test_a_second_time_keeps_the_original_and_the_first_backup(self):
        self.old_version()
        self.copy_installer()
        self.install()
        (self.game / 'zeldadoi.port').write_bytes(ORIGINAL)
        (self.game / 'savedata/Users').write_bytes(b'later')
        self.assertEqual(self.install().returncode, 0)
        self.assertEqual((self.game / 'zeldadoi.port').read_bytes(), ORIGINAL)
        self.assertEqual((self.game / 'savedata/Users').read_bytes(), b'later')
        with ZipFile(self.game / 'save-backups/before-2.3.0.zip') as backup:
            self.assertEqual(backup.read('Users'), SAVE)

    def test_the_4_3_edition_moves_with_its_saves(self):
        self.old_version(self.ports / 'zeldadoi-43')
        self.launcher.unlink()
        (self.ports / 'Zelda Dungeons of Infinity 4-3.sh').write_text('')
        self.copy_installer()
        result = self.install()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assert_installed()
        self.assertEqual((self.game / 'savedata/Users').read_bytes(), SAVE)

    def test_the_device_can_go_off_at_any_moment_of_the_installation(self):
        """Then the version that starts has all the saves, and installing again brings the new one."""
        self.copy_installer()
        spec = importlib.util.spec_from_file_location('new_install', self.ports / 'zeldadoi-beyond-installer/install.py')
        installer = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(installer)
        started = []
        for edition_43 in (False, True):
            for stop in itertools.count(1):
                shutil.rmtree(self.game, ignore_errors=True)
                self.old_version(self.ports / 'zeldadoi-43' if edition_43 else self.game)
                with power_loss(stop, (Path, 'replace'), (installer.os, 'sync'), (installer, 'remove')) as whole, patch.object(installer, 'say'), \
                        patch.object(installer.tempfile, 'TemporaryDirectory', Kept):
                    installer.install(self.ports, refresh=False)
                if whole:
                    break
                with self.subTest(step=stop, edition_43=edition_43):
                    saves = [path for path in self.ports.glob('zeldadoi-*/savedata/Users')]
                    self.assertEqual([path.read_bytes() for path in saves], [SAVE])
                    if not edition_43:
                        started.append(self.start(self.launcher).splitlines()[0].split(' with')[0])
                    self.assertEqual(self.install().returncode, 0)
                    self.assert_installed()
            self.assertGreater(stop, 20)
        self.assertEqual(list(dict.fromkeys(started)), ['the old version started', 'started'])
        self.assertEqual(started, sorted(started, reverse=True))  # and never the old one again

    def test_after_an_interrupted_update_of_the_old_version_the_installer_finds_the_saves(self):
        self.old_version()
        work = self.ports / '.zeldadoi-beyond-update'
        work.mkdir()
        shutil.copy(OLD_VERSION / 'updater.py', work / 'recovery.py')
        (work / 'transaction.json').write_text('{}')
        self.game.replace(work / 'previous')
        self.copy_installer()
        result = self.install()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('started with', self.start(self.launcher))
        self.assert_installed()
        self.assertEqual((self.game / 'savedata/Users').read_bytes(), SAVE)

    def test_two_editions_at_once_change_nothing(self):
        self.old_version(self.ports / 'zeldadoi-43')
        self.old_version()
        self.copy_installer()
        result = self.install()
        self.assertEqual(result.returncode, 1)
        self.assertIn('Both zeldadoi-43 and zeldadoi-beyond exist', result.stderr)
        self.assertTrue((self.game / 'gmloadernext.aarch64').exists())

    def test_a_damaged_copy_changes_nothing(self):
        self.old_version()
        before = {p: p.read_bytes() for p in self.game.rglob('*') if p.is_file()}
        self.copy_installer()
        (self.ports / 'zeldadoi-beyond-installer/beyond.aarch64').write_bytes(b'half')
        output = self.start(self.ports / ('Install ' + build.LAUNCHER))
        self.assertIn('error: Installation failed', output)
        self.assertIn('beyond.aarch64 is damaged', output)
        self.assertEqual({p: p.read_bytes() for p in self.game.rglob('*') if p.is_file()}, before)

    def test_the_installer_runs_with_python_3_7(self):
        import ast
        ast.parse((HANDHELD / 'install.py').read_text(), feature_version=(3, 7))


class UpdateFromOldVersionTests(Device):
    """Version 2.2.4 downloads the package, runs its install.py on a copy and then exchanges the folders."""

    def setUp(self):
        super().setUp()
        self.old_version()
        spec = importlib.util.spec_from_file_location('old_updater', self.game / 'updater.py')
        self.updater = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(self.updater)
        spec = importlib.util.spec_from_file_location('install', self.game / 'install.py')
        install = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(install)
        self.enterContext(patch.dict(sys.modules, install=install))
        self.enterContext(patch.object(self.updater.os, 'sync'))
        self.enterContext(patch.object(self.updater, 'fetch', self.fetch))
        data = self.package.read_bytes()
        self.worker = self.updater.Updater(self.game)
        self.worker.request_id = 'update'
        name = self.package.name
        self.worker.release = self.updater.select_release({
            'tag_name': 'v2.3.0', 'assets': [{'name': n, 'state': 'uploaded', 'size': s, 'digest': 'sha256:' + sha256(data),
                                              'browser_download_url': self.updater.DOWNLOAD + 'v2.3.0/' + n}
                                             for n, s in ((name, len(data)), (name + '.sha256', 100))]}, '2.2.4')

    def fetch(self, url, limit, progress=None):
        if url.endswith('.sha256'):
            return f'{sha256(self.package.read_bytes())}  {self.package.name}\n'.encode()
        data = PORTMASTER if url == build.PORTMASTER['upstream_url'] else self.package.read_bytes()
        self.assertLessEqual(len(data), limit)
        return data

    def request(self, action):
        self.updater.write_json(self.worker.request, {'id': 'update', 'action': action})

    def update(self):
        self.request('install')
        self.worker.prepare()
        self.request('restart')
        return self.worker.apply()

    def test_the_old_updater_installs_the_new_version(self):
        self.assertTrue(self.update())
        self.assertEqual((self.game / 'zeldadoi.port').read_bytes(), ORIGINAL)
        self.assertIn('started', self.start(self.launcher))
        self.assert_installed()
        for name in ('gmloader.json', 'patch-version.txt'):
            self.assertFalse((self.game / name).exists(), name)

    def test_the_device_can_go_off_at_any_moment_of_the_exchange(self):
        class PowerLoss(BaseException):
            pass

        for stop, version in enumerate(('old', 'old', 'old', 'old', 'new'), 1):
            with self.subTest(step=stop):
                shutil.rmtree(self.worker.work, ignore_errors=True)
                shutil.rmtree(self.game)
                self.old_version()
                self.request('install')
                self.worker.prepare()
                self.request('restart')
                steps, replace = 0, Path.replace

                def step():
                    nonlocal steps
                    steps += 1
                    if steps == stop:
                        raise PowerLoss

                def move(source, target):
                    if (self.worker.work / 'transaction.json').exists():
                        step()
                    return replace(source, target)

                with patch.object(Path, 'replace', move), patch.object(self.updater.os, 'sync', step), self.assertRaises(PowerLoss):
                    self.worker.apply()
                output = self.start(self.launcher)
                self.assertEqual((self.game / 'savedata/Users').read_bytes(), SAVE)
                if version == 'old':
                    self.assertIn('the old version started', output)
                    self.assertEqual((self.game / 'patch-version.txt').read_text(), '2.2.4\n')
                else:
                    self.assertIn('started with', output)
                    self.assert_installed()


class PackageTests(unittest.TestCase):
    def test_a_package_that_old_versions_would_refuse_is_an_error(self):
        with tempfile.TemporaryDirectory() as folder, self.assertRaisesRegex(SystemExit, '8 MiB'):
            package(Path(folder), program='#!' + os.urandom(8 << 20).hex())

    def test_the_same_files_give_the_same_package(self):
        with tempfile.TemporaryDirectory() as one, tempfile.TemporaryDirectory() as two:
            self.assertEqual(package(Path(one)).read_bytes(), package(Path(two)).read_bytes())


if __name__ == '__main__':
    unittest.main()
