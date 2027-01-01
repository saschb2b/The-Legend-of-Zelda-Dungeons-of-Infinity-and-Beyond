"""What the pages in web/ tell Umami, in a real browser (website.html)."""
import http.server
import json
import re
import shutil
import subprocess
import tempfile
import threading
import unittest
from pathlib import Path
from unittest import mock

from platforms import site

WEB = Path(__file__).resolve().parents[2] / 'web'
BROWSER = next(filter(None, map(shutil.which, ('google-chrome', 'chromium', 'chromium-browser'))), None)
EAR = Path(__file__).with_name('umami.js')


def with_ear(page):
    """A page whose scripts tell umami.js what they would tell Umami."""
    return page.replace(b'<head>', b'<head><script src="/umami.js"></script>', 1)


class Request(http.server.SimpleHTTPRequestHandler):
    """The website as it lies here. It keeps what it would tell Umami, and nothing outside is asked for. As /elsewhere.html it is on
    another address than the one that Umami counts."""

    def __init__(self, *args):
        super().__init__(*args, directory=WEB)

    def log_message(self, *_):
        pass

    def do_GET(self):
        path, _, search = self.path.partition('?')
        # A browser may cancel these requests as soon as the test opens another page or closes the trailer.
        if path.startswith('/nobody/embed/'):
            return self.answer(b'<!doctype html>', 'text/html')
        if path == '/favicon.ico':
            return self.answer(b'', 'image/x-icon')
        file = {'/umami.js': EAR, '/test.html': Path(__file__).with_name('website.html')}.get(path, WEB / path[1:])
        if path == '/elsewhere.html':
            file = self.server.pages / 'index.html'
        elif path.endswith(('/', '/index.html')):
            file = self.server.pages / path[1:].removesuffix('index.html') / 'index.html'
        if not file.is_file():
            return self.send_error(404)
        data = re.sub(rb'https://(api\.github|www\.youtube-nocookie)\.com', b'/nobody', file.read_bytes()).replace(b'@@VERSION@@', b'1.2.3-beta.4')
        if path == '/test.html' and self.server.language == 'ja':
            data = data.replace(b'/index.html?from=here', b'/ja/index.html?from=here')
        if file.name == 'index.html':
            data = with_ear(data)
            if search == 'packages=withdrawn':
                data = data.replace(b'data-cia="1.2.3-beta.4"', b'data-cia="4.0.0"')
        if path == '/elsewhere.html':
            data = data.replace(b'"statistics.js"', b'"statistics.js?elsewhere"')
        if path == '/statistics.js' and search != 'elsewhere':
            data = data.replace(b"'saschb2b.github.io'", b"'127.0.0.1'")
        self.answer(data, self.guess_type(file))

    def do_POST(self):
        self.server.results = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        self.answer(b'', 'text/plain')
        self.server.done.set()

    def answer(self, data, kind):
        self.send_response(200)
        self.send_header('Content-Type', kind)
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        try:
            self.wfile.write(data)
        except (BrokenPipeError, ConnectionResetError):
            pass  # the browser has left the page while a film was loading


class WebsiteTests(unittest.TestCase):
    def test_all_scripts_are_ours(self):
        """The saves in the browser belong to every page of this address, so nobody else has a script on any of them. The first one listens to the others."""
        pages = self.homes()
        for page in (*pages.rglob('*.html'), *(path for path in WEB.rglob('*.html') if path != WEB / 'index.html'), *(WEB.parent / 'platforms/browser').glob('*.html')):
            scripts = re.findall(r'<script[^>]* src=[^>]*>', page.read_text())
            with self.subTest(page.name):
                self.assertTrue(all(re.search(r' defer src="(?:\.\./)?[\w.]+(\?@@HASH@@)?"', script) for script in scripts), scripts)
                self.assertTrue(not scripts or 'statistics.js' in scripts[0], scripts)

    def homes(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        with mock.patch.dict('os.environ', CIA_VERSION='1.2.3-beta.4'):
            site.homes(Path(folder.name), '1.2.3-beta.4')
        return Path(folder.name)

    @unittest.skipUnless(BROWSER, 'needs Chrome or Chromium')
    def test_the_home_page_in_a_browser(self):
        pages = self.homes()
        for language in ('en', 'ja'):
            with self.subTest(language=language):
                self.in_browser(pages, language)

    def in_browser(self, pages, language):
        server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Request)
        server.pages, server.language = pages, language
        server.results, server.done = None, threading.Event()
        self.addCleanup(server.server_close)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as profile:
            browser = subprocess.Popen([BROWSER, '--headless=new', '--password-store=basic', '--no-first-run', '--no-sandbox', f'--user-data-dir={profile}',
                                        f'http://127.0.0.1:{server.server_port}/test.html'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            try:
                self.assertTrue(server.done.wait(60), 'the browser did not finish')
            finally:
                browser.terminate()
                browser.wait()
                server.shutdown()
        self.assertTrue(server.results)
        for what, (told, should) in server.results.items():
            with self.subTest(what):
                self.assertEqual(told, should)


if __name__ == '__main__':
    unittest.main()
