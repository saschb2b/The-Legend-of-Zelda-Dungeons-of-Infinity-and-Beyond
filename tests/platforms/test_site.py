"""The website that platforms/site.py puts together."""
import re
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from platforms import build, site

HERE = re.compile(r'''(?:(?:src|srcset|href)="|url\(|['`])((?:media|fonts|play)/[^"')`?]*|[\w-]+\.(?:css|js|svg))''')

NEW_HOME_PAGE = unittest.skipUnless((site.ROOT / 'web/media').is_dir(), 'the home page is still the old one')
# Some of the website that version 2.2.4 had
OLD = {'index.html': 'The old home page', 'site.css': 'Its looks', 'key.svg': 'A key', 'entrance.png': 'An entrance', 'fonts/cinzel.woff2': 'Letters',
       'play/index.html': '<link href="../site.css"><link href="touch.css"><img src="../key.svg"><a href="licenses.txt">',
       'play/licenses.txt': 'Its licences', 'play/play.js': 'Makes the download', 'play/Beyond.nro': 'Runs on a Switch', 'play/player.js': 'The old player'}


class SiteTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        self.page = self.folder / 'page'
        self.old = self.folder / 'old'
        self.beta = self.folder / 'beta'
        self.write(self.page, {'index.html': 'The game', 'licenses.txt': 'The licences of the game'})
        self.write(self.old, OLD)
        self.write(self.beta, {'index.html': 'The next version'})
        self.site = self.folder / 'site'

    def write(self, folder, files):
        for name, text in files.items():
            (folder / name).parent.mkdir(parents=True, exist_ok=True)
            (folder / name).write_text(text)

    def files(self):
        return {str(file.relative_to(self.site)): file.read_text() for file in self.site.rglob('*') if file.is_file()}

    def test_a_beta_changes_nothing_else_until_a_release_has_the_new_engine(self):
        self.write(self.site, {'old.html': 'From the last time'})
        site.stage(self.site, self.old, self.beta)
        self.assertEqual(self.files(), {**OLD, 'beta/index.html': 'The next version'})

    def test_the_game_takes_the_place_of_the_old_one_except_for_the_switch(self):
        self.write(self.folder / 'web', {'index.html': 'Version @@VERSION@@', 'play/play.js': 'Not this'})
        self.write(self.site, {'old.html': 'From the last time'})
        with mock.patch.object(site, 'ROOT', self.folder):
            site.stage(self.site, self.old, self.beta, '3.0.0', self.page)
        self.assertEqual(self.files(), {
            'index.html': 'Version 3.0.0', 'beta/index.html': 'The next version', 'play/index.html': 'The game', 'play/licenses.txt': 'The licences of the game',
            'play/switch.html': '<link href="switch/site.css"><link href="touch.css"><img src="switch/key.svg"><a href="switch/licenses.txt">',
            'play/play.js': 'Makes the download', 'play/Beyond.nro': 'Runs on a Switch',
            'play/switch/site.css': 'Its looks', 'play/switch/key.svg': 'A key', 'play/switch/entrance.png': 'An entrance',
            'play/switch/fonts/cinzel.woff2': 'Letters', 'play/switch/licenses.txt': 'Its licences'})

    @NEW_HOME_PAGE
    def test_the_home_page_leads_to_files_that_a_release_has(self):
        files = [f'{build.NAME}-{system}.zip' for system in ('Windows', 'Linux', 'macOS')] + ['doi-beyond-installer.apk', '-Patch-Installer.zip']
        text = (site.ROOT / 'web/home.js').read_text() + (site.ROOT / 'web/index.html').read_text()
        named = set(re.findall(r'[\w-]+\.(?:zip|apk)\b', text))
        self.assertTrue(named)
        self.assertEqual([name for name in named if not name.endswith(tuple(files))], [])
        self.assertIn("'play/?download=switch'", text)

    @NEW_HOME_PAGE
    def test_everything_that_the_home_page_shows_is_there(self):
        site.stage(self.site, self.old, self.beta, '3.0.0', self.page)
        for name in ('index.html', 'home.css', 'home.js'):
            text = (self.site / name).read_text()
            self.assertNotIn('@@', text)
            for reference in HERE.findall(text):
                with self.subTest(file=name, reference=reference):
                    self.assertTrue(any(self.site.glob(re.sub(r'\$\{\w+\}', '*', reference))))


if __name__ == '__main__':
    unittest.main()
