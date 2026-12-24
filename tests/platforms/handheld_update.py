#!/usr/bin/env python3
"""Brings a handheld with a published version up to date, as its player does, and looks whether the saves stay.

  python3 tests/platforms/handheld_update.py OLD NEW ORIGINAL SAVES OUT

OLD is the published package and NEW the one of platforms/build.py. ORIGINAL is PortMaster's zeldadoi.zip, SAVES a folder with saves of the
old version, OUT a new folder for the card of the handheld, what the starts said and the last pictures.

The old version updates itself, and the new installer is put over it. Both also with the power off in the middle, again and again. The saves
have to be the same after each of them, byte for byte, and a version has to start. In the end the new one opens the old adventure. If NEW is
a pre-release, the old version must not see it.

All scripts of both packages run unchanged. GitHub is github.py, there is no network. PortMaster's control.txt is ours and says how the
programs start here: the new one on an emulated processor, and in the place of the old one a script asks its updater for what a player
would choose. Needs Docker and half an hour.
"""
import contextlib
import hashlib
import os
import re
import shutil
import signal
import subprocess
import sys
import threading
import time
from pathlib import Path
from zipfile import ZipFile

from saves import lost

HERE = Path(__file__).resolve().parent
IMAGE, NAME = 'doi-beyond-try-handheld', 'beyond-try-update'
LAUNCHER = 'Zelda Dungeons of Infinity and Beyond.sh'
CONTROL = '''directory=roms CFW_NAME=Emulator CFW_VERSION=1 DEVICE_NAME="Emulated handheld" DEVICE_ARCH=aarch64 ESUDO= GPTOKEYB=true
get_controls() { sdl_controllerconfig=; }
pm_platform_helper() { :; }
pm_finish() { sleep 1; }  # the last lines go through a tee, which ends with the container
pm_message() { echo "message: $1"; }
pm_message_end() { :; }
pm_show_error() { echo "error: $1"; }
function ./tools/splash { :; }
function ./gmloadernext.aarch64 {
  echo "The old version starts."
  [ "$WANTS" != update ] || python3 -c "$OLD_PLAYER"
}
function ./beyond.aarch64 {
  echo "The new version starts: $(qemu-aarch64 ./beyond.aarch64 --version)."
  [ "$WANTS" != look ] || qemu-aarch64 ./beyond.aarch64 --steps 260 --input 40:1:44,65:1:69 --shots 35,60,259 --shots-to /out
}
'''
OLD_PLAYER = '''
import json, pathlib, sys, time
saves = pathlib.Path('savedata')

def ask(number, action):
    new = saves / 'request.tmp'
    new.write_text(json.dumps({'id': number, 'action': action}))
    new.replace(saves / 'nova-update-request.json')

def until(number, wanted):
    for _ in range(3000):
        try:
            state = json.loads((saves / 'nova-update-status.json').read_text())
        except (OSError, ValueError):
            state = {}
        if state.get('id') == number and state['state'] in (wanted, 'error'):
            break
        time.sleep(0.1)
    if state.get('state') != wanted:
        sys.exit(f'waited for {wanted}: {state}')
    return state

until('', 'idle')
ask('1', 'check')
print('Its player reads:', until('1', 'available')['notes'].split('\\n'), flush=True)
ask('2', 'install')
until('2', 'ready')
ask('2', 'restart')
print('Its player has chosen the update.', flush=True)
'''
START = '''
python3 /tests/github.py /releases /original.zip /tmp/certificates >> /out/github.txt 2>&1 &
until [ -f /tmp/certificates/server.pem ]; do sleep 0.1; done
export SSL_CERT_FILE=/tmp/certificates/authority.pem CURL_CA_BUNDLE=/tmp/certificates/authority.pem
if [ "$WANTS" = look ]; then
  export DISPLAY=:9 SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 LP_NUM_THREADS=3
  Xvfb :9 -screen 0 320x240x24 > /dev/null 2>&1 &
  sleep 2
  openbox > /dev/null 2>&1 &
fi
exec bash "$1"
'''


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class Handheld:
    def __init__(self, old, new, original, out):
        self.out, self.card, self.ports = out, out / 'card', out / 'card/ports'
        self.game = self.ports / 'zeldadoi-beyond'
        self.releases, self.original = out / 'releases', original
        for package in (old, new):
            self.version = re.search(r'-v(\d.+)-Patch-', package.name)[1]
            (self.releases / self.version).mkdir(parents=True)
            shutil.copy(package, self.releases / self.version)
            (self.releases / self.version / (package.name + '.sha256')).write_text(f'{sha256(package)}  {package.name}\n')
        (self.ports / 'PortMaster').mkdir(parents=True)
        (self.ports / 'PortMaster/control.txt').write_text(CONTROL)

    def start(self, script, wants='', off=None):
        """Starts a script as the menu of the handheld does and gives what it said. `off` waits, and then the power goes off."""
        process = subprocess.Popen([
            'docker', 'run', '--rm', '--name', NAME, '--network', 'none', '--add-host', 'github.com:127.0.0.1', '--add-host', 'api.github.com:127.0.0.1',
            '--sysctl', 'net.ipv4.ip_unprivileged_port_start=0', '--cpus', '3', '--memory', '4g', '-u', f'{os.getuid()}:{os.getgid()}',
            '-v', f'{self.card}:/roms', '-v', f'{self.releases}:/releases:ro', '-v', f'{self.original}:/original.zip:ro', '-v', f'{self.out}:/out',
            '-v', f'{HERE}:/tests:ro', '-e', 'HOME=/tmp', '-e', f'WANTS={wants}', '-e', f'OLD_PLAYER={OLD_PLAYER}',
            IMAGE, 'nice', 'bash', '-c', START, 'bash', f'/roms/ports/{script}'], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        said = []
        reader = threading.Thread(target=lambda: said.extend(iter(process.stdout.readline, '')))
        reader.start()
        if off:
            pid = 0
            while process.poll() is None and not pid:
                time.sleep(0.05)
                pid = self.pid()
            if off(said, process) and pid:
                with contextlib.suppress(ProcessLookupError):  # it can end by itself in this very moment
                    os.kill(pid, signal.SIGKILL)  # the first process of the container, so all of them end at once
        process.wait()
        reader.join()
        with (self.out / 'starts.txt').open('a') as file:
            file.write(f'---- {script} {wants}{" and power off" if off else ""}\n' + ''.join(said))
        return ''.join(said)

    def pid(self):
        answer = subprocess.run(['docker', 'inspect', '-f', '{{.State.Pid}}', NAME], capture_output=True, text=True)
        return int(answer.stdout.strip() or 0)

    def keep(self):
        """From here on `back` brings the card into this state again."""
        copy(self.card, self.out / 'before')

    def back(self):
        shutil.rmtree(self.card)
        copy(self.out / 'before', self.card)

    def saves(self):
        folders = [self.game / name for name in ('savedata', 'save-backups')]
        return {str(file.relative_to(self.game)): sha256(file) for folder in folders for file in sorted(folder.rglob('*'))
                if file.is_file() and not file.name.startswith(('nova-update-', 'request.tmp', f'before-{self.version}'))}


def copy(source, target):
    subprocess.run(['cp', '-a', '--reflink=auto', source, target], check=True)


def after(text, seconds):
    """Power off so many seconds after the start has said this."""
    def wait(said, process):
        while process.poll() is None and not any(text in line for line in said):
            time.sleep(0.002)
        time.sleep(seconds)
        return process.poll() is None
    return wait


def when_there(path, seconds=0):
    """Power off as soon as this file is there."""
    def wait(_, process):
        while process.poll() is None and not path.exists():
            time.sleep(0.0005)
        time.sleep(seconds)
        return process.poll() is None
    return wait


def main():
    if len(sys.argv) != 6:
        raise SystemExit(__doc__)
    old, new, original, saves, out = (Path(word).resolve() for word in sys.argv[1:])
    out.mkdir(parents=True)
    subprocess.run(['docker', 'build', '-q', '-t', IMAGE, '-'], input=(HERE / 'handheld.Dockerfile').read_bytes(), check=True, stdout=subprocess.DEVNULL)
    handheld = Handheld(old, new, original, out)
    failures = []

    def check(what, right):
        print('ok  ' if right else 'BAD ', what, flush=True)
        if not right:
            failures.append(what)

    with ZipFile(old) as archive:
        archive.extractall(handheld.ports)
    said = handheld.start('Install ' + LAUNCHER)
    check('the old version installs itself and starts', 'The old version starts.' in said)
    copy(f'{saves}/.', handheld.game / 'savedata')
    (handheld.game / 'save-backups').mkdir(exist_ok=True)
    (handheld.game / 'save-backups/before-inventory-v1.zip').write_bytes(b'older saves')
    before = handheld.saves()
    handheld.keep()
    with ZipFile(new) as archive:
        program = hashlib.sha256(archive.read('zeldadoi-beyond-installer/beyond.aarch64')).hexdigest()

    def updated(what, said):
        """Whether the new version is there, whole, and nothing else of the old one than its saves."""
        check(f'{what}: the new version starts', f'The new version starts: {handheld.version}.' in said)
        check(f'{what}: the program is the one of the package', sha256(handheld.game / 'beyond.aarch64') == program)
        check(f'{what}: the saves are the same', handheld.saves() == before)
        left = sorted(p.name for p in handheld.game.iterdir())
        check(f'{what}: nothing else is left ({", ".join(left)})', set(left) <= {
            'beyond.aarch64', 'cover.png', 'gameinfo.xml', 'README.md', 'LICENSE', 'savedata', 'save-backups', 'save-schema.txt', 'zeldadoi.port', 'log.txt',
            'log-before.txt'})
        left = {p.name for p in handheld.ports.iterdir()} - {'PortMaster', 'zeldadoi-beyond', LAUNCHER, 'Install ' + LAUNCHER, 'zeldadoi-beyond-installer'}
        check(f'{what}: nothing is left beside it {left or ""}', not left)

    offs = {}
    if '-' in handheld.version:
        check('the old version does not see a pre-release', "'state': 'current'" in handheld.start(LAUNCHER, 'update'))
    else:
        said = handheld.start(LAUNCHER, 'update')
        updated('its own update', said)
        read = [line for line in said.splitlines() if line.startswith('Its player reads:')]
        check(f'the old version shows what is new without the signs of a web page: {" ".join(read)}', "'Menus and buttons (2)'" in read[0] and '<' not in read[0])
        check('its own update: the original is there already', (handheld.game / 'zeldadoi.port').stat().st_size == 104829399)
        journal = handheld.ports / '.zeldadoi-beyond-update/transaction.json'
        offs = {f'{seconds} s after its update began': after('message: Installing update', seconds) for seconds in (0.2, 0.7, 1.5, 2.5, 4, 6, 9)}
        offs.update({f'{seconds} s after the exchange began': when_there(journal, seconds) for seconds in (0, 0.001, 0.003, 0.01, 0.03, 0.1, 0.3)})
    for what, off in offs.items():
        handheld.back()
        handheld.start(LAUNCHER, 'update', off)
        said = handheld.start(LAUNCHER)
        check(f'power off {what}: the {"new" if "new version" in said else "old"} version starts', 'version starts' in said and 'Traceback' not in said)
        check(f'power off {what}: the saves are the same', handheld.saves() == before)
        if 'The old version starts.' in said:
            updated(f'power off {what}, and updated again', handheld.start(LAUNCHER, 'update'))

    handheld.back()
    with ZipFile(new) as archive:
        archive.extractall(handheld.ports)
    shutil.rmtree(out / 'before')
    handheld.keep()
    updated('the installer', handheld.start('Install ' + LAUNCHER))
    shutil.copytree(handheld.game, out / 'updated')
    for seconds in (0, 0.005, 0.02, 0.05, 0.1, 0.2, 0.4, 1):
        what = f'power off {seconds} s after the installer began to replace files'
        handheld.back()
        handheld.start('Install ' + LAUNCHER, '', after('message: Installing.', seconds))
        said = handheld.start(LAUNCHER)
        check(f'{what}: the {"new" if "new version" in said else "old"} version starts', 'version starts' in said and 'Traceback' not in said)
        check(f'{what}: the saves are the same', handheld.saves() == before)
        updated(f'{what}, and installed again', handheld.start('Install ' + LAUNCHER))

    shutil.rmtree(handheld.game)
    shutil.copytree(out / 'updated', handheld.game)
    options = handheld.game / 'savedata/options.ini'
    text = options.read_text() if options.exists() else ''
    if '[Display]\n' not in text:
        text += '\n[Display]\n'
    # The emulated processor also draws, minutes for each picture if nobody forbids it
    options.write_text(text.replace('[Display]\n', '[Display]\nHD2D="0"\nHD2DQuality="1"\n'))
    handheld.start(LAUNCHER, 'look')
    missing = lost(saves, handheld.game / 'savedata')
    check(f'everything that the players had is there {missing or ""}', not missing)
    pictures = sorted(p.name for p in out.glob('shot*'))
    check(f'the new version opens the old adventure, see {", ".join(pictures)}', len(pictures) == 3)
    for folder in ('before', 'updated'):
        shutil.rmtree(out / folder)
    print(f'{len(failures)} mistakes' if failures else 'All is well.')
    return bool(failures)


if __name__ == '__main__':
    raise SystemExit(main())
