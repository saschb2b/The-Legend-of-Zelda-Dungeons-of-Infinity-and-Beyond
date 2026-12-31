"""The page that brings the game into a browser, in a real browser (tests/platforms/web.html)."""
import gzip
import hashlib
import http.server
import json
import os
import re
import shutil
import subprocess
import tempfile
import threading
import time
import unittest
from pathlib import Path
from unittest.mock import patch

from platforms import build
from tests.host.test_website import EAR, with_ear

BROWSER = next(filter(None, map(shutil.which, ('google-chrome', 'chromium', 'chromium-browser'))), None)
HALF = 1 << 20
PROGRAM = '''(() => {
  const files = new Map();
  Module.FS = {mkdirTree() {}, writeFile(name, bytes) { files.set(name, bytes); }, syncfs() {}};
  Module.callMain = args => {
    window.early = args;
    (function look() { Module.isLoading ? requestAnimationFrame(look) : window.started = {args, files}; })();  // as App::frame()
  };
  setTimeout(() => Module.onRuntimeInitialized());
})();'''
COMPILER = shutil.which('c++')
PLAYERS = build.ROOT / 'engine/tests/players/3.0.0-beta.1/players'
# Pages of many sizes, and the four edges of each button that the program draws on its own pages there, and whether it is round. First with L and R in the
# corners, as for somebody who has put something on them, then as the game has them for all others: there a page shows no STATUS
BUTTONS = '''
#include <cstdio>
#include "system/touch_controls.h"

int main() {
    beyond::TouchControls touch;
    for (int all = 1; all >= 0; all--) for (int width = 320; width <= 1360; width += 40) {
        touch.use_shoulders(all);
        for (int height = 320; height <= 1360; height += 40) {
            beyond::TouchScreen screen;
            screen.width = width;
            screen.height = height;
            touch.set_screen(screen);
            std::printf("%d %d", width, height);
            for (int i = 0; i < beyond::TouchControls::kControls; i++) {
                if (!all && i == beyond::TouchControls::kStatus) {
                    std::printf(" 0 0 0 0 0");
                    continue;
                }
                const auto& one = touch.shape(static_cast<beyond::TouchControls::Control>(i), beyond::TouchControls::kPage);
                std::printf(" %g %g %g %g %d", one.x, one.y, one.x + one.width, one.y + one.height, one.round);
            }
            std::puts("");
        }
    }
}'''


def small_original():
    """Files at places like those of the real one: some before the middle, one across it, and more behind the last of them."""
    data = os.urandom(HALF * 2)
    places = {'audiogroup1.dat': (89, 5000), 'audiogroup2.dat': (6000, 200000), 'data/data_d': (400000, 100000),
              'data/data_r': (600000, 700000), 'game.droid': (1300047, 200000), 'options.ini': (1500100, 1962)}
    return data, {name: (start, size, hashlib.sha256(data[start:start + size]).hexdigest()) for name, (start, size) in places.items()}


def buttons(folder):
    if not COMPILER:
        return []
    engine = build.ROOT / 'engine'
    subprocess.run([COMPILER, '-std=c++17', '-I', engine, '-o', folder / 'buttons', '-x', 'c++', '-', *(engine / 'system' / name for name in ('touch_controls.cpp', 'touch_places.cpp', 'touch_layout.cpp'))],
                   input=BUTTONS, text=True, check=True)
    lines = subprocess.run([folder / 'buttons'], capture_output=True, text=True, check=True).stdout.splitlines()
    return [list(map(float, line.split())) for line in lines]


class Server(http.server.ThreadingHTTPServer):
    def __init__(self, site, newer):
        super().__init__(('127.0.0.1', 0), Request)
        self.site, self.newer, self.fault, self.requests, self.broken = site, newer, 'none', [], set()
        self.data, self.files = small_original()
        self.results, self.done, self.buttons = None, threading.Event(), []

    def handle_error(self, request, client_address):
        pass  # the page breaks off what it no longer needs


class Request(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def answer(self, status, data, keep='no-store', **headers):
        self.send_response(status)
        for name, value in {'Content-Length': len(data), 'Cache-Control': keep, **headers}.items():
            self.send_header(name.replace('_', '-'), str(value))
        self.end_headers()
        if self.command != 'HEAD':
            self.wfile.write(data)

    def do_HEAD(self):
        self.do_GET()

    def do_POST(self):
        self.server.results = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        self.answer(200, b'')
        self.server.done.set()

    def do_GET(self):
        path = self.path.split('?')[0]
        if path.startswith('/control/'):
            self.control(path[len('/control/'):])
        elif path.startswith('/original/'):
            self.original(path[-3:])
        elif path == '/test.html':
            self.answer(200, (Path(__file__).parent / 'web.html').read_bytes(), Content_Type='text/html')
        elif self.server.fault == 'off':
            self.close_connection = True
            self.connection.close()
        elif path == '/umami.js':
            self.answer(200, EAR.read_bytes(), Content_Type='text/javascript')
        else:
            _, place, name = path.split('/', 2)
            site = self.server.newer if self.server.fault == 'newer' else self.server.site
            if place == 'beta' and self.server.fault != 'beta-1':
                site = build.ROOT / 'web/beta'
            file = site / (name or 'index.html')
            if not file.is_file():
                return self.answer(404, b'')
            data = file.read_bytes()
            if file.name == 'index.html':
                data = with_ear(data)
                if self.server.fault == 'home-screen':
                    data = data.replace(b'<head>', b'<head><script>Object.defineProperty(navigator, "standalone", {value:true})</script>')
            if file.name == 'statistics.js':
                data = data.replace(b"'saschb2b.github.io'", b"'127.0.0.1'")
            if file.name == 'page.css':
                data = data.replace(b'(any-pointer:coarse)', b' all')  # as on a touch screen
            # GitHub's server lets a browser keep everything for ten minutes
            self.answer(200, data, 'max-age=600' if self.server.fault == 'keep' else 'no-store', Content_Type=self.guess_type(str(file)))

    def control(self, what):
        if what.startswith('fault/'):
            self.server.fault, self.server.requests, self.server.broken = what[6:], [], set()
        answer = {'files': {name: hash for name, (_, _, hash) in self.server.files.items()}, 'requests': self.server.requests,
                  'buttons': self.server.buttons, 'players': PLAYERS.read_bytes().decode()}.get(what)
        self.answer(200, json.dumps(answer).encode(), Content_Type='application/json')

    def original(self, part):
        fault, asked = self.server.fault, self.headers.get('Range')
        self.server.requests.append(f'{self.command} {part} {asked or "all"}')
        if part == 'new':
            raw = bytes(13) + self.server.data
            return self.answer(200, gzip.compress(bytes(len(raw)) if fault == 'fallback-both' else raw))
        if fault == 'fallback-404':
            return self.answer(404, b'')
        data = self.server.data[:HALF] if part == '001' else self.server.data[HALF:]
        times = len([line for line in self.server.requests if part in line])
        if fault == 'gone' or fault == 'half' and part == '002':
            time.sleep(0.3 if fault == 'half' else 0)
            return self.answer(404, b'')
        if fault == 'busy-20' and times == 1:
            return self.answer(429, b'', Retry_After=20)
        if fault == 'always-busy' or fault == 'busy' and (2 <= times <= 6 if part == '001' else times <= 5):  # the first half breaks off before that
            return self.answer(503 if part == '001' else 429, b'')
        if fault in ('fallback-wrong', 'fallback-both'):
            data = bytes(len(data))
        if fault == 'other':
            data = data[:-1000] if part == '002' else bytes(len(data))
        if asked and fault == 'breaks-refuses':
            self.connection.close()
            return
        if self.command == 'GET' and (fault.startswith('breaks') or fault == 'busy' and part == '001') and part not in self.server.broken:
            self.server.broken.add(part)
            self.send_response(200)
            self.send_header('Content-Length', str(len(data)))
            self.end_headers()
            self.wfile.write(data[:300000])
            time.sleep(0.5)  # so that the page has taken it
            self.close_connection = True
            return
        start = int(re.fullmatch(r'bytes=(\d+)-', asked)[1]) if asked and fault != 'breaks-whole' else 0
        if self.command == 'GET' and fault in ('trickles', 'half'):
            self.send_response(206 if start else 200)
            self.send_header('Content-Length', str(len(data) - start))
            self.end_headers()
            few = 10 if fault == 'trickles' else 10000
            for at in range(start, start + 100 * few, few):  # the page breaks it off
                self.wfile.write(data[at:at + few])
                time.sleep(0.05)
            return
        self.answer(206 if start else 200, data[start:])


@unittest.skipUnless(BROWSER, 'needs Chrome or Chromium')
class PageTests(unittest.TestCase):
    def test_the_page_in_a_browser(self):
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder)
            pages = []
            for version, pack in (('0.1.0', 'a pack'), ('0.2.0', 'a newer pack')):
                for name, text in {'beyond.js': PROGRAM, 'beyond.wasm': 'wasm', 'speaker.wasm': 'speaker', 'beyond.pack': pack}.items():
                    (folder / name).write_text(text)
                with patch('builtins.print'):
                    pages.append(build.web(version, folder / 'beyond.js', folder / version))
            server = Server(*pages)
            server.buttons = buttons(folder)
            table = {'address': '/original/', 'half': HALF, 'size': len(server.data), 'files': server.files}
            second = {'address': '/original/new', 'size': len(server.data) + 10000,
                      'starts': [start + 13 for start, _, _ in server.files.values()], 'game': server.files['game.droid'][1:]}
            for page in pages:
                (page / 'original.js').write_text(f'const ORIGINAL = {json.dumps(table)};\n'
                                                   f'if (location.search === "?fallback") ORIGINAL.second = {json.dumps(second)};')
            self.addCleanup(server.server_close)
            threading.Thread(target=server.serve_forever, daemon=True).start()
            browser = subprocess.Popen([BROWSER, '--headless=new', '--password-store=basic', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--no-first-run',
                                        '--no-sandbox', f'--user-data-dir={folder / "profile"}', f'http://127.0.0.1:{server.server_port}/test.html'],
                                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            try:
                self.assertTrue(server.done.wait(120), 'the browser did not finish')
            finally:
                browser.terminate()
                browser.wait()
                server.shutdown()
            for name, problem in server.results.items():
                with self.subTest(name):
                    self.assertEqual(problem, '')

    def test_the_real_table_fits_the_original(self):
        """Needs the player's own copy: BEYOND_ORIGINAL=FOLDER, with zeldadoi.port in it"""
        if 'BEYOND_ORIGINAL' not in os.environ:
            self.skipTest('no original')
        text = (build.HERE / 'browser/original.js').read_text()
        data = Path(os.environ['BEYOND_ORIGINAL'], 'zeldadoi.port').read_bytes()
        self.assertEqual(int(re.search(r'size: (\d+)', text)[1]), len(data))
        entries = re.findall(r"'([\w./]+)': \[(\d+), (\d+), '(\w{64})'\]", text)
        self.assertEqual(len(entries), 5)
        self.assertFalse(any(name.startswith('data/data_') for name, *_ in entries))
        for name, start, size, sha256 in entries:
            with self.subTest(name):
                self.assertEqual(hashlib.sha256(data[int(start):int(start) + int(size)]).hexdigest(), sha256)


if __name__ == '__main__':
    unittest.main()
