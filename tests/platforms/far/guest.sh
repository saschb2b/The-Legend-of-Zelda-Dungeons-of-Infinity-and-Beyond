#!/bin/sh
# guest.sh PACKAGE CODE > guest.txt
# The runner needs only this file, Python 3.12 and Mesa. It can fetch the
# original with curl and unzip or find it in FAR_DATA or ./original.
# Report rows are [step, sum, delay]. Waits are seconds of silence after the warning.
set -eu
exec python3 -I - "$@" <<'PY'
import hashlib
import json
import os
from pathlib import Path
import re
import select
import shutil
import signal
import subprocess as sp
import sys
import tempfile
import time
import zlib

HOST = os.environ.get('FAR_INVITE') == '1'
CODE = r'(?:[0-9]|1[01])(?:-(?:[0-9]|1[01])){3}'
STEPS = list(range(60, 781, 60))


# Only these words and the checked fields below may leave the test.
class Run:
    problem = 'Invalid arguments'
    route = 'none'
    last = 0


def require(ok, reason=None):
    if not ok:
        if reason:
            Run.problem = reason
        raise ValueError()


def check_menu(line):
    for text, reason in [('No game with this code.', 'Code not found'),
                         ('No connection.', 'No way to Epic'),
                         ('Epic does not answer.', 'No answer from Epic'),
                         ('Your friend has another version.', 'Different versions'),
                         ('This game is full.', 'Lobby full'),
                         ('Your friend said no.', 'Invitation refused'),
                         ('You are no longer connected.', 'Connection lost'),
                         ('Internet play is unavailable here.', 'Package without Epic')]:
        require(text not in line, reason)


def original(home):
    Run.problem = 'No original'
    data = Path(os.environ.get('FAR_DATA', 'original')).resolve()
    if (data / 'zeldadoi.port').is_file():
        return data
    require('FAR_DATA' not in os.environ)
    # The same release and checksum as tests/platforms/original.sh.
    archive = home / 'game.zip'
    url = 'https://github.com/PortsMaster-MV/PortMaster-MV-New/releases/download/2024-12-03_1532/zeldadoi.zip'
    sp.run(['curl', '-fsSL', '--retry', '3', '-o', archive, url],
           check=True, capture_output=True, timeout=180)
    with archive.open('rb') as stream:
        require(hashlib.file_digest(stream, 'sha256').hexdigest() ==
                'cf13009f3f8f5578a17ca4a45de051ea1315280037f01434c187ebc9d9e91353')
    with (home / 'zeldadoi.port').open('wb') as out:
        sp.run(['unzip', '-p', archive, 'zeldadoi/zeldadoi.port'],
               stdout=out, stderr=sp.DEVNULL, check=True, timeout=30)
    return home


def controls():
    presses = [(100, 1), (120, 13), (128, 13), (136, 1)]
    if HOST:
        # Invite, consent, then Yes when the other player knocks.
        presses += [(164, 1), (192, 13), (200, 1), (440, 13), (448, 1)]
        first = 449
        move = 835
    else:
        presses += [(164, 13), (172, 1), (200, 13), (208, 1)]
        at = 244
        for wheel, item in enumerate(map(int, sys.argv[2].split('-'))):
            distance = (item - wheel + 6) % 12 - 6
            for key in [12 if distance < 0 else 13] * abs(distance) + [15 if wheel < 3 else 1]:
                presses.append((at, key))
                at += 8
        first = at - 7
        move = at + 380
    inputs = [f'{at}:{key}:{at+3}' for at, key in presses]
    inputs.append(f'{move}:{14 if HOST else 15}:{move+20}')
    # Keep playing past the last comparison so one exit cannot cost the other a sum.
    args = ['--input', ','.join(inputs), '--steps', str(first + 800)]
    args += ['--set', f'oLink.Castle_Entering=1@{first+160}']
    for field in ('DescendingLocation=1', 'DescendingPhase=1', 'image_index=500',
                  'image_speed=1', 'State=24', 'InitNewDungeon=1'):
        args += ['--set', f'oLink.{field}@{first+500}']
    # A failed search returns to the menu. Read its reason, never print the screen.
    return args + ['--shots', f'149,{first+29},{first+119}', '--texts']


def collect(proc):
    now = time.monotonic
    deadline = now() + 300
    invited = False
    samples, waits = [], []
    silent = None
    rest = b''
    while True:
        remain = deadline - now()
        require(remain > 0 and select.select([proc.stdout], [], [], remain)[0])
        chunk = os.read(proc.stdout.fileno(), 65536)
        if not chunk:
            break
        *lines, rest = (rest + chunk).split(b'\n')
        for raw in lines:
            line = raw.decode('utf-8', 'replace').strip()
            if line.startswith('[text] '):
                if Run.problem == 'Package did not start':
                    Run.problem = 'No way to Epic'
                check_menu(line)
            elif line.startswith('Internet sign-in took '):
                Run.problem = 'No invitation' if HOST else 'No answer from host'
            elif HOST and (match := re.fullmatch('Together: code (' + CODE + ')', line)):
                require(not invited)
                invited = True
                Run.problem = 'No guest in ten minutes'
                deadline = now() + 600
                print(match[1], flush=True)
            elif match := re.fullmatch('Internet connection (direct|relayed)', line):
                if Run.route == 'none':
                    deadline = now() + 240
                    Run.problem = 'No second hero in time'
                Run.route = match[1]
            elif match := re.fullmatch(r'Together: step (\d+) sum ([0-9a-f]{8}) heroes 2 delay (\d+)', line):
                Run.last = int(match[1])
                Run.problem = 'Missing steps'
                samples.append([Run.last, match[2], int(match[3])])
            elif line == 'Together: silent':
                silent = now()
            elif line == 'Together: back' and silent is not None:
                waits.append(round(now() - silent, 3))
                silent = None
            elif match := re.match(r'Together: step (\d+) differs,', line):
                require(False, f'Sums differ at step {int(match[1])}')
            elif line == 'Together: gone':
                require(False, 'Connection lost')
            elif '--set:' in line and Run.last:
                require(False, 'Could not take the stairs')
    status = proc.wait(timeout=10)
    require(status != 4, 'Incomplete picture. Ended with code 4')
    require(status == 0, f'{Run.problem}. Ended with code {status}')
    require((invited or not HOST) and Run.route != 'none' and silent is None)
    require([s[0] for s in samples] == STEPS)
    return dict(route=Run.route, steps=samples, waits=waits)


def play(home):
    Run.problem = 'Package did not start'
    package = Path(sys.argv[1]).resolve()
    require(package.is_file())
    if not os.access(package, os.X_OK):
        package = Path(shutil.copyfile(package, home / 'game.AppImage'))
        package.chmod(0o700)
    saves = home / 'saves'
    saves.mkdir()
    (saves / 'options.ini').write_text('[Display]\nHD2D="0"\n')
    env = dict(HOME=str(home), PATH=os.environ['PATH'], TMPDIR=str(home), LC_ALL='C',
               BEYOND_AS_PLAYER='1', DO_NOT_TRACK='1', SDL_VIDEODRIVER='offscreen',
               SDL_AUDIODRIVER='dummy', LIBGL_ALWAYS_SOFTWARE='1', LP_NUM_THREADS='2')
    for key in ('DATA_HOME', 'CONFIG_HOME', 'CACHE_HOME', 'STATE_HOME', 'RUNTIME_DIR'):
        (home / key).mkdir(mode=0o700)
        env['XDG_' + key] = str(home / key)
    data = original(home)
    Run.problem = 'Package did not start'
    cmd = [package, '--appimage-extract-and-run', '--hidden', '--strict', '--mute',
           '--screen', '640x480', '--seed', '2' if HOST else '42', '--saves', saves,
           '--through', 'epic', '--fast', '--every', '15', '--every-picture', '--title-stood',
           *controls(), '--shots-to', home, data]
    proc = sp.Popen(cmd, cwd=home, env=env, stdout=sp.PIPE, stderr=sp.STDOUT, start_new_session=True)
    try:
        report = collect(proc)
    finally:
        if proc.poll() is None:
            os.killpg(proc.pid, signal.SIGTERM)
            try:
                proc.wait(timeout=8)
            except sp.TimeoutExpired:
                os.killpg(proc.pid, signal.SIGKILL)
                proc.wait()
    if HOST:
        Run.problem = 'Did not reach floor 2'
        packed = (saves / 'stairs-0').read_bytes()
        level = json.loads(zlib.decompress(packed[23:]).split(b'\n', 1)[1])['save']['Level']
        require(level == 2)
        report['floor'] = 2
    return json.dumps(report, separators=(',', ':'))


def stop(*args):
    raise KeyboardInterrupt()


try:
    signal.signal(signal.SIGTERM, stop)
    require(len(sys.argv) == (2 if HOST else 3))
    require(HOST or re.fullmatch(CODE, sys.argv[2]))
    with tempfile.TemporaryDirectory() as tmp:
        result = play(Path(tmp))
    if HOST:
        Run.problem = 'Cannot write the report'
        Path('host.txt').write_text(result + '\n')
    else:
        print(result)
except (Exception, KeyboardInterrupt):
    print(f'{Run.problem}. Route {Run.route}. Last step {Run.last}.', file=sys.stderr)
    sys.exit(1)
PY
