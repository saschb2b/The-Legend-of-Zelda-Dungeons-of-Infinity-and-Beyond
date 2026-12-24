#!/usr/bin/env python3
"""Loads from a server that does everything wrong (bad_server.py), with each program that the engine can use for it.

network.py BUILD    BUILD is the folder that CMake built in. Loaders that this computer does not have are left out, and it says so.
network.py --with CERTIFICATE COMMAND…    The same with the loader of another system. COMMAND starts test_system_download there, with
                    Wine for example. The certificate is written to this file, and `ready` beside it when the system trusts it.
"""
import hashlib
import json
import os
import random
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from bad_server import BadServer

SIZE = 3_000_000
mistakes = []


def check(good, what):
    if not good:
        mistakes.append(what)
        print(f'WRONG {what}', flush=True)


class OtherSystem:
    name = 'the other system'

    def __init__(self, command):
        self.command, self.settings = command, os.environ


class Loader:
    """Runs test_system_download in a world where only one program for loading exists."""

    def __init__(self, name, program, server, folder, build):
        self.name, self.build = name, build
        self.path = folder / name
        self.path.mkdir()
        if program:
            (self.path / ('curl' if name == 'curl' else 'wget')).symlink_to(program)
        for other in ('openssl', 'ssl_client'):  # which BusyBox needs for https
            if shutil.which(other):
                (self.path / other).symlink_to(shutil.which(other))
        settings = folder / 'wgetrc'
        settings.write_text(f'ca_certificate = {server.certificate}\n')
        self.settings = dict(os.environ, PATH=str(self.path), CURL_CA_BUNDLE=str(server.certificate), SSL_CERT_FILE=str(server.certificate),
                             WGETRC=str(settings))
        self.command = [str(self.build / 'test_system_download')]

    def load(self, address, first=0, seconds=0, proof='', **settings):
        command = [*self.command, address, str(first), str(seconds), *proof.split()]
        run = subprocess.run(command, env=dict(self.settings, **settings), capture_output=True, timeout=120, text=True, errors='replace')
        if run.returncode != 0:
            return {'problem': f'ended with {run.returncode}: {run.stderr}', 'count': 0, 'size': 0, 'checksum': ''}
        return dict(json.loads(run.stdout), said=run.stderr.strip())


def find_loaders():
    found = {'curl': shutil.which('curl'), 'busybox': shutil.which('busybox'), 'wget': None}
    wget = shutil.which('wget')
    if wget and 'GNU Wget' in subprocess.run([wget, '--version'], capture_output=True, text=True).stdout:
        found['wget'] = wget
    return found


def try_loader(loader, server, contents):
    https, http, tomorrow = (server.addresses[name] for name in ('https', 'http', 'tomorrow'))
    small = loader.name == 'busybox'  # it says less of what went wrong

    def expect(what, address, problem, first=0, size=SIZE, count=None, **more):
        begin = time.monotonic()
        result = loader.load(address, first, **more)
        rest = contents[first:]
        what = f'{loader.name}, {what}'
        check(result['problem'] == problem, f'{what}: "{result["problem"]}" instead of "{problem}". It said: {result.get("said")}')
        wanted = len(rest) if count is None else count
        check(result['count'] == wanted, f'{what}: {result["count"]} bytes instead of {wanted}')
        check(result['checksum'] == hashlib.sha256(rest[:wanted]).hexdigest(), f'{what}: other bytes')
        check(result['size'] == size, f'{what}: it takes the whole for {result["size"]} bytes instead of {size}')
        check(result.get('starting', 0) < 0.1 and result.get('longest', 0) < 0.1, f'{what}: it waited for {result.get("starting")} and {result.get("longest")} s')
        return time.monotonic() - begin

    expect('a good server', f'{https}/file', 'none')
    expect('this computer without https', f'{http}/file', 'none')
    expect('from the middle', f'{https}/file', 'none', first=1_234_567)
    expect('from the middle, but the server begins at 0', f'{https}/whole/file', 'none', first=1_234_567)
    expect('the last byte', f'{https}/file', 'none', first=SIZE - 1)
    expect('led to another address', f'{https}/away/away/file', 'none')
    expect('led from the middle', f'{https}/away/file', 'none', first=2_000_000)
    expect('nobody says how much it is', f'{http}/unknown/file', 'none', size=0)
    expect('the first byte is taken late', f'{https}/file', 'none', seconds=2)
    expect('led in a circle', f'{https}/circle/file', 'not there', size=0, count=0)
    expect('led away from https', f'{https}/plain/file', 'not there', size=0, count=0)
    expect('404', f'{https}/error=404/file', 'not there', size=0, count=0)
    expect('500', f'{https}/error=500/file', 'not there', size=0, count=0)
    expect('broken off', f'{https}/cut=500000/file', 'broken off', count=500_000)
    expect('broken off after the middle', f'{https}/cut=5/file', 'broken off', first=0 if small else 1_000_000, count=5)
    for proof, proven in (('', not small), ('any', False)):
        result = loader.load(f'{https}/file', proof=proof)
        check(result['problem'] == 'none' and result['proven'] == proven, f'{loader.name}: whether it proves who answers: {result}')
    expect('a certificate of tomorrow that need not be right', f'{tomorrow}/file', 'none', proof='any')
    expect('the same from the middle, led to another address', f'{tomorrow}/away/file', 'none', first=2_000_000, proof='any')
    expect('led away from https without a proof', f'{tomorrow}/plain/file', 'not there', size=0, count=0, proof='any')
    if small:  # it takes any certificate and says that nothing is proven
        expect('a certificate of tomorrow', f'{tomorrow}/file', 'none')
        expect('a server that says nothing', f'{https}/silent/file', 'no answer', size=0, count=0)
    else:
        expect('a certificate of tomorrow', f'{tomorrow}/file', 'certificate', size=0, count=0)
    expect('nobody is there', 'https://localhost:1/file', 'no answer', size=0, count=0)
    expect('no such name', 'https://nowhere.invalid/file', 'no network', size=0, count=0)
    expect('not https', 'http://example.org/file', 'not there', size=0, count=0)


def try_libraries(loader, server):
    """What our program was started with does not disturb the loader."""
    result = loader.load(f'{server.addresses["https"]}/file', LD_LIBRARY_PATH=str(loader.path / 'libraries'), LD_PRELOAD='nothing.so')
    check(result['problem'] == 'none' and result['count'] == SIZE, f'{loader.name}, with libraries of another program: {result}')


def try_end(loader, server):
    """The loader ends with our program, also if that is killed, and has none of its files."""
    command = [str(loader.build / 'test_system_download'), server.addresses['https'] + '/silent/file']
    with open(__file__, encoding='utf-8') as open_here:
        run = subprocess.Popen(command, env=loader.settings, pass_fds=[open_here.fileno()])
        time.sleep(1)
        children = Path(f'/proc/{run.pid}/task/{run.pid}/children').read_text().split()
        check(len(children) == 1, f'{loader.name}: {len(children)} programs run beside ours')
        for child in children:
            files = [os.readlink(file) for file in Path(f'/proc/{child}/fd').iterdir()]
            check(not any(file.endswith('.py') for file in files), f'{loader.name}: it has our files: {files}')
        run.kill()
        run.wait()
    time.sleep(0.3)
    alive = [child for child in children if Path(f'/proc/{child}').exists() and 'Z' not in Path(f'/proc/{child}/stat').read_text().split(')')[1][:3]]
    check(not alive, f'{loader.name}: it goes on after our end')


def try_other_system(server, contents, certificate, command):
    ready = Path(certificate).parent / 'ready'
    ready.unlink(missing_ok=True)
    Path(certificate).write_bytes(server.certificate.read_bytes())
    while not ready.exists():
        time.sleep(0.5)
    other = OtherSystem(command)
    other.load = lambda *given, **more: Loader.load(other, *given, **more)
    try_loader(other, server, contents)


def try_this_system(server, contents, folder, build):
    for name, program in find_loaders().items():
        if not program:
            print(f'There is no {name} here, so it is not tried.')
            continue
        before = len(mistakes)
        loader = Loader(name, program, server, folder, build)
        try_loader(loader, server, contents)
        try_libraries(loader, server)
        if sys.platform == 'linux':
            try_end(loader, server)
        print(f'{name}: {len(mistakes) - before} wrong', flush=True)
    none = Loader('nothing', None, server, folder, build)
    check(none.load(f'{server.addresses["https"]}/file')['problem'] == 'no way', 'a device without any loader')


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__.strip())
    if not shutil.which('openssl'):
        print('There is no openssl here for the certificates, so nothing is tried.')
        return False
    contents = random.Random(5).randbytes(SIZE)
    with tempfile.TemporaryDirectory() as place:
        folder = Path(place)
        files = folder / 'files'
        files.mkdir()
        (files / 'file').write_bytes(contents)
        with BadServer(files) as server:
            if sys.argv[1] == '--with':
                try_other_system(server, contents, sys.argv[2], sys.argv[3:])
            else:
                try_this_system(server, contents, folder, Path(sys.argv[1]).resolve())
    print(f'{len(mistakes)} wrong')
    return bool(mistakes)


if __name__ == '__main__':
    sys.exit(main())
