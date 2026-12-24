"""The website that platforms/site.py puts together."""
import re
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from platforms import build, site

HERE = re.compile(r'''(?:(?:src|srcset|href)="|url\(|['`])((?:media|fonts|play)/[^"')`?]*|[\w-]+\.(?:css|js|svg))''')

NEW_HOME_PAGE = unittest.skipUnless((site.ROOT / 'web/media').is_dir(), 'the home page is still the old one')


class SiteTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        self.page = self.folder / 'page'
        self.page.mkdir()
        (self.page / 'index.html').write_text('The game')
        self.site = self.folder / 'site'

    def test_the_game_takes_the_place_of_the_old_one(self):
        (self.folder / 'web/play').mkdir(parents=True)
        (self.folder / 'web/play/play.js').write_text('The old player')
        (self.folder / 'web/index.html').write_text('Version @@VERSION@@')
        self.site.mkdir()
        (self.site / 'old.html').write_text('From the last time')
        with mock.patch.object(site, 'ROOT', self.folder):
            site.stage(self.site, '2.3.0', self.page)
        files = {str(file.relative_to(self.site)): file.read_text() for file in self.site.rglob('*') if file.is_file()}
        self.assertEqual(files, {'index.html': 'Version 2.3.0', 'play/index.html': 'The game'})

    @NEW_HOME_PAGE
    def test_the_home_page_leads_to_files_that_a_release_has(self):
        files = [f'{build.NAME}-{system}.zip' for system in ('Windows', 'Linux', 'macOS')] + ['doi-beyond-installer.apk', '-Patch-Installer.zip']
        text = (site.ROOT / 'web/home.js').read_text() + (site.ROOT / 'web/index.html').read_text()
        named = set(re.findall(r'[\w-]+\.(?:zip|apk)\b', text))
        self.assertTrue(named)
        self.assertEqual([name for name in named if not name.endswith(tuple(files))], [])
        self.assertNotIn('download=switch', text)

    @NEW_HOME_PAGE
    def test_everything_that_the_home_page_shows_is_there(self):
        site.stage(self.site, '2.3.0', self.page)
        for name in ('index.html', 'home.css', 'home.js'):
            text = (self.site / name).read_text()
            self.assertNotIn('@@', text)
            for reference in HERE.findall(text):
                with self.subTest(file=name, reference=reference):
                    self.assertTrue(any(self.site.glob(re.sub(r'\$\{\w+\}', '*', reference))))


if __name__ == '__main__':
    unittest.main()
