#!/usr/bin/env python3
"""Stands in for GitHub with releases of ours, for everything that asks for them: old versions, their installers and the program itself.

  python3 tests/platforms/github.py RELEASES ORIGINAL CERTIFICATES [PORT]

RELEASES has a folder for each release, with its files and its version as the name. 3.0.0-beta.1 is a pre-release. ORIGINAL is PortMaster's
zeldadoi.zip. Makes a certificate for github.com, api.github.com and localhost in the folder CERTIFICATES. Who trusts
CERTIFICATES/authority.pem and finds this computer under these names notices no difference. Prints what was asked for.
"""
import hashlib
import http.server
import json
import re
import ssl
import subprocess
import sys
from pathlib import Path

DOWNLOAD = '/saschb2b/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/releases/download/'
RELEASES = '/repositories/1377115680/releases'
ORIGINAL = '/PortsMaster-MV/PortMaster-MV-New/releases/download/2024-12-03_1532/zeldadoi.zip'
# With everything that the text of a release can have
NOTES = '''<p align="center"><img src="https://github.com/castle.jpg" width="640" alt="A castle in the rain"></p>

<h2 align="center">A new engine</h2>

<p align="center">Everything in {} is <b>new</b>.</p>

---

## ✨ Highlights

### The forest is *deep* now.

<p align="center"><img src="https://github.com/forest.jpg" width="640" alt="A forest"></p>

Trees stand before and behind the hero, see the [guide](https://github.com/guide).

## 🧭 Everything else

<details markdown>
<summary><b>Menus and buttons</b> (2)</summary>

- `Updates` says what is new.
- A hero’s name stays as it is.

</details>

## 🔧 Fixes

- Doors open again.
'''


def order(folder):
    first, _, stage = folder.name.partition('-')
    return [int(number) for number in first.split('.')], not stage, stage


def described(folder, host):
    """A release as GitHub's interface describes it, as far as somebody reads it."""
    host, version = host.removeprefix('api.'), folder.name
    return {'tag_name': 'v' + version, 'name': version, 'draft': False, 'prerelease': '-' in version,
            'body': NOTES.format(version), 'html_url': f'https://{host}{DOWNLOAD.replace("download", "tag")}v{version}',
            'assets': [{'name': file.name, 'state': 'uploaded', 'size': file.stat().st_size,
                        'digest': 'sha256:' + hashlib.sha256(file.read_bytes()).hexdigest(),
                        'browser_download_url': f'https://{host}{DOWNLOAD}v{version}/{file.name}'}
                       for file in sorted(folder.iterdir()) if file.is_file()]}


def certificates(folder):
    folder.mkdir(parents=True, exist_ok=True)
    if (folder / 'server.pem').exists():
        return
    names = folder / 'names'
    names.write_text('subjectAltName=DNS:github.com,DNS:api.github.com,DNS:localhost\n')

    def openssl(*words):
        subprocess.run(['openssl', *words], cwd=folder, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    openssl('req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-days', '30', '-subj', '/CN=Not GitHub', '-keyout', 'authority.key', '-out', 'authority.pem')
    openssl('req', '-newkey', 'rsa:2048', '-nodes', '-subj', '/CN=github.com', '-keyout', 'server.key', '-out', 'server.request')
    openssl('x509', '-req', '-days', '30', '-in', 'server.request', '-CA', 'authority.pem', '-CAkey', 'authority.key', '-CAcreateserial',
            '-extfile', 'names', '-out', 'server.crt')
    (folder / 'server.pem').write_bytes((folder / 'server.key').read_bytes() + (folder / 'server.crt').read_bytes())


class Request(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def log_message(self, *_):
        pass

    def do_HEAD(self):
        self.do_GET()

    def do_GET(self):
        path, server = self.path.split('?')[0], self.server
        data = file = None
        if path == ORIGINAL:
            file = server.original
        elif path.startswith(DOWNLOAD + 'v'):
            file = server.releases / path.removeprefix(DOWNLOAD + 'v')
        elif path in (RELEASES, RELEASES + '/latest'):
            releases = [described(folder, self.headers['Host']) for folder in sorted(server.releases.iterdir(), key=order, reverse=True)]
            data = json.dumps(releases if path == RELEASES else next(one for one in releases if not one['prerelease'])).encode()
        if file and file.is_file():
            data = file.read_bytes()
        asked = re.fullmatch(r'bytes=(\d+)-', self.headers.get('Range', ''))
        start = int(asked[1]) if asked and data else 0
        status = 404 if data is None else 206 if start else 200
        print(self.command, f'https://{self.headers["Host"]}{self.path}', status, flush=True)
        part = (data or b'')[start:]
        self.send_response(status)
        self.send_header('Content-Length', str(len(part)))
        if start:
            self.send_header('Content-Range', f'bytes {start}-{len(data) - 1}/{len(data)}')
        self.end_headers()
        if self.command == 'GET':
            self.wfile.write(part)


def main():
    if len(sys.argv) < 4:
        raise SystemExit(__doc__)
    releases, original, folder = map(Path, sys.argv[1:4])
    certificates(folder)
    server = http.server.ThreadingHTTPServer(('', int(sys.argv[4]) if len(sys.argv) > 4 else 443), Request)
    server.releases, server.original = releases, original
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(folder / 'server.pem')
    server.socket = context.wrap_socket(server.socket, server_side=True, do_handshake_on_connect=False)
    server.serve_forever()


if __name__ == '__main__':
    main()
