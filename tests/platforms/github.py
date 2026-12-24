#!/usr/bin/env python3
"""Stands in for GitHub with one release of ours, for everything that asks for it: old versions, their installers and the program itself.

  python3 tests/platforms/github.py RELEASE VERSION ORIGINAL CERTIFICATES [PORT]

RELEASE is a folder with the files of the release, VERSION its number, ORIGINAL PortMaster's zeldadoi.zip. Makes a certificate for
github.com, api.github.com and localhost in the folder CERTIFICATES. Who trusts CERTIFICATES/authority.pem and finds this computer under
these names notices no difference. Prints what was asked for.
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


def described(folder, version, host):
    """The release as GitHub's interface describes it, as far as somebody reads it."""
    host = host.removeprefix('api.')
    return {'tag_name': 'v' + version, 'name': version, 'draft': False, 'prerelease': False, 'body': '## A new engine\n\n- Everything is **new**.',
            'html_url': f'https://{host}{DOWNLOAD.replace("download", "tag")}v{version}',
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
        file = None
        if path == ORIGINAL:
            file = server.original
        elif path.startswith(f'{DOWNLOAD}v{server.version}/'):
            file = server.release / Path(path).name
        if path == RELEASES + '/latest':
            data = json.dumps(described(server.release, server.version, self.headers['Host'])).encode()
        elif path == RELEASES:
            data = json.dumps([described(server.release, server.version, self.headers['Host'])]).encode()
        elif file and file.is_file():
            data = file.read_bytes()
        else:
            data = None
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
    if len(sys.argv) < 5:
        raise SystemExit(__doc__)
    release, version, original, folder = Path(sys.argv[1]), sys.argv[2], Path(sys.argv[3]), Path(sys.argv[4])
    certificates(folder)
    server = http.server.ThreadingHTTPServer(('', int(sys.argv[5]) if len(sys.argv) > 5 else 443), Request)
    server.release, server.version, server.original = release, version, original
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(folder / 'server.pem')
    server.socket = context.wrap_socket(server.socket, server_side=True, do_handshake_on_connect=False)
    server.serve_forever()


if __name__ == '__main__':
    main()
