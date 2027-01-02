"""The website that platforms/site.py puts together."""
import io
import json
import plistlib
import re
import tempfile
import unittest
from pathlib import Path
from unittest import mock
from zipfile import ZipFile

from platforms import build, site

HERE = re.compile(r'''(?:(?:src|srcset|href)="|url\(|['`])((?:\.\./)*(?:media|fonts)/[^"')`?]*|(?:\.\./)*[\w-]+\.(?:css|js|svg)\b)''')
FILES = {f'{build.NAME}-{file}' for file in ('Android.apk', 'Linux.AppImage', 'macOS.dmg', 'PortMaster.zip', 'Switch.nro', 'Windows-Setup.exe',
                                           'Xbox-UWP.zip', '3DS.zip', '3DS.cia', 'WiiU.zip', 'Vita.vpk')}


class SiteTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        self.site = self.folder / 'site'
        self.game = self.folder / 'browser-game'
        self.write(self.game, {'index.html': 'The game', 'licenses.txt': 'Its licences'})

    def write(self, folder, files):
        for name, text in files.items():
            (folder / name).parent.mkdir(parents=True, exist_ok=True)
            (folder / name).write_text(text)

    def test_the_game_lies_beside_the_pages(self):
        self.write(self.folder / 'web', {'language.js': '', 'index.html': 'Version @@VERSION@@', 'play/switch.html': 'Not yet', 'texts/index.html': 'In:@@LANGUAGES@@'})
        self.write(self.folder / 'game/text', {'site.en.json': (site.ROOT / 'game/text/site.en.json').read_text()})
        self.write(self.site, {'old.html': 'From the last time'})
        self.write(self.folder / 'platforms/licenses/online', {'EULA.txt': 'The terms'})
        with mock.patch.object(site, 'ROOT', self.folder), mock.patch.object(site.translations, 'lay_out', lambda folder: [('fr', 'Français')]):
            site.stage(self.site, '3.0.0-beta.2', self.game)
        self.assertEqual({str(file.relative_to(self.site)): file.read_text() for file in self.site.rglob('*') if file.is_file()}, {
            'language.js': '', 'index.html': 'Version 3.0.0-beta.2', 'play/index.html': 'The game', 'play/licenses.txt': 'Its licences', 'play/switch.html': 'Not yet',
            'terms.txt': 'The terms', 'texts/index.html': 'In:<a class="button" href="fr.po" lang="fr" download>Français</a>'})

    def test_translators_get_a_file_for_every_language(self):
        site.stage(self.site, '3.0.0', self.game)
        named = set(re.findall(r'href="([\w-]+\.po)"', (self.site / 'texts/index.html').read_text()))
        self.assertEqual(named, {file.name for file in (self.site / 'texts').glob('*.po')})
        self.assertEqual(named, {'new.po'} | {file.name for file in site.translations.files()})
        english = site.translations.po.english(site.ROOT / 'game/text/en')
        for name in named:
            self.assertEqual([entry.key for entry in site.translations.po.read(self.site / 'texts' / name).entries], [entry.key for entry in english])

    def test_the_stores_for_iphones_find_the_app(self):
        """What they compare with the app stands in its Info.plist, see test_packages.py."""
        app = self.folder / f'{build.NAME}-iOS.ipa'
        with ZipFile(app, 'w') as package:
            package.writestr(f'Payload/{build.TITLE}.app/Info.plist', plistlib.dumps(build.ios_privacy()))
        site.stage(self.site, '3.0.0-beta.4', self.game, app)
        about = json.loads((self.site / 'altstore.json').read_text())['apps'][0]
        self.assertEqual(about['appPermissions'], {'entitlements': [], 'privacy': build.ios_privacy()})
        newest = about['versions'][0]
        self.assertEqual((about['bundleIdentifier'], newest['version'], newest['buildVersion'], newest['size']), (build.PACKAGE, '3.0.0-beta.4', '3000004', app.stat().st_size))
        self.assertTrue(newest['downloadURL'].endswith(f'/releases/download/v3.0.0-beta.4/{app.name}'))
        self.assertEqual({name: about[name] for name in ('version', 'downloadURL', 'size')}, {name: newest[name] for name in ('version', 'downloadURL', 'size')})
        for picture in [shot['imageURL'] for shot in about['screenshots']] + [json.loads((self.site / 'altstore.json').read_text())['headerURL']]:
            self.assertTrue((self.site / picture.removeprefix(build.HOME)).is_file(), picture)

    def test_the_release_follows_the_betas_on_phones(self):
        app = self.folder / f'{build.NAME}-iOS.ipa'
        with ZipFile(app, 'w') as package:
            package.writestr(f'Payload/{build.TITLE}.app/Info.plist', plistlib.dumps({'CFBundleName': build.TITLE}))
        self.assertLess(build.one_number('3.0.0-beta.7'), build.one_number('3.0.0'))
        self.assertEqual(build.one_number('3.0.0'), 3000099)
        release = site.source('3.0.0', app, '2026-12-29')['apps'][0]
        self.assertEqual(release['appPermissions']['privacy'], {})
        newest = release['versions'][0]
        self.assertEqual((newest['version'], newest['buildVersion']), ('3.0.0', '3000099'))
        self.assertTrue(newest['downloadURL'].endswith(f'/releases/download/v3.0.0/{app.name}'))

    def test_the_store_keeps_the_last_download_while_the_new_iphone_app_builds(self):
        app = self.folder / f'{build.NAME}-iOS.ipa'
        with ZipFile(app, 'w') as package:
            package.writestr(f'Payload/{build.TITLE}.app/Info.plist', plistlib.dumps({'CFBundleShortVersionString': '3.0.1'}))
        item = site.source('3.1.0', app, '2026-12-30')['apps'][0]
        self.assertEqual(item['version'], '3.0.1')
        self.assertEqual(item['versions'][0]['buildVersion'], str(build.one_number('3.0.1')))
        self.assertIn('/download/v3.0.1/', item['downloadURL'])

    def test_the_home_page_leads_to_files_that_a_release_has(self):
        text = (site.ROOT / 'web/home.js').read_text()
        named = {f'{build.NAME}-{file}' for file in re.findall(r"own\('([\w.-]+)'\)", text)}
        self.assertEqual(named, FILES)
        self.assertEqual({file.replace('@@VERSION@@', '') for file in re.findall(r'[\w-]+\.(?:zip|apk|exe|dmg|AppImage|nro|vpk|cia)\b', (site.ROOT / 'web/index.html').read_text())} - FILES, set())

    def test_console_downloads_can_arrive_after_the_other_packages(self):
        with mock.patch.dict('os.environ', N3DS_VERSION='3.3.1', CIA_VERSION='', VITA_VERSION='', WIIU_VERSION='3.3.2'):
            site.homes(self.site, '3.3.2')
        for page in self.site.rglob('index.html'):
            self.assertIn('data-n3ds="3.3.1" data-cia="" data-vita="" data-wiiu="3.3.2"', page.read_text())

    def test_everything_that_the_pages_show_is_there(self):
        site.stage(self.site, '3.0.0', self.game)
        pages = (file.relative_to(self.site) for file in self.site.glob('*/index.html'))
        for name in ('index.html', *pages, 'home.css', 'home.js', 'world.js', 'play/switch.html'):
            text = (self.site / name).read_text()
            self.assertNotIn('@@', text)
            # One place may have several sizes of a picture, each with its width.
            for reference in {part.split()[0] for found in HERE.findall(text) for part in found.split(', ')}:
                with self.subTest(file=name, reference=reference):
                    folder = (self.site / name).parent
                    while reference.startswith('../'):
                        folder, reference = folder.parent, reference[3:]
                    self.assertTrue(any(folder.glob(re.sub(r'(\$\{\w+\})+', '*', reference))))

    def test_public_introductions(self):
        site.homes(self.site, '3.4.0')
        for path in [site.ROOT / 'README.md', *self.site.rglob('index.html')]:
            with self.subTest(page=path):
                copy = path.read_text()
                if path.name == 'README.md':
                    # The external projects credited here have their own repository and file names.
                    copy = re.sub(r'https://github.com/(?:PortsMaster-MV|jajdp)/[^)]+', '', copy)
                self.assertIn(build.TITLE, copy)
                self.assertIn('https://saschb2b.github.io/Dungeons-of-Infinity-and-Beyond/', copy)
                self.assertNotRegex(copy, r'(?i:zelda|zeldy|hyrule|зельд|линк)|\bLinka?\b|ゼルダ|リンク|젤다|링크|塞尔达|薩爾達|林克')

    def test_home_pages(self):
        with mock.patch('sys.stderr', new_callable=io.StringIO) as notes:
            site.homes(self.site, '3.0.0')
        self.assertFalse(notes.getvalue(), notes.getvalue())
        texts = site.ROOT / 'game/text'
        words = {file.name.split('.')[1]: json.loads(file.read_text()) for file in texts.glob('site.*.json')}
        menu = 'de en es fr it nl pl pt-BR tr ru ja ko zh-Hans zh-Hant'.split()
        self.assertTrue(set(menu) <= words.keys())
        paths = {code: '' if code == 'en' else code + '/' for code in words}
        english = (self.site / 'index.html').read_text()
        in_game = build.languages()
        self.assertLess(english.index('location.replace('), english.index('intro.src'))
        self.assertLess(english.index('location.replace('), english.index('rel="preload"'))
        for code, path in paths.items():
            with self.subTest(code=code):
                page = (self.site / path / 'index.html').read_text()
                self.assertEqual(list(words[code]), list(words['en']))
                self.assertIn(words[code]['version'].replace('@@VERSION@@', '3.0.0'), page)
                trailer = re.findall(r'<a class="trailer" href="(https://(?:www\.youtube\.com/watch\?v=|youtu\.be/)[\w-]+)" rel="noreferrer">([^<]+)</a>', page)
                self.assertEqual([label for _, label in trailer], [words[code]['trailer']])
                self.assertIn(f'<a class="poster" href="{trailer[0][0]}" rel="noreferrer" aria-label="{words[code]["trailer"]}">', page)
                self.assertEqual(page.count(trailer[0][0]), 2)
                self.assertNotRegex(page, r'<iframe|\b(?:src|srcset|data-src)="(?:https?:)?//', 'nobody else is asked before the trailer is wanted')
                self.assertIn('/releases/download/v3.0.0/', page)
                for key, text in words[code].items():
                    self.assertTrue(text.strip(), key)
                    for sign in ('*', '@@VERSION@@', '@@LANGUAGES@@'):
                        self.assertEqual(text.count(sign), words['en'][key].count(sign), key)
                choices = re.findall(r'<a lang="([^"]+)" hreflang=', page)
                self.assertEqual([choice for choice in choices if choice in menu], menu * 2)
                self.assertIn(f'<html lang="{code}">', page)
                self.assertIn(f'<link rel="canonical" href="{build.HOME}{path}">', page)
                self.assertIn(f'<meta property="og:url" content="{build.HOME}{path}">', page)
                self.assertIn(f'content="{words[code]["locale"]}"', page)
                self.assertEqual('class="notice"' in page, code not in in_game)
                self.assertEqual('location.replace(' in page, code == 'en')
                for target, landing in {**paths, 'x-default': ''}.items():
                    self.assertIn(f'<link rel="alternate" hreflang="{target}" href="{build.HOME}{landing}">', page)
                for other, landing in paths.items():
                    href = ('../' if path else '') + landing or './'
                    current = ' aria-current="page"' if other == code else ''
                    self.assertEqual(page.count(f'<a lang="{other}" hreflang="{other}" href="{href}"{current}>'), 2)
                for field in ('id', 'src', 'srcset', 'data-src', 'value'):
                    pattern = fr' {field}="([^"]*)"'
                    self.assertEqual(re.findall(pattern, english), re.findall(pattern, page.replace('../', '')), field)

    def test_missing_words_use_english_and_name_each_page_and_key(self):
        english = json.loads((site.ROOT / 'game/text/site.en.json').read_text())
        english['future'] = 'Bread & butter'
        partial = dict(english, intro='Bonjour', future='  ')
        del partial['controls.ios_open']
        german = dict(english)
        del german['future']
        self.write(self.folder / 'game/text', {'site.en.json': json.dumps(english), 'site.fr.json': json.dumps(partial), 'site.de.json': json.dumps(german)})
        self.write(self.folder / 'web', {'index.html': '@@intro@@|@@future@@|@@CONTROLS@@', 'language.js': ''})
        with mock.patch.object(site, 'ROOT', self.folder), mock.patch('sys.stderr', new_callable=io.StringIO) as notes:
            site.homes(self.site, '3.0.0')
        self.assertIn('site.de.json uses English for future', notes.getvalue())
        self.assertIn('site.fr.json uses English for controls.ios_open, future', notes.getvalue())
        intro, future, controls = (self.site / 'fr/index.html').read_text().split('|')
        self.assertEqual((intro, future), ('Bonjour', 'Bread &amp; butter'))
        self.assertEqual(json.loads(controls)['ios_open'], english['controls.ios_open'])

    def test_language_note_follows_the_game(self):
        for enabled in (False, True):
            with mock.patch.object(build, 'translations', return_value=[mock.Mock(path=Path('ja.po'), field=lambda key: '日本語')] if enabled else []):
                site.homes(self.site, '3.0.0')
            page = (self.site / 'ja/index.html').read_text()
            self.assertEqual('class="notice"' in page, not enabled)
            self.assertEqual('English、日本語' in page, enabled)

    def test_everything_in_media_is_shown(self):
        text = ''.join((site.ROOT / name).read_text() for name in ('web/index.html', 'web/home.js', 'web/world.js', 'README.md'))
        shown = [re.escape(name) for name in re.findall(r'media/([^"\'`\s]+)', text)] + [f'{shot}\\.webp' for shot in site.SHOTS]
        shown.extend(re.escape(f'linux/{name}.png') for name in build.LINUX_SHOTS)
        shown = [re.compile(re.sub(r'\\\$\\\{\w+\\\}', r'[\\w-]*', name)) for name in shown]
        media = site.ROOT / 'web/media'
        files = {path.relative_to(media).as_posix() for path in media.rglob('*') if path.is_file()}
        files.remove('filmed.json')
        filmed = json.loads((media / 'filmed.json').read_text())
        self.assertEqual(files, filmed.keys())
        for file in files:
            with self.subTest(file=file):
                self.assertRegex(filmed[file], r'^[0-9a-f]{40}$')
                self.assertTrue(any(name.fullmatch(file) for name in shown))


if __name__ == '__main__':
    unittest.main()
