#!/usr/bin/env python3
"""Serves the game for the browser to this PC and to phones in the same network.

  python3 platforms/serve.py [FOLDER]

Browsers give a page what the game needs, such as the check of the original, only from this PC itself or over https. So phones get https with a
certificate that is made here, and warn about it once.
"""
import argparse
import functools
import http.server
import socket
import ssl
import subprocess
import threading
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CERTIFICATE = ROOT / '.build/serve.pem'  # with its key


class Request(http.server.SimpleHTTPRequestHandler):
    def do_GET(self):
        if self.path != '/' or self.headers.get('Sec-Fetch-Mode') != 'navigate':  # the page keeps itself for a start without a network
            return super().do_GET()
        self.send_response(302)
        self.send_header('Location', '/?option=--time')  # so the page tells at the end how fast the game was
        self.end_headers()

    def end_headers(self):
        self.send_header('Cache-Control', 'no-cache')
        super().end_headers()

    def log_message(self, *_):
        pass


def own_address():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        probe.connect(('192.0.2.1', 9))  # nothing is sent, but the system chooses the network
        return probe.getsockname()[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('folder', nargs='?', type=Path, default=ROOT / 'dist/web')
    parser.add_argument('--port', type=int, default=8000, help='for this PC. Phones have the next one')
    args = parser.parse_args()
    if not (args.folder / 'index.html').is_file():
        parser.error(f'there is no page in {args.folder}. python3 platforms/build.py web makes it')
    if not CERTIFICATE.exists():
        CERTIFICATE.parent.mkdir(exist_ok=True)
        subprocess.run(['openssl', 'req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-days', '365', '-subj', '/CN=Dungeons of Infinity and Beyond',
                        '-keyout', str(CERTIFICATE), '-out', str(CERTIFICATE)], check=True, stderr=subprocess.DEVNULL)
    request = functools.partial(Request, directory=args.folder)
    here = http.server.ThreadingHTTPServer(('127.0.0.1', args.port), request)
    phones = http.server.ThreadingHTTPServer(('', args.port + 1), request)
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(CERTIFICATE)
    phones.socket = context.wrap_socket(phones.socket, server_side=True, do_handshake_on_connect=False)
    print(f'On this PC:  http://localhost:{args.port}\nOn a phone:  https://{own_address()}:{args.port + 1}\nCtrl+C ends it.', flush=True)
    threading.Thread(target=here.serve_forever, daemon=True).start()
    try:
        phones.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == '__main__':
    main()
