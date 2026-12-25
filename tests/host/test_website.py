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

WEB = Path(__file__).resolve().parents[2] / 'web'
BROWSER = next(filter(None, map(shutil.which, ('google-chrome', 'chromium', 'chromium-browser'))), None)
UMAMI = 'https://umami.saschb2b.com/script.js'


class Request(http.server.SimpleHTTPRequestHandler):
    """The website as it lies here. In the place of Umami is a script that keeps what it is told, and nothing outside is asked for."""

    def __init__(self, *args):
        super().__init__(*args, directory=WEB)

    def log_message(self, *_):
        pass

    def do_GET(self):
        if self.path == '/umami.js':
            return self.answer(b'umami = {told: [], track(...event) { this.told.push(event); }};', 'text/javascript')
        file = WEB / self.path[1:] if self.path != '/test.html' else Path(__file__).with_name('website.html')
        if not file.is_file():
            return self.send_error(404)
        data = file.read_bytes().replace(UMAMI.encode(), b'/umami.js').replace(b'https://api.github.com', b'/nobody').replace(b'@@VERSION@@', b'1.2.3')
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
        self.wfile.write(data)


class WebsiteTests(unittest.TestCase):
    def test_nothing_waits_for_umami(self):
        """Scripts run in the order of the page: first the one that listens, then what the page needs, and Umami's behind all of them."""
        for page in ('index.html', 'play/index.html'):
            with self.subTest(page):
                scripts = re.findall(r'<script[^>]*>', (WEB / page).read_text())
                self.assertTrue(all(' defer ' in script for script in scripts))
                self.assertIn('statistics.js', scripts[0])
                self.assertIn(UMAMI, scripts[-1])
                for part in ('data-domains="saschb2b.github.io"', 'data-exclude-hash="true"', 'data-auto-track="false"'):
                    self.assertIn(part, scripts[-1])

    @unittest.skipUnless(BROWSER, 'needs Chrome or Chromium')
    def test_the_home_page_in_a_browser(self):
        server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Request)
        server.results, server.done = None, threading.Event()
        self.addCleanup(server.server_close)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as profile:
            browser = subprocess.Popen([BROWSER, '--headless=new', '--no-first-run', '--no-sandbox', f'--user-data-dir={profile}',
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
