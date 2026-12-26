"""The website that platforms/site.py puts together."""
import json
import re
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from platforms import build, site

HERE = re.compile(r'''(?:(?:src|srcset|href)="|url\(|['`])((?:\.\./)*(?:media|fonts)/[^"')`?]*|(?:\.\./)*[\w-]+\.(?:css|js|svg))''')
FILES = {f'{build.NAME}-{file}' for file in ('Android.apk', 'Linux.AppImage', 'macOS.dmg', 'PortMaster.zip', 'Switch.nro', 'Windows-Setup.exe')}


class SiteTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        self.site = self.folder / 'site'
        self.game = self.folder / 'game'
        self.write(self.game, {'index.html': 'The game', 'licenses.txt': 'Its licences'})

    def write(self, folder, files):
        for name, text in files.items():
            (folder / name).parent.mkdir(parents=True, exist_ok=True)
            (folder / name).write_text(text)

    def test_the_game_lies_beside_the_pages(self):
        self.write(self.folder / 'web', {'index.html': 'Version @@VERSION@@', 'play/switch.html': 'Not yet'})
        self.write(self.site, {'old.html': 'From the last time'})
        with mock.patch.object(site, 'ROOT', self.folder):
            site.stage(self.site, '3.0.0-beta.2', self.game)
        self.assertEqual({str(file.relative_to(self.site)): file.read_text() for file in self.site.rglob('*') if file.is_file()}, {
            'index.html': 'Version 3.0.0-beta.2', 'play/index.html': 'The game', 'play/licenses.txt': 'Its licences', 'play/switch.html': 'Not yet'})

    def test_the_stores_for_iphones_find_the_app(self):
        """What they compare with the app stands in its Info.plist, see test_packages.py."""
        app = self.folder / f'{build.NAME}-iOS.ipa'
        app.write_text('The app')
        site.stage(self.site, '3.0.0-beta.4', self.game, app)
        about = json.loads((self.site / 'altstore.json').read_text())['apps'][0]
        newest = about['versions'][0]
        self.assertEqual((about['bundleIdentifier'], newest['version'], newest['buildVersion'], newest['size']), (build.PACKAGE, '3.0.0-beta.4', '3000004', 7))
        self.assertTrue(newest['downloadURL'].endswith(f'/releases/download/v3.0.0-beta.4/{app.name}'))
        self.assertEqual({name: about[name] for name in ('version', 'downloadURL', 'size')}, {name: newest[name] for name in ('version', 'downloadURL', 'size')})
        for picture in [shot['imageURL'] for shot in about['screenshots']] + [json.loads((self.site / 'altstore.json').read_text())['headerURL']]:
            self.assertTrue((self.site / picture.removeprefix(build.HOME)).is_file(), picture)

    def test_the_home_page_leads_to_files_that_a_release_has(self):
        text = (site.ROOT / 'web/home.js').read_text()
        named = {f'{build.NAME}-{file}' for file in re.findall(r"own\('([\w.-]+)'\)", text)}
        self.assertEqual(named, FILES)
        self.assertEqual({file.replace('@@VERSION@@', '') for file in re.findall(r'[\w-]+\.(?:zip|apk|exe|dmg|AppImage|nro)\b', (site.ROOT / 'web/index.html').read_text())} - FILES, set())

    def test_everything_that_the_pages_show_is_there(self):
        site.stage(self.site, '3.0.0', self.game)
        for name in ('index.html', 'home.css', 'home.js', 'play/switch.html'):
            text = (self.site / name).read_text()
            self.assertNotIn('@@', text)
            for reference in set(HERE.findall(text)):
                with self.subTest(file=name, reference=reference):
                    folder = (self.site / name).parent
                    while reference.startswith('../'):
                        folder, reference = folder.parent, reference[3:]
                    self.assertTrue(any(folder.glob(re.sub(r'\$\{\w+\}', '*', reference))))

    def test_everything_in_media_is_shown(self):
        text = ''.join((site.ROOT / 'web' / name).read_text() for name in ('index.html', 'home.js'))
        shown = [re.escape(name) for name in re.findall(r'media/([^"\'`\s]+)', text)]
        shown = [re.compile(re.sub(r'\\\$\\\{\w+\\\}', r'\\w+', name)) for name in shown]
        for file in (site.ROOT / 'web/media').iterdir():
            with self.subTest(file=file.name):
                self.assertTrue(any(name.fullmatch(file.name) for name in shown))


if __name__ == '__main__':
    unittest.main()
