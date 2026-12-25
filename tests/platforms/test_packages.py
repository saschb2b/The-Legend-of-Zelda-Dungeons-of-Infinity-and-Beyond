"""The files of a release: their names, what is in them, and what nobody could install."""
import hashlib
import json
import os
import plistlib
import re
import shutil
import stat
import subprocess
import tempfile
import unittest
import xml.etree.ElementTree as ET
from fnmatch import fnmatch
from pathlib import Path
from unittest.mock import patch
from zipfile import ZipFile

from platforms import build

MAC_PROGRAM = b'\xca\xfe\xba\xbe and more'  # for two processors
ANDROID = '{http://schemas.android.com/apk/res/android}'


class Case(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        self.enterContext(patch('builtins.print'))
        self.enterContext(patch.object(build, 'WORK', self.folder / 'work'))

    def make(self, make, content=b'\x7fELF', version='2.3.0'):
        (self.folder / 'program').write_bytes(content)
        return make(version, self.folder / 'program', self.folder / 'dist')

    def assert_checksum(self, package):
        digest = hashlib.sha256(package.read_bytes()).hexdigest()
        self.assertEqual(package.with_name(package.name + '.sha256').read_text(), f'{digest}  {package.name}\n')


class ComputerTests(Case):
    def test_windows_and_linux(self):
        for make, system, ending in ((build.windows, 'Windows', '.exe'), (build.linux, 'Linux', '')):
            with self.subTest(system):
                package = self.make(make)
                self.assertEqual(package.name, f'Dungeons-of-Infinity-and-Beyond-{system}.zip')
                self.assert_checksum(package)
                with ZipFile(package) as archive:
                    program = 'Dungeons of Infinity and Beyond' + ending
                    self.assertEqual(archive.namelist(), [program, 'LICENSE.txt', 'recomplauncher.json'])
                    self.assertTrue(archive.getinfo(program).external_attr >> 16 & stat.S_IXUSR)
                    self.assertEqual(archive.read('LICENSE.txt').decode(), build.licenses(system.lower()))
                    self.assertIn(program, json.loads(archive.read('recomplauncher.json'))['start']['program'])

    def test_the_app_for_macos(self):
        with patch.object(build, 'run') as run:
            package = self.make(build.macos, MAC_PROGRAM)
        self.assertEqual(package.name, 'Dungeons-of-Infinity-and-Beyond-macOS.zip')
        self.assert_checksum(package)
        self.assertEqual(run.call_args.args[:4], ('codesign', '--force', '--sign', '-'))
        inside = 'Dungeons of Infinity and Beyond.app/Contents/'
        with ZipFile(package) as archive:
            about = plistlib.loads(archive.read(inside + 'Info.plist'))
            program = archive.getinfo(f'{inside}MacOS/{about["CFBundleExecutable"]}')
            self.assertEqual(archive.read(program), MAC_PROGRAM)
            self.assertTrue(program.external_attr >> 16 & stat.S_IXUSR)
            self.assertIn(f'{inside}Resources/{about["CFBundleIconFile"]}.icns', archive.namelist())
            self.assertIn('How to open it.txt', archive.namelist())
            self.assertEqual(archive.read('LICENSE.txt').decode(), build.licenses())
            self.assertEqual((about['CFBundleShortVersionString'], about['CFBundleIdentifier']), ('2.3.0', 'io.github.saschb2b.beyond'))
            self.assertEqual(about['CFBundleVersion'], '2030099')

    def test_the_launcher_finds_what_each_package_has(self):
        settings = json.loads((build.HERE / 'recomplauncher.json').read_text())
        self.assertEqual(settings['start']['program'], [build.TITLE + ending for ending in ('.exe', '', '.app')])
        self.assertEqual(settings['start']['args'], ['--data', '{data}'])
        self.assertEqual(settings['saves'], ['{data}/savedata'])


class AndroidTests(Case):
    NAME = build.NAME + '-Android'

    def app(self, *, trial=False):
        app = self.folder / 'app'
        (app / 'assets').mkdir(parents=True, exist_ok=True)

        def container(target, out, *command):
            (out / 'app.apk').write_text(' '.join(str(word) for word in command))

        with patch.object(build, 'in_container', container):
            return build.android('3.0.0-beta.2', app, self.folder / 'dist', trial)

    def test_a_release_waits_for_its_signature(self):
        package = self.app()
        self.assertEqual(package.name, self.NAME + '-unsigned.apk')
        self.assertEqual(package.read_text(), 'sh /source/platforms/apk/make.sh 3.0.0-beta.2 3000002')
        self.assertEqual((self.folder / 'app/assets/licenses.txt').read_text(), build.licenses())

    def test_every_version_goes_over_the_ones_before(self):
        versions = ('3.0.0-beta.1', '3.0.0-beta.2', '3.0.0-beta.10', '3.0.0-rc.1', '3.0.0-rc.2', '3.0.0', '3.0.1-beta.1', '3.0.1', '3.1.0', '4.0.0')
        codes = [20204, *(build.one_number(version) for version in versions)]  # the first is that of 2.2.4
        self.assertEqual(codes, sorted(set(codes)))
        for version in ('3.100.0', '3.0.100', '3.0.0-beta.49', '3.0.0-rc.49'):  # as high as the ones after them
            with self.assertRaises(SystemExit):
                build.one_number(version)

    def test_the_app_takes_the_place_of_the_old_one(self):
        manifest = ET.parse(build.HERE / 'apk/AndroidManifest.xml').getroot()
        app = manifest.find('application')
        self.assertEqual(manifest.get('package'), 'io.github.saschb2b.beyond')
        icons = [entry.get(ANDROID + 'name') for entry in app if entry.find(".//category[@{%s}name='android.intent.category.LAUNCHER']" % ANDROID[1:-1])
                 is not None]
        self.assertEqual(icons, ['io.github.saschb2b.beyond.Installer'])  # the name that the icons on home screens have kept
        alias = app.find('activity-alias')
        self.assertEqual(alias.get(ANDROID + 'targetActivity'), app.find('activity').get(ANDROID + 'name'))

    def test_only_what_no_version_needs_any_more_is_cleared_away(self):
        pattern = json.loads(re.search(r'matches\((".*")\)', (build.HERE / 'apk/App.java').read_text())[1])
        gone = ['game-2.2.4-0123456789abcdef', 'game-1.10.0-fedcba9876543210', 'preparing', 'port.part']
        stay = ['Saves', 'savedata', 'port.zip', 'zeldadoi.port', 'zeldadoi.port.new', 'log.txt', 'log-before.txt', 'data_r.cache', 'game']
        self.assertEqual([name for name in gone + stay if re.fullmatch(pattern, name)], gone)

    def test_recompa_finds_the_app(self):
        # The one on GitHub also has to find version 2.2.4, as long as that is the latest release.
        for file, old in ((build.HERE / 'apk/recompa.json', []), (build.ROOT / 'recompa.json', ['doi-beyond-installer'])):
            pattern = json.loads(file.read_text())['asset_pattern']
            names = [self.NAME, self.NAME + '-unsigned', 'doi-beyond-installer', 'doi-beyond-installer-debug']
            self.assertEqual([name for name in names if re.search(pattern, name + '.apk')], [self.NAME, *old])

    def sign(self, digest, **keys):
        """What sign.sh does, with an apksigner that puts the key before the app and finds this certificate in it. Like the real one it
        puts another file beside the app if nobody forbids that."""
        tools = self.folder / 'tools'
        tools.mkdir(exist_ok=True)
        (tools / 'apksigner').write_text(
            '#!/bin/sh\n'
            f'[ "$1" = sign ] || {{ echo "Signer #1 certificate SHA-256 digest: {digest}"; exit; }}\n'
            'key=$3\ncase "$*" in *"--v4-signing-enabled false"*) ;; *) touch signed.apk.idsig ;; esac\n'
            'while [ $# -gt 1 ]; do [ "$1" = --out ] && out=$2; shift; done\ncat "$key" "$1" > "$out"\n')
        (tools / 'apksigner').chmod(0o755)
        out = self.folder / 'dist'
        out.mkdir(exist_ok=True)
        (out / f'{self.NAME}-unsigned.apk').write_text(' and the app')
        result = subprocess.run(['sh', build.HERE / 'apk/sign.sh', out], capture_output=True, text=True,
                                env={'PATH': f'{tools}:{os.environ["PATH"]}', **keys})
        return result, sorted(file.name for file in out.iterdir())

    def test_no_app_comes_out_with_another_key(self):
        keys = {'ANDROID_KEYSTORE_BASE64': 'dGhlIGtleQ==', 'ANDROID_KEYSTORE_PASSWORD': 'secret'}
        result, files = self.sign('d5034e6642940212ed20983ced76375bba506fb318b0fc98d343cefb00600909', **keys)
        self.assertEqual((result.returncode, files), (0, [self.NAME + '.apk', self.NAME + '.apk.sha256']), result.stderr)
        app = self.folder / f'dist/{self.NAME}.apk'
        self.assertEqual(app.read_text(), 'the key and the app')
        self.assert_checksum(app)
        shutil.rmtree(self.folder / 'dist')
        for digest, given in (('0' * 64, keys), ('0' * 64, {})):
            result, files = self.sign(digest, **given)
            self.assertEqual((result.returncode != 0, files), (True, [self.NAME + '-unsigned.apk']))


class BrowserTests(Case):
    def page(self, out):
        for name in ('beyond.js', 'beyond.wasm', 'beyond.pack'):
            (self.folder / name).write_text(name)
        return build.web('2.3.0', self.folder / 'beyond.js', self.folder / out)

    def test_an_installed_page_stays_the_same_app(self):
        page = self.page('dist')
        about = json.loads((page / 'app.webmanifest').read_text())
        self.assertEqual([about[name] for name in ('id', 'scope', 'start_url')], ['./', './', './?play'])  # as in version 2.2.4
        self.assertEqual(about['name'], build.TITLE)
        for icon in about['icons']:
            self.assertTrue((page / icon['src']).is_file())
        self.assertEqual((page / 'licenses.txt').read_text(), build.licenses('web'))

    def test_a_beta_is_another_app(self):
        self.page('dist')
        page = build.web_beta('3.0.0-beta.1', self.folder / 'beyond.js', self.folder / 'dist')
        self.assertEqual((page.name, json.loads((page / 'app.webmanifest').read_text())['short_name']), ('web-beta', 'Beyond Beta'))
        self.assertIn('data-saves="/doi-beyond-beta-saves"', (page / 'index.html').read_text())

    def test_everything_that_the_page_asks_for_is_kept_for_the_time_without_a_network(self):
        page = self.page('dist')
        kept = {name.split('?')[0] for name in json.loads(re.search('const files = (.+);', (page / 'offline.js').read_text())[1])}
        self.assertEqual(kept - {'./'}, {file.name for file in page.iterdir()} - {'index.html', 'offline.js'})
        self.assertNotIn('@@', ''.join((page / name).read_text() for name in ('index.html', 'page.css', 'page.js', 'offline.js', 'app.webmanifest')))

    def test_the_same_files_give_the_same_page(self):
        one, two = ({file.name: file.read_bytes() for file in self.page(out).iterdir()} for out in ('one', 'two'))
        self.assertEqual(one, two)


class UpdateTests(Case):
    def test_the_program_finds_the_next_version_of_itself(self):
        """What engine/app/updates.cpp looks for among the files of a release, and which program in that one takes its place."""
        asked = dict(re.findall(r'\{Way::k\w+, "(.+)", "(.*)"\}', (build.ROOT / 'engine/app/updates.cpp').read_text()))
        self.assertIn(f'{build.NAME}-Android.apk', asked)  # sign.sh makes it
        for make in (build.handheld, build.linux, build.macos, build.windows):
            with self.subTest(make.__name__), patch.object(build, 'run'):
                package = self.make(make, MAC_PROGRAM)
                program = next(program for name, program in asked.items() if fnmatch(package.name, name))
                with ZipFile(package) as archive:
                    self.assertTrue(not program or program in archive.namelist())


class LicenseTests(unittest.TestCase):
    ALL = ('GNU GENERAL PUBLIC LICENSE', 'by Justin Bohemier, used with his permission', 'SDL 2', 'Adrien Descamps', 'Sun Microsystems', 'stb_vorbis',
           'Input 7.0.1', 'JujuAdams/SNAP', 'Julian Adams', 'GMLscripts.com', 'Timothy Lottes', 'Kenney', 'SIL OPEN FONT LICENSE')

    def test_everybody_whose_work_is_in_a_package_is_named_there(self):
        fonts = re.findall(r'(?m)^Copyright \d.+', (build.ROOT / 'game/setup/LICENSE.txt').read_text())  # of the letters in game/
        self.assertEqual(len(fonts), 2)
        for system, more in {'': (), 'linux': ('Wayland',), 'web': ('Emscripten', 'musl'), 'windows': ('MinGW-w64',)}.items():
            with self.subTest(system):
                text = build.licenses(system)
                self.assertEqual([name for name in (*self.ALL, *fonts, *more) if name not in text], [])

    def test_no_other_works_are_in_the_game(self):
        """Whoever puts one there has to write it into platforms/licenses.txt, and then into this list."""
        found = {file.relative_to(build.ROOT).as_posix() for part in ('game', 'engine') for file in (build.ROOT / part).rglob('*')
                 if re.match('(licen[sc]e|copying|notice)', file.name, re.I)}
        self.assertEqual(found, {'game/buttons/LICENSE.txt', 'game/setup/LICENSE.txt'})
        self.assertEqual([file.name for file in (build.ROOT / 'engine/third_party').iterdir()], ['stb_vorbis.c'])


class CompileTests(Case):
    def test_an_old_folder_gives_the_program_of_an_empty_one(self):
        scripts = build.WORK / 'linux/scripts'
        scripts.mkdir(parents=True)
        for name in ('numbers.json', 'made.txt', 'scripts_00.cpp'):
            (scripts / name).touch()
        with patch.multiple(build, additions=lambda *_: None, in_container=lambda *_: None):
            build.compile('linux', '2.3.0')
        self.assertEqual([file.name for file in scripts.iterdir()], ['scripts_00.cpp'])


class PackTests(Case):
    def test_handhelds_get_no_touch_buttons(self):
        out = self.folder / 'out'
        out.mkdir()
        real = subprocess.run
        with patch.object(build.subprocess, 'run', lambda command, **options: real(command, stdout=subprocess.DEVNULL, **options)):
            names = {}
            for touch in (True, False):
                build.additions(out, touch)
                with ZipFile(out / 'beyond.pack') as pack:
                    names[touch] = set(pack.namelist())
                    listed = pack.read('additions.txt').decode()
        self.assertEqual({name.split('/')[0] for name in names[True] - names[False]}, {'touch'})
        self.assertNotIn('touch/', listed)
        self.assertGreater(len(names[False]), 100)


if __name__ == '__main__':
    unittest.main()
