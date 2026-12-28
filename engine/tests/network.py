#!/usr/bin/env python3
"""Loads from a server that does everything wrong (bad_server.py) and sends something there, with each program that the engine can use for it.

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

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

SIZE = 3_000_000
mistakes = []


def check(good, what):
    if not good:
        mistakes.append(what)
        print(f'WRONG {what}', flush=True)


class OtherSystem:
    name = 'the other system'
    of_player = {}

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
        settings, others = folder / 'wgetrc', folder / 'other_wgetrc'
        settings.write_text(f'ca_certificate = {server.certificate}\n')
        # What a player may have written for the loader's other uses
        others.write_text(settings.read_text() + 'check_certificate = off\n')
        (folder / '.curlrc').write_text('insecure\n')
        self.of_player = {'WGETRC': str(others), 'CURL_HOME': str(folder), 'HOME': str(folder)}
        self.settings = dict(os.environ, PATH=str(self.path), CURL_CA_BUNDLE=str(server.certificate), SSL_CERT_FILE=str(server.certificate),
                             WGETRC=str(settings))
        self.command = [str(self.build / 'test_system_download')]

    def load(self, address, first=0, seconds=0, proof='', **settings):
        return Loader.run(self, address, str(first), str(seconds), *proof.split(), **settings)

    def send(self, address, *words):
        return Loader.run(self, 'send', address, *words)

    def run(self, *words, **settings):
        command = [*self.command, *words]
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


def waited(result):
    return max(result.get('starting', 0), result.get('longest', 0))


def try_loader(loader, server, contents):
    https, http, tomorrow = (server.addresses[name] for name in ('https', 'http', 'tomorrow'))
    small = loader.name == 'busybox'  # it says less of what went wrong

    def expect(what, address, problem, first=0, size=SIZE, count=None, **more):
        begin = time.monotonic()
        result = loader.load(address, first, **more)
        took = time.monotonic() - begin
        rest = contents[first:]
        what = f'{loader.name}, {what}'
        check(result['problem'] == problem, f'{what}: "{result["problem"]}" instead of "{problem}". It said: {result.get("said")}')
        wanted = len(rest) if count is None else count
        check(result['count'] == wanted, f'{what}: {result["count"]} bytes instead of {wanted}')
        check(result['checksum'] == hashlib.sha256(rest[:wanted]).hexdigest(), f'{what}: other bytes')
        check(result['size'] == size, f'{what}: it takes the whole for {result["size"]} bytes instead of {size}')
        if waited(result) >= 0.1:  # A busy computer can hold up anything for a moment. Whoever waits for the network does so again.
            result = loader.load(address, first, **more)
        check(waited(result) < 0.1, f'{what}: it waited for {result.get("starting")} and {result.get("longest")} s')
        return took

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
        expect("the same with a player's own settings for the loader", f'{tomorrow}/file', 'certificate', size=0, count=0, **loader.of_player)
    expect('nobody is there', 'https://localhost:1/file', 'no answer', size=0, count=0)
    expect('no such name', 'https://nowhere.invalid/file', 'no network', size=0, count=0)
    expect('not https', 'http://example.org/file', 'not there', size=0, count=0)


def command_lines():
    """Of all programs that run here, as everybody on this computer can read them."""
    for file in Path('/proc').glob('[0-9]*/cmdline'):
        try:
            yield file.read_text(errors='replace').replace('\0', ' ')
        except OSError:  # it has just ended
            pass


def try_sending(loader, server, able=True):
    """A message as long as the statistics ever send one, with all that a shell would not leave alone."""
    https, tomorrow = server.addresses['https'], server.addresses['tomorrow']
    message = '[{"a": "\\"@$HOME %d%% `x` \\\\ \'"}, ' + ', '.join(f'{{"number": {i}, "text": "{"x" * 480}"}}' for i in range(60)) + ']'
    agent, header, answer = 'Mozilla/5.0 (X11; Linux) Test/1.0', 'X-Test: a b=c', (server.folder / 'answer').read_bytes()

    def expect(what, address, problem, status, comes=True, *more):
        what, before = f'{loader.name}, sending, {what}', len(server.sent)
        result = loader.send(address, message, agent, header, *more)
        if more:
            time.sleep(1)  # it goes on without the program
        else:
            check((result['problem'], result.get('status')) == (problem, status), f'{what}: {result}')
            check(result['checksum'] == hashlib.sha256(answer if status == 200 else b'').hexdigest(), f'{what}: another answer')
        check(len(server.sent) - before == comes, f'{what}: it came {len(server.sent) - before} times')
        for path, headers, text in server.sent[before:]:
            said = {name.lower(): value for name, value in headers.items()}
            check(address.endswith(path) and text == message, f'{what}: something else came: {path} {text[:100]}')
            check((said.get('user-agent'), said.get('x-test'), said.get('content-type')) == (agent, 'a b=c', 'application/json'), f'{what}: {said}')
        if waited(result) >= 0.1:  # As above. The server that says nothing is not asked again: only one may wait there.
            result = loader.send(f'{https}/answer' if more else address, message, agent, header, *more)
            time.sleep(1 if more else 0)
        check(waited(result) < 0.1, f'{what}: it waited: {result}')

    if not able:
        return expect('it cannot', f'{https}/answer', 'no way', 0, comes=False)
    expect('a good server', f'{https}/answer', 'none', 200)
    expect('it does not like that', f'{https}/error=400/answer', 'not there', 400)
    expect('it is out of order', f'{https}/error=502/answer', 'not there', 502)
    expect('a certificate of tomorrow', f'{tomorrow}/answer', 'certificate', 0, comes=False)
    expect('nobody is there', 'https://localhost:1/answer', 'no answer', 0, comes=False)
    expect('no such name', 'https://nowhere.invalid/answer', 'no network', 0, comes=False)
    if sys.platform == 'linux' and isinstance(loader, Loader):
        expect('and the program ends at once', f'{https}/answer', None, None, True, 'last')
        expect('and the server says nothing then', f'{https}/silent/answer', None, None, True, 'last')
        waiting = [line for line in command_lines() if line.startswith(loader.name) and f'{https}/silent/answer' in line]  # the one before may still wait, too
        check(len(waiting) == 1 and '"number"' not in waiting[0], f'{loader.name}, sending: what is sent stands in the command line: {str(waiting)[:300]}')
    return None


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
    other.send = lambda *given: Loader.send(other, *given)
    try_loader(other, server, contents)
    try_sending(other, server)


def try_this_system(server, contents, folder, build):
    for name, program in find_loaders().items():
        if not program:
            print(f'There is no {name} here, so it is not tried.')
            continue
        before = len(mistakes)
        loader = Loader(name, program, server, folder, build)
        try_loader(loader, server, contents)
        able = subprocess.run([*loader.command, 'can_send'], env=loader.settings).returncode == 0
        check(able == (name != 'busybox'), f'{name}: whether it can send something')
        try_sending(loader, server, able)
        try_libraries(loader, server)
        if sys.platform == 'linux':
            try_end(loader, server)
        print(f'{name}: {len(mistakes) - before} wrong', flush=True)
    none = Loader('nothing', None, server, folder, build)
    check(none.load(f'{server.addresses["https"]}/file')['problem'] == 'no way', 'a device without any loader')
    check(subprocess.run([*none.command, 'can_send'], env=none.settings).returncode == 1, 'a device without any loader can send something')


def main():
    fill_memory()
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
        (files / 'answer').write_text('{"cache": "abc", "size": 60}')
        with BadServer(files) as server:
            if sys.argv[1] == '--with':
                try_other_system(server, contents, sys.argv[2], sys.argv[3:])
            else:
                try_this_system(server, contents, folder, Path(sys.argv[1]).resolve())
    print(f'{len(mistakes)} wrong')
    return bool(mistakes)


if __name__ == '__main__':
    sys.exit(main())
