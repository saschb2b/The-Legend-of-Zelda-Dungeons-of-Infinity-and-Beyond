#!/usr/bin/env python3
"""A server that does wrong whatever a server can do wrong, for the tests of system/download and of what is built on it.

bad_server.py FOLDER    gives the files of FOLDER until its standard input ends. It first writes one line of JSON: the addresses `https`,
                        `http` and `tomorrow` (with a certificate that begins tomorrow), and `certificate`, the file that a client has to trust.

The address says what goes wrong: https://localhost:PORT/WRONG/WRONG/…/FILE with any of these for WRONG:

    slow=N       sends N bytes a second
    cut=N        ends the connection after N bytes. cut=N:3 only the first three times that somebody asks for this address
    down=S       ends every connection without an answer, for S seconds after the first
    error=N      answers with this number, 404 for example
    page         a page of HTML with 200, as a hotel's network does it
    circle       leads back to itself
    away         leads to the rest of the address
    plain        leads to the rest of the address on the server without encryption
    whole        begins at 0 whatever was asked for
    short=N      leaves out the last N bytes and says so
    long=N       has N bytes more
    unknown      does not say how much it is
    silent       never answers
    stall=N      sends N bytes and then nothing any more
    changed=N    another byte at this place

Whoever sends something there gets the same answers. What it was is in `sent`.
"""
import json
import re
import shutil
import ssl
import subprocess
import sys
import tempfile
import threading
import time
from datetime import datetime, timedelta, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

PIECE = 16384

# Before a command: no file that it writes gets longer than 1 MB, as if the disk was full then.
FULL_DISK = ['sh', '-c', 'trap "" XFSZ; ulimit -f 2048; exec "$@"', 'sh']


class Answer(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def log_message(self, *_):
        pass

    def do_POST(self):
        body = self.rfile.read(int(self.headers.get('Content-Length', 0))).decode()
        with self.server.lock:
            self.server.sent.append((self.path, dict(self.headers), body))
        self.do_GET()

    def do_GET(self):
        self.close_connection = True
        *words, name = self.path.strip('/').split('/')
        wrong = dict(word.partition('=')[::2] for word in words)
        with self.server.lock:
            self.server.asked.append((self.path, self.headers.get('Range', ''), self.headers.get('User-Agent', '')))
            times = self.server.counts[self.path] = self.server.counts.get(self.path, 0) + 1
            since = time.monotonic() - self.server.first.setdefault(self.path, time.monotonic())
        if 'silent' in wrong:
            return self.wait()
        if 'down' in wrong and since < float(wrong['down']):
            return None
        rest = '/' + '/'.join(words[1:] + [name])
        if words and words[0] == 'circle':
            return self.lead(self.path)
        if words and words[0] == 'away':
            return self.lead(rest)
        if words and words[0] == 'plain':
            return self.lead(self.server.addresses['http'] + rest)
        if 'error' in wrong:
            return self.send(int(wrong['error']), b'<html>There is no such thing here.</html>', {})
        if 'page' in wrong:
            return self.send(200, b'<html>Welcome to this hotel. Please log in.</html>', {})
        file = self.server.folder / name
        if '..' in name or not file.is_file():
            return self.send(404, b'<html>Not found.</html>', {})
        return self.send_file(file.read_bytes(), wrong, times)

    def send_file(self, contents, wrong, times):
        if 'short' in wrong:
            contents = contents[:-int(wrong['short'])]
        if 'long' in wrong:
            contents += b'?' * int(wrong['long'])
        if 'changed' in wrong:
            place = int(wrong['changed'])
            contents = contents[:place] + bytes([contents[place] ^ 1]) + contents[place + 1:]
        first, code, headers = 0, 200, {}
        asked = re.fullmatch(r'bytes=(\d+)-', self.headers.get('Range', ''))
        if asked and 'whole' not in wrong:
            first, code = int(asked[1]), 206
            if first >= len(contents):
                return self.send(416, b'', {'Content-Range': f'bytes */{len(contents)}'})
            headers = {'Content-Range': f'bytes {first}-{len(contents) - 1}/{len(contents)}'}
        return self.send(code, contents[first:], headers, wrong, times)

    def lead(self, to):
        self.send(302, b'', {'Location': to})

    def wait(self):
        while not self.server.ended.wait(1):
            pass

    def send(self, code, contents, headers, wrong=None, times=1):
        wrong = wrong or {}
        self.send_response(code)
        for name, value in headers.items():
            self.send_header(name, value)
        if 'unknown' not in wrong:
            self.send_header('Content-Length', str(len(contents)))
        self.send_header('Connection', 'close')
        self.end_headers()
        cut, _, first_times = wrong.get('cut', '').partition(':')
        if cut and (not first_times or times <= int(first_times)):
            contents = contents[:int(cut)]
        stalls = 'stall' in wrong
        if stalls:
            contents = contents[:int(wrong['stall'])]
        speed = float(wrong.get('slow', 0))
        begin = time.monotonic()
        try:
            for at in range(0, len(contents), PIECE):
                self.wfile.write(contents[at:at + PIECE])
                late = at / speed - (time.monotonic() - begin) if speed else 0
                if late > 0:
                    time.sleep(late)
            if stalls:
                self.wait()
        except OSError:
            pass  # the client has gone


class Server(ThreadingHTTPServer):
    daemon_threads = True

    def handle_error(self, *_):
        pass


AUTHORITY = """
[ca]
default_ca = own
[own]
dir = {folder}
database = {folder}/{name}.txt
new_certs_dir = {folder}
serial = {folder}/{name}.serial
default_md = sha256
policy = any
x509_extensions = names
unique_subject = no
[any]
commonName = supplied
[names]
subjectAltName = DNS:localhost,IP:127.0.0.1
basicConstraints = critical,CA:true
"""


def make_certificate(folder, name, first_day):
    """For localhost, valid for a month from `first_day` on. Gives the files of certificate and key."""
    certificate, key, request, settings = (folder / f'{name}.{end}' for end in ('pem', 'key', 'request', 'settings'))
    settings.write_text(AUTHORITY.format(folder=folder, name=name))
    (folder / f'{name}.txt').write_text('')
    (folder / f'{name}.serial').write_text(f'{int(time.time() * 1000):016X}\n')
    first, last = (day.strftime('%Y%m%d%H%M%SZ') for day in (first_day, first_day + timedelta(days=30)))
    for command in (['req', '-new', '-newkey', 'rsa:2048', '-nodes', '-keyout', key, '-out', request, '-subj', '/CN=localhost'],
                    ['ca', '-batch', '-selfsign', '-notext', '-config', settings, '-keyfile', key, '-in', request, '-out', certificate,
                     '-startdate', first, '-enddate', last]):
        subprocess.run(['openssl', *command], check=True, capture_output=True)
    return certificate, key


class BadServer:
    """Use it with `with`. `addresses` are those of the three servers, `asked` what was asked for: address, range, name of the client, and
    `sent` what was sent there: address, headers, text."""

    def __init__(self, folder):
        self.folder = Path(folder)

    def __enter__(self):
        self.keep = Path(tempfile.mkdtemp())
        now = datetime.now(timezone.utc)
        self.servers, self.addresses, self.asked, self.sent = [], {}, [], []
        for name, first_day in [('http', None), ('https', now - timedelta(days=1)), ('tomorrow', now + timedelta(days=1))]:
            server = Server(('127.0.0.1', 0), Answer)
            server.folder, server.addresses, server.asked, server.sent = self.folder, self.addresses, self.asked, self.sent
            server.counts, server.first, server.lock, server.ended = {}, {}, threading.Lock(), threading.Event()
            if first_day:
                files = make_certificate(self.keep, name, first_day)
                context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
                context.load_cert_chain(*files)
                server.socket = context.wrap_socket(server.socket, server_side=True, do_handshake_on_connect=False)
            self.addresses[name] = f'{"https://localhost" if first_day else "http://127.0.0.1"}:{server.server_address[1]}'
            threading.Thread(target=server.serve_forever, daemon=True).start()
            self.servers.append(server)
        self.certificate = self.keep / 'trusted.pem'
        self.certificate.write_bytes(b''.join((self.keep / f'{name}.pem').read_bytes() for name in ('https', 'tomorrow')))
        return self

    def __exit__(self, *_):
        for server in self.servers:
            server.ended.set()
            server.shutdown()
            server.server_close()
        shutil.rmtree(self.keep, ignore_errors=True)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__.strip())
    with BadServer(sys.argv[1]) as server:
        print(json.dumps(dict(server.addresses, certificate=str(server.certificate))), flush=True)
        sys.stdin.read()


if __name__ == '__main__':
    main()
