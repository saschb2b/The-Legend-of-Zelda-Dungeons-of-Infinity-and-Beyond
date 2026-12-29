"""The files of a release: their names, what is in them, and what nobody could install."""
import hashlib
import json
import os
import plistlib
import re
import shutil
import stat
import struct
import subprocess
import sys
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
        self.asked = []

    def container(self, target, out, *command, options=()):
        """In the place of Docker. What a command there puts together is its words."""
        self.asked.append((target, *options, *command))
        (out / 'result').write_text(' '.join(str(word) for word in command))

    def mac(self, *command):
        """In the place of the tools of a Mac."""
        self.asked.append(command)
        if command[0] == 'hdiutil':
            command[-1].touch()
        if 'actool' in command:
            Path(command[command.index('--output-partial-info-plist') + 1]).write_bytes(plistlib.dumps({'CFBundleIcons': {'from': 'actool'}}))

    def make(self, make, content=b'\x7fELF', version='3.0.0'):
        (self.folder / 'program').write_bytes(content)
        return make(version, self.folder / 'program', self.folder / 'dist')


class ComputerTests(Case):
    def test_windows(self):
        with patch.object(build, 'in_container', self.container):
            setup = self.make(build.windows, version='3.0.0-beta.2')
        self.assertEqual(setup.name, 'Dungeons-of-Infinity-and-Beyond-Windows-Setup.exe')
        self.assertIn('-DVERSION=3.0.0-beta.2 -DNUMBERS=3.0.0.2 /source/platforms/windows/setup.nsi', setup.read_text())
        words = (build.WORK / 'windows/setup/words.nsh').read_text(encoding='utf-8')
        asked = set(re.findall(r'\$\((\w+)\)', (build.HERE / 'windows/setup.nsi').read_text()))
        said = re.findall(r'^LangString (\w+) \$\{LANG_(\w+)\} "([^{}]+)"$', words, re.MULTILINE)
        for language in re.findall('^!insertmacro MUI_LANGUAGE (.*)$', words, re.MULTILINE):  # a warning about a text that lacks would end the build
            self.assertLessEqual(asked, {name for name, of, _ in said if of == language.upper()}, language)
        with ZipFile(setup.with_name('Dungeons-of-Infinity-and-Beyond-Windows.zip')) as archive:
            self.assertEqual(archive.namelist(), ['Dungeons of Infinity and Beyond.exe', 'LICENSE.txt', 'recomplauncher.json'])
            self.assertEqual(archive.read('LICENSE.txt').decode(), build.licenses('windows'))
            for name in archive.namelist()[:2]:
                self.assertEqual((build.WORK / 'windows/setup' / name).read_bytes(), archive.read(name))

    def test_linux(self):
        with patch.object(build, 'in_container', self.container):
            package = self.make(build.linux)
        self.assertEqual(package.name, 'Dungeons-of-Infinity-and-Beyond-Linux.AppImage')
        folder = build.WORK / 'linux/image/folder'
        about = dict(line.split('=') for line in (folder / f'{build.PACKAGE}.desktop').read_text(encoding='utf-8').splitlines()[1:])
        self.assertEqual(about['Comment'], 'An action adventure whose dungeons are new every time')
        self.assertEqual((folder / about['Exec']).resolve().read_bytes(), b'\x7fELF')
        self.assertEqual((folder / '.DirIcon').read_bytes(), (folder / f'{about["Icon"]}.png').read_bytes())
        self.assertEqual((folder / 'LICENSE.txt').read_text(), build.licenses('linux'))
        self.assertTrue((folder / 'Dungeons of Infinity and Beyond').is_file())  # RecompLauncher unpacks the image and starts this one
        self.assertTrue((folder / 'recomplauncher.json').is_file())

    def test_linux_catalogue(self):
        with patch.object(build, 'in_container', self.container):
            self.make(build.linux, version='3.0.0-beta.8')
        folder = build.WORK / 'linux/image/folder'
        entry = folder / f'{build.PACKAGE}.desktop'
        desktop = dict(line.split('=', 1) for line in entry.read_text(encoding='utf-8').splitlines()[1:])
        page = ET.parse(folder / f'usr/share/metainfo/{build.PACKAGE}.metainfo.xml').getroot()
        self.assertEqual(page.findtext('id'), desktop['Icon'])
        self.assertEqual(page.findtext('launchable'), entry.name)
        self.assertEqual(page.findtext('name'), desktop['Name'])
        self.assertEqual([node.text for node in page.findall('categories/category')], desktop['Categories'].strip(';').split(';'))
        self.assertEqual(page.find('releases/release').get('version'), '3.0.0-beta.8')
        self.assertRegex(page.find('releases/release').get('date'), r'^\d{4}-\d{2}-\d{2}$')
        self.assertEqual(page.findtext('metadata_license'), 'CC0-1.0')
        self.assertEqual(page.findtext('project_license'), 'GPL-3.0-only')
        self.assertNotIn("project's terms", ''.join(page.find('description').itertext()))
        links = {node.get('type'): node.text for node in page.findall('url')}
        self.assertEqual(links['homepage'], build.HOME)
        home = (build.ROOT / 'web/index.html').read_text(encoding='utf-8')
        for kind in ('bugtracker', 'vcs-browser'):
            self.assertIn(f'href="{links[kind]}"', home)

        lang = '{http://www.w3.org/XML/1998/namespace}lang'
        summaries = {node.get(lang, ''): node.text for node in page.findall('summary')}
        for file in (build.ROOT / 'game/text').glob('site.*.json'):
            with self.subTest(file=file.name):
                words = json.loads(file.read_text(encoding='utf-8'))
                language = build.locale_of(file.stem.split('.')[1])
                self.assertEqual(words['game'], desktop['Name'])
                self.assertEqual(summaries[language], desktop[f'Comment[{language}]' if language else 'Comment'])
                one, two = [node.text for node in page.findall('description/p') if node.get(lang, '') == language]
                self.assertIn(words['intro'], one)
                self.assertIn(words['first'], two)
                self.assertIn('GPL-3.0', two)

        pictures = page.findall('screenshots/screenshot')
        self.assertEqual(pictures[0].get('type'), 'default')
        self.assertEqual(len(pictures), 4)
        for picture in pictures:
            image = picture.find('image')
            self.assertTrue(image.text.startswith(build.HOME + 'media/linux/'))
            self.assertEqual((image.get('width'), image.get('height')), ('1280', '720'))
            file = build.ROOT / 'web' / image.text.removeprefix(build.HOME)
            with file.open('rb') as stream:
                self.assertEqual(stream.read(8), b'\x89PNG\r\n\x1a\n')
                stream.seek(16)
                self.assertEqual(struct.unpack('>II', stream.read(8)), (1280, 720))
            self.assertEqual({node.get(lang, '') for node in picture.findall('caption')}, set(summaries))

    def test_the_switch(self):
        (self.folder / 'beyond.nacp').write_text('the name')
        with patch.object(build, 'in_container', self.container):
            package = self.make(build.switch)
        self.assertEqual(package.name, 'Dungeons-of-Infinity-and-Beyond-Switch.nro')
        files = build.WORK / 'switch/file'
        self.assertEqual((files / 'inside/LICENSE.txt').read_text(), build.licenses('switch'))
        self.assertEqual([(files / name).read_bytes() for name in ('beyond.elf', 'beyond.nacp')], [b'\x7fELF', b'the name'])

    def test_the_app_for_macos(self):
        with patch.object(build, 'run', self.mac):
            package = self.make(build.macos, MAC_PROGRAM)
        self.assertEqual(package.name, 'Dungeons-of-Infinity-and-Beyond-macOS.dmg')
        disk = build.WORK / 'macos/disk'
        app = disk / 'Dungeons of Infinity and Beyond.app'
        self.assertEqual(self.asked[0], ('codesign', '--force', '--sign', '-', app))
        with ZipFile(package.with_suffix('.zip')) as archive:
            self.assertEqual({name.split('/')[0] for name in archive.namelist()}, {app.name, 'recomplauncher.json', 'LICENSE.txt'})
            self.assertEqual(archive.read('recomplauncher.json'), (build.HERE / 'recomplauncher.json').read_bytes())
            self.assertEqual(archive.read('LICENSE.txt'), (disk / 'LICENSE.txt').read_bytes())
            program = archive.getinfo(f'{app.name}/Contents/MacOS/{build.TITLE}')
            self.assertTrue(program.external_attr >> 16 & 0o111)
            self.assertEqual(archive.read(program), MAC_PROGRAM)
            self.assertEqual(archive.read(f'{app.name}/Contents/Info.plist'), (app / 'Contents/Info.plist').read_bytes())
        about = plistlib.loads((app / 'Contents/Info.plist').read_bytes())
        self.assertEqual((app / 'Contents/MacOS' / about['CFBundleExecutable']).read_bytes(), MAC_PROGRAM)
        self.assertTrue((app / 'Contents/Resources' / f'{about["CFBundleIconFile"]}.icns').is_file())
        self.assertEqual((about['CFBundleShortVersionString'], about['CFBundleVersion']), ('3.0.0', '3000099'))
        self.assertEqual(about['CFBundleIdentifier'], 'io.github.saschb2b.beyond')
        self.assertEqual(about['CFBundleLocalizations'], build.languages())
        self.assertEqual((disk / 'Applications').readlink(), Path('/Applications'))
        self.assertEqual((disk / 'LICENSE.txt').read_text(), build.licenses('macos'))
        window = (disk / '.DS_Store').read_bytes()  # says where each of them is shown
        for file in disk.iterdir():
            if file.name != '.DS_Store':
                self.assertIn(file.name.encode('utf-16-be'), window)

    def test_the_mac_zip_keeps_links_and_the_signature(self):
        def sign(*command):
            if command[0] == 'codesign':
                folder = command[-1] / 'Contents'
                (folder / 'Current').symlink_to('MacOS', target_is_directory=True)
                (folder / '_CodeSignature').mkdir()
                (folder / '_CodeSignature/CodeResources').write_bytes(b'signed')
            self.mac(*command)
        with patch.object(build, 'run', sign):
            package = self.make(build.macos, MAC_PROGRAM)
        with ZipFile(package.with_suffix('.zip')) as archive:
            root = f'{build.TITLE}.app/Contents/'
            link = archive.getinfo(root + 'Current')
            self.assertTrue(stat.S_ISLNK(link.external_attr >> 16))
            self.assertEqual(archive.read(link), b'MacOS')
            self.assertEqual(archive.read(root + '_CodeSignature/CodeResources'), b'signed')

    def test_the_app_for_iphones(self):
        with patch.object(build, 'run', self.mac):
            package = self.make(build.ios, b'\xcf\xfa\xed\xfe and more', '3.0.0-beta.4')
        self.assertEqual(package.name, 'Dungeons-of-Infinity-and-Beyond-iOS.ipa')
        app = f'Payload/{build.TITLE}.app/'
        self.assertEqual(self.asked[-1], ('codesign', '--force', '--sign', '-', build.WORK / 'iphoneos' / app))
        with ZipFile(package) as archive:
            texts = {f'{language}.lproj/InfoPlist.strings' for language in build.languages()}
            self.assertEqual({name.removeprefix(app) for name in archive.namelist()}, {build.TITLE, 'Info.plist', 'licenses.txt'} | texts)
            for name in texts:
                words = plistlib.loads(archive.read(app + name))
                self.assertEqual(set(words), {'NSLocalNetworkUsageDescription'})
                self.assertTrue(words['NSLocalNetworkUsageDescription'].strip())
                self.assertEqual(words, build.ios_privacy(name.split('.')[0]))
            about = plistlib.loads(archive.read(app + 'Info.plist'))
            program = archive.getinfo(app + about['CFBundleExecutable'])
            self.assertEqual(archive.read(app + 'licenses.txt').decode(), build.licenses('ios'))
        self.assertTrue(program.external_attr >> 16 & stat.S_IXUSR)
        # AltStore and SideStore compare these with altstore.json, see test_site.py
        self.assertEqual([about[name] for name in ('CFBundleIdentifier', 'CFBundleShortVersionString', 'CFBundleVersion', 'MinimumOSVersion')],
                         [build.PACKAGE, '3.0.0-beta.4', '3000004', build.OLDEST_IOS])
        self.assertEqual((about['CFBundleName'], about['CFBundleDisplayName']), (build.TITLE, 'Dungeons'))  # the second one is under the icon
        self.assertEqual({name: about[name] for name in about if name.endswith('UsageDescription')}, build.ios_privacy())
        self.assertEqual(about['NSBonjourServices'], ['_beyond._udp'])
        self.assertEqual(about['CFBundleIcons'], {'from': 'actool'})
        self.assertEqual(about['CFBundleLocalizations'], build.languages())
        self.assertTrue(about['UIFileSharingEnabled'] and about['LSSupportsOpeningDocumentsInPlace'])  # the saves are in Files

    def test_a_disk_that_is_busy(self):
        """Other programs of a Mac look into every new disk, and as long as they do it cannot be finished."""
        busy = [subprocess.CalledProcessError(1, 'hdiutil')] * 2

        def mac(*command):
            if command[0] == 'hdiutil' and busy:
                raise busy.pop()
            self.mac(*command)

        with patch.object(build, 'run', mac), patch.object(build.time, 'sleep'):
            self.assertTrue(self.make(build.macos, MAC_PROGRAM).is_file())
        self.assertEqual(busy, [])

    def test_the_launcher_finds_what_each_package_has(self):
        settings = json.loads((build.HERE / 'recomplauncher.json').read_text())
        self.assertEqual(settings['start']['program'], [build.TITLE + '.exe', build.NAME + '-Linux.AppImage', build.TITLE + '.app'])
        self.assertEqual(settings['start']['args'], ['--data', '{data}'])
        self.assertEqual(settings['saves'], ['{data}/savedata'])


class OnlineTests(Case):
    """Epic's library, its terms and the five values of the game there."""
    TERMS = {'licenses/EULA.txt', 'licenses/EOS/ThirdPartySoftwareNotice.txt'}

    def setUp(self):
        super().setUp()
        sdk = self.folder / 'sdk'
        for name in (*(f'Bin/{library}' for library in build.LIBRARIES.values()), 'ThirdPartyNotices/ThirdPartySoftwareNotice.txt'):
            (sdk / name).parent.mkdir(parents=True, exist_ok=True)
            (sdk / name).write_text('Epic: ' + name)
        self.values = {name: 'only for the program' for name in build.VALUES}
        self.enterContext(patch.dict(os.environ, {'BEYOND_EOS': str(sdk), **self.values}))

    def build(self, target, name):
        """With the compiler, too. In the place of its program stands what it was asked."""
        def container(target, out, *command, options=()):
            self.container(target, out, *command, options=options)
            for file in (out / name, out / 'stripped'):
                file.write_bytes(b'\x7fELF')

        with patch.multiple(build, in_container=container, additions=lambda *_: None, check_needs=lambda *_: None):
            return build.TARGETS[target]('3.0.0', out=self.folder / 'dist')

    def test_linux(self):
        self.build('linux', 'beyond')
        folder = build.WORK / 'linux/image/folder'
        self.assertEqual((folder / 'lib/libEOSSDK-Linux-Shipping.so').read_text(), 'Epic: Bin/libEOSSDK-Linux-Shipping.so')
        self.assertEqual({file.relative_to(folder).as_posix() for file in folder.glob('licenses/**/*') if file.is_file()}, self.TERMS)
        page = ET.parse(folder / f'usr/share/metainfo/{build.PACKAGE}.metainfo.xml').getroot()
        self.assertEqual(page.findtext('project_license'), 'LicenseRef-proprietary=' + build.HOME + 'terms.txt')
        self.assertIn("project's terms", ''.join(page.find('description').itertext()))
        self.assertIn(' -DBEYOND_EOS=/eos ', self.asked[0][-1])
        self.assertIn(f'{self.folder}/sdk:/eos:ro', self.asked[0])

    def test_windows(self):
        self.build('windows', 'beyond.exe')
        with ZipFile(self.folder / 'dist/Dungeons-of-Infinity-and-Beyond-Windows.zip') as archive:
            self.assertEqual(set(archive.namelist()), {'Dungeons of Infinity and Beyond.exe', 'EOSSDK-Win64-Shipping.dll', 'LICENSE.txt', 'recomplauncher.json', *self.TERMS})
        self.assertIn('-DEPIC', self.asked[0][-1])
        self.assertTrue([word for word in self.asked[-1] if re.fullmatch('-DTERMS=[0-9a-f]{16}', word)])
        said = (build.WORK / 'windows/setup/terms.txt').read_text(encoding='utf-8-sig')
        self.assertEqual(said.split(), (build.HERE / 'licenses/online/EULA.txt').read_text().split())
        # Whoever updates inside of the game only gets the program, and that has a copy of everything else
        named = re.findall('L"([^"]+)"', (build.HERE / 'windows/beside.c').read_text().partition('kFiles[] =')[2].partition(';')[0])
        self.assertEqual({name.replace('\\\\', '/') for name in named}, {'EOSSDK-Win64-Shipping.dll', *self.TERMS})
        copies = re.findall('^(\\d+) RCDATA "([^"]+)"', (build.HERE / 'windows/beyond.rc').read_text(), re.MULTILINE)
        self.assertEqual([(int(number), Path(file).name) for number, file in copies], [(100 + index, name.rpartition('\\')[2]) for index, name in enumerate(named)])
        uninstaller = (build.HERE / 'windows/setup.nsi').read_text().partition('Section Uninstall')[2]
        for name in named:
            self.assertIn(f'Delete "$INSTDIR\\{name}"'.replace('\\\\', '\\'), uninstaller)

    def test_macos(self):
        with patch.object(build, 'run', self.mac):
            self.make(build.macos, MAC_PROGRAM)
        contents = build.WORK / 'macos/disk' / f'{build.TITLE}.app/Contents'
        library = contents / 'Frameworks/libEOSSDK-Mac-Shipping.dylib'
        self.assertEqual(library.read_text(), 'Epic: Bin/libEOSSDK-Mac-Shipping.dylib')
        with ZipFile(self.folder / 'dist/Dungeons-of-Infinity-and-Beyond-macOS.zip') as archive:
            for file in contents.rglob('*'):
                if file.is_file():
                    self.assertEqual(archive.read(file.relative_to(contents.parents[1]).as_posix()), file.read_bytes())
        self.assertEqual({file.relative_to(contents / 'Resources').as_posix() for file in contents.glob('Resources/licenses/**/*') if file.is_file()}, self.TERMS)
        self.assertEqual([command[-1] for command in self.asked if command[0] == 'codesign'], [library, contents.parent])  # from the inside to the outside

    def test_such_a_package_comes_under_its_own_terms(self):
        for target in build.LIBRARIES:
            text = build.licenses(target)
            self.assertTrue(text.startswith('DUNGEONS OF INFINITY AND BEYOND - END USER LICENSE AGREEMENT'))
            self.assertNotIn('GNU GENERAL PUBLIC LICENSE\n', text)

    def test_nothing_says_the_five_values(self):
        for target, name in {'linux': 'beyond', 'windows': 'beyond.exe'}.items():
            self.build(target, name)
        self.assertNotIn('only for the program', repr(self.asked))
        self.assertEqual([self.asked[0][self.asked[0].index(name) - 1] for name in build.VALUES], ['-e'] * 5)

    def test_without_one_of_them_everything_is_as_before(self):
        for lacks in ('BEYOND_EOS', *build.VALUES):
            self.asked = []
            with self.subTest(lacks), patch.dict(os.environ, {lacks: ''}):
                self.build('linux', 'beyond')
                self.assertEqual([build.library(target) | build.terms(target) for target in build.TARGETS], [{}] * len(build.TARGETS))
                self.assertIn(' -DBEYOND_EOS= ', self.asked[0][-1])
                self.assertNotIn('-e', self.asked[0])
                self.assertEqual(build.licenses('linux').splitlines()[0].strip(), 'GNU GENERAL PUBLIC LICENSE')

    def test_the_others_have_none(self):
        self.assertEqual({target for target in build.TARGETS if build.epic(target)}, set(build.LIBRARIES))

    def test_github_gives_a_build_what_it_asks_for(self):
        steps = (build.ROOT / '.github/workflows/ci.yml').read_text().split('- run: python platforms/build.py ')[1:]
        given = {step.split()[0].strip('"'): re.findall(r'(EOS_\w+): \$\{\{ secrets\.(\w+) \}\}', step.partition('- uses:')[0]) for step in steps}
        for target in ('$TARGET', 'macos'):
            self.assertEqual(given[target], [(name, name) for name in build.VALUES])


class AndroidTests(Case):
    NAME = build.NAME + '-Android'

    def app(self):
        app = self.folder / 'app'
        (app / 'assets').mkdir(parents=True, exist_ok=True)

        def container(target, out, *command):
            (out / 'app.apk').write_text(' '.join(str(word) for word in command))

        with patch.object(build, 'in_container', container):
            return build.android('3.0.0-beta.2', app, self.folder / 'dist')

    def test_a_release_waits_for_its_signature(self):
        package = self.app()
        self.assertEqual(package.name, self.NAME + '-unsigned.apk')
        self.assertEqual(package.read_text(), 'sh /source/platforms/apk/make.sh 3.0.0-beta.2 3000002')
        self.assertEqual((self.folder / 'app/assets/licenses.txt').read_text(), build.licenses('android'))
        listed = ET.parse(self.folder / 'app/res/xml/languages.xml').getroot()  # the manifest names this file
        self.assertEqual([locale.get(ANDROID + 'name') for locale in listed], build.languages())

    def test_every_version_goes_over_the_ones_before(self):
        versions = ('3.0.0-beta.1', '3.0.0-beta.2', '3.0.0-beta.10', '3.0.0-rc.1', '3.0.0-rc.2', '3.0.0', '3.0.1-beta.1', '3.0.1', '3.1.0', '4.0.0')
        codes = [build.one_number(version) for version in versions]
        self.assertEqual(codes, sorted(set(codes)))
        for version in ('3.100.0', '3.0.100', '3.0.0-beta.49', '3.0.0-rc.49'):  # as high as the ones after them
            with self.assertRaises(SystemExit):
                build.one_number(version)

    def test_the_app_keeps_its_names(self):
        """Android knows an app by the first of them, and home screens remember the second."""
        manifest = ET.parse(build.HERE / 'apk/AndroidManifest.xml').getroot()
        icons = [entry.get(ANDROID + 'name') for entry in manifest.find('application')
                 if entry.find(".//category[@{%s}name='android.intent.category.LAUNCHER']" % ANDROID[1:-1]) is not None]
        self.assertEqual((manifest.get('package'), icons), ('io.github.saschb2b.beyond', ['io.github.saschb2b.beyond.GameActivity']))

    def test_recompa_finds_the_app(self):
        pattern = json.loads((build.HERE / 'apk/recompa.json').read_text())['asset_pattern']
        self.assertEqual([name for name in (self.NAME, self.NAME + '-unsigned') if re.search(pattern, name + '.apk')], [self.NAME])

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
        self.assertEqual((result.returncode, files), (0, [self.NAME + '.apk']), result.stderr)
        self.assertEqual((self.folder / f'dist/{self.NAME}.apk').read_text(), 'the key and the app')
        shutil.rmtree(self.folder / 'dist')
        for digest, given in (('0' * 64, keys), ('0' * 64, {})):
            result, files = self.sign(digest, **given)
            self.assertEqual((result.returncode != 0, files), (True, [self.NAME + '-unsigned.apk']))


class BrowserTests(Case):
    def page(self, out):
        for name in ('beyond.js', 'beyond.wasm', 'beyond.pack', 'speaker.wasm'):
            (self.folder / name).write_text(name)
        return build.web('3.0.0', self.folder / 'beyond.js', self.folder / out)

    def test_an_installed_page_stays_the_same_app(self):
        page = self.page('dist')
        about = json.loads((page / 'app.webmanifest').read_text())
        self.assertEqual([about[name] for name in ('id', 'scope', 'start_url')], ['./', './', './?play'])
        self.assertEqual(about['name'], build.TITLE)
        for icon in about['icons']:
            self.assertTrue((page / icon['src']).is_file())
        self.assertEqual((page / 'licenses.txt').read_text(), build.licenses('web'))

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
        """What engine/app/updates.cpp looks for among the files of a release, and which program in that one takes its place. If it names none,
        the file is the program or the player installs it."""
        asked = dict(re.findall(r'"(Dungeons-of-[^"]+)", "([^"]*)"', (build.ROOT / 'engine/app/updates.cpp').read_text()))
        self.assertIn('Dungeons-of-Infinity-and-Beyond-Android.apk', asked)  # sign.sh makes it
        (self.folder / 'beyond.nacp').touch()
        with patch.object(build, 'run', self.mac), patch.object(build, 'in_container', self.container):
            for make in (build.handheld, build.ios, build.linux, build.macos, build.switch, build.windows):
                self.make(make)
        for name, program in asked.items():
            if not name.endswith('.apk'):
                with self.subTest(name):
                    self.assertTrue((self.folder / 'dist' / name).is_file())
                    if program:
                        with ZipFile(self.folder / 'dist' / name) as archive:
                            self.assertIn(program, archive.namelist())


class LicenseTests(unittest.TestCase):
    ALL = ('GNU GENERAL PUBLIC LICENSE', 'by Justin Bohemier, used with his permission', 'SDL 2', 'Adrien Descamps', 'Sun Microsystems', 'stb_vorbis',
           'Input 7.0.1', 'JujuAdams/SNAP', 'Julian Adams', 'GMLscripts.com', 'Timothy Lottes', 'Kenney', 'SIL OPEN FONT LICENSE')

    def test_everybody_whose_work_is_in_a_package_is_named_there(self):
        fonts = re.findall(r'(?m)^Copyright \d.+', (build.ROOT / 'game/setup/LICENSE.txt').read_text())  # of the letters in game/
        self.assertEqual(len(fonts), 3)
        notice = (build.ROOT / 'game/libraries/input/LICENSE.txt').read_text().removeprefix('MIT License')
        for system, more in {'ios': (), 'macos': (), 'web': ('Emscripten', 'musl'), 'windows': ('MinGW-w64', 'NSIS', 'Igor Pavlov'),
                             'linux': ('Wayland', 'AppImage', 'mimalloc', 'musl', 'squashfuse', 'Zstandard', 'zlib', 'libfuse'),
                             'switch': ('libnx', 'Mesa', 'libdrm_nouveau', 'curl', 'Mbed TLS', 'zlib', 'newlib')}.items():
            with self.subTest(system):
                text = build.licenses(system)
                self.assertEqual([name for name in (*self.ALL, *fonts, *more) if name not in text], [])
                self.assertIn(' '.join(notice.split()), ' '.join(text.split()))

    def test_no_other_works_are_in_the_game(self):
        """Whoever puts one there has to write it into platforms/licenses/, and then into this list."""
        found = {file.relative_to(build.ROOT).as_posix() for part in ('game', 'engine') for file in (build.ROOT / part).rglob('*')
                 if re.match('(licen[sc]e|copying|notice)', file.name, re.I)}
        self.assertEqual(found, {'game/buttons/LICENSE.txt', 'game/libraries/input/LICENSE.txt', 'game/setup/LICENSE.txt'})
        self.assertEqual([file.name for file in (build.ROOT / 'engine/third_party').iterdir()], ['stb_vorbis.c'])

    def test_the_glyphs_are_as_kenney_drew_them(self):
        folder = build.ROOT / 'game/buttons'
        drawn = {entry['file']: entry['sha256'] for entry in json.loads((folder / 'manifest.json').read_text())}
        self.assertEqual({file.name: hashlib.sha256(file.read_bytes()).hexdigest() for file in folder.glob('*.png')}, drawn)


class CompileTests(Case):
    def test_game_rules(self):
        for folder in ('windows', 'iphoneos', *(f'android/{abi}' for abi in build.ABIS)):
            path = build.WORK / folder / 'scripts/rules.txt'
            path.parent.mkdir(parents=True)
            path.write_text('1234abcd\n')
        for target in ('windows', 'ios', 'android'):
            self.assertEqual(build.game_rules(target), '1234abcd')
        path.write_text('87654321\n')
        with self.assertRaises(SystemExit):
            build.game_rules('android')

    def test_rules_follow_scripts_and_the_numbers_in_a_saved_game(self):
        scripts = self.folder / 'game/scripts'
        scripts.mkdir(parents=True)

        def rules(building, words, keys=()):
            out = self.folder / building
            texts = self.folder / 'texts.json'
            texts.write_text(json.dumps({'texts': dict.fromkeys(keys, []), 'values': []}))
            (scripts / 'Visit.gml').write_text(words)
            subprocess.run([sys.executable, '-B', build.ROOT / 'engine/compiler/compile.py', '--scripts', scripts.parent,
                            '--names', build.ROOT / 'game/names.json', '--texts', texts, '--out', out], check=True)
            return (out / 'rules.txt').read_text()

        first = 'global.visits = 1;'
        clean = rules('one', first)
        self.assertNotEqual(clean, rules('one', 'global.visits = 2;'))
        self.assertEqual(clean, rules('two', first))
        rules('three', 'global.removed = 1;')
        self.assertNotEqual(clean, rules('three', first))
        self.assertNotEqual(rules('one', first, ('a', 'b')), rules('one', first, ('b', 'a')))

    def test_an_old_folder_gives_the_program_of_an_empty_one(self):
        scripts = build.WORK / 'linux/scripts'
        scripts.mkdir(parents=True)
        for name in ('numbers.json', 'made.txt', 'texts.json', 'words.txt', 'rules.txt', 'scripts_00.cpp'):
            (scripts / name).touch()
        with patch.multiple(build, additions=lambda *_: None, in_container=lambda *_, **__: None):
            build.compile('linux', '3.0.0')
        self.assertEqual([file.name for file in scripts.iterdir()], ['scripts_00.cpp'])


class WordsTests(Case):
    def test_languages_outside_of_the_game(self):
        about, starts = (build.words('setup')['en'][f'setup.{name}'] for name in ('about', 'starts'))
        text = self.folder / 'game/text'
        shutil.copytree(build.ROOT / 'game/text/en', text / 'en')
        for language, key, english, said in (('fr', 'about', about, 'Une aventure'), ('pt-BR', 'about', about, 'Uma aventura'), ('it', 'starts', starts, 'Si parte'),
                                            ('ja', 'about', about, '冒険')):
            (text / f'{language}.po').write_text(f'msgid ""\nmsgstr "Language: {language}\\n"\n\nmsgctxt "setup.{key}"\nmsgid "{english}"\nmsgstr "{said}"\n', encoding='utf-8')
        with (text / 'ja.po').open('a', encoding='utf-8') as file:
            file.write(f'\nmsgctxt "setup.starts"\nmsgid "{starts}"\nmsgstr "始める"\n')
        with patch.object(build, 'ROOT', self.folder):
            entry, installer = build.entry_of_apps(), build.words_of_installer()
            self.assertEqual(build.languages(), ['en', 'fr', 'it', 'ja', 'pt-BR'])
        self.assertIn(f'\nComment={about}\nComment[fr]=Une aventure\nComment[ja]=冒険\nComment[pt_BR]=Uma aventura\nExec', entry)  # nothing for a language without it
        self.assertIn('LangString starts ${LANG_JAPANESE} "始める"\n', installer)
        self.assertIn('LangString starts ${LANG_ITALIAN} "Si parte"\n', installer)
        self.assertIn(f'LangString starts ${{LANG_FRENCH}} "{starts}"\n', installer)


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
