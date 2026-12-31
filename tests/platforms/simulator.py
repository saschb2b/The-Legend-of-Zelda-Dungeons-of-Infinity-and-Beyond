#!/usr/bin/env python3
"""Plays the app for iPhone and iPad in the Simulator of a Mac with Xcode, and takes pictures of the whole display.

  python3 tests/platforms/simulator.py APP OUT [--original FILE] [--device NAME ...]

APP is what `platforms/build.py ios --simulator` makes, OUT gets a folder for each device. The first start loads the original, which is FILE if there is one,
PortMaster's zeldadoi.zip. An iPhone gets it from PortMaster and goes over into the title. An iPad gets it slowly from this program, and meanwhile somebody
looks at the app's folder in Files: there the connection breaks off, and the app has to go on where it stopped. The next two starts go through the menu into
the forest: held upright, after the whole title, and held across, where somebody presses it away. The first of them is left in its pause for Files once more.
What the app then tells of itself comes to this program and goes nowhere else. NAME is a kind of device, "iPhone 16 Pro", or how it begins. Without one it is
the first iPhone and the first iPad of this Mac. Each trial has a new device, which goes away again.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import threading
import time
from contextlib import contextmanager
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from itertools import count
from pathlib import Path

PACKAGE = 'io.github.saschb2b.beyond'
# Keep the number of pictures small on the simulator's software renderer.
FAST = ['--fast', '--impatient', '--every']
SLOW = 600
UPRIGHT, ACROSS = 'Portrait', 'LandscapeRight'
# What a new device does beside the app: news, health, photos, widgets, Siri and updates. On a small Mac that takes all processors for half an hour
IDLE = '''MapKit.SnapshotService Maps.mapssyncd PosterBoard ScreenTimeAgent StatusKitAgent amsengagementd apsd assetsd assetsubscriptiond assistantd
calaccessd chronod cloudd diagnosticd email.maild financed fitcore fitnesscoachingd fitnessintelligenced healthd homed icloudmailagent identityservicesd
intelligencecontextd intelligenceplatformd knowledgeconstructiond linkd liveactivitiesd mediaanalysisd mobileassetd modelcatalogd nanotimekitcompaniond
newsd passd photoanalysisd remindd searchd siriactionsd siriinferenced siriknowledged suggestd telephonyutilities.callservicesd triald
videosubscriptionsd voicebankingd'''.split()
# A program that a shell in the Simulator starts would not know without the first line where its system is
REST = '''export DYLD_ROOT_PATH="$SIMULATOR_ROOT"
for name in "$@"; do (launchctl disable "system/com.apple.$name"; launchctl bootout "system/com.apple.$name") & done; wait'''


def walk(first, path, every, rest=0):
    """From step `first` of the game on through title and menu, from step `path` on up the path of the forest, with a thumb on the stick, and into the pause.
    With `rest` that stands so many steps longer, and then the game goes on. The program finds its buttons on the glass itself, and draws one of `every`
    steps. Before the game it shows the first page for four pictures."""
    first, path = 4 * every + first, 4 * every + path
    ways, end = [(0, 'up', 100), (102, 'right', 132), (134, 'up', 400), (410, 'SELECT', 414)], path + 600
    if rest:
        ways, end = [*ways, (600 + rest, 'B', 604 + rest)], end + rest + 400
    fingers = [f'{step}:A:{step + 4}' for step in range(first, path - 40, 40)] + [f'{path + down}:{name}:{path + up}' for down, name, up in ways]
    shots = map(str, range(every - 1, end, every))
    return [*FAST, str(every), '--steps', str(end), '--fingers', ','.join(fingers), '--shots', ','.join(shots)]


def load(original):
    """PortMaster's zeldadoi.zip"""
    if original:
        return original.read_bytes()
    header = Path(__file__).parents[2] / 'engine/system/portmaster.h'
    address = re.search(r'\bkAddress\s*=\s*"(https://[^"]+/zeldadoi\.zip)"', header.read_text())
    if not address:
        raise RuntimeError(f'No primary PortMaster package in {header.name}')
    return subprocess.run(['curl', '-sSfL', address[1]], check=True, stdout=subprocess.PIPE).stdout


def simctl(*words, **more):
    return subprocess.run(['xcrun', 'simctl', *map(str, words)], **{'text': True, 'check': True, 'stdout': subprocess.PIPE, **more}).stdout


def devices(names):
    """These devices by name, each with what simctl calls its kind and the newest system that this Mac has."""
    found = {}
    for system, there in sorted(json.loads(simctl('list', 'devices', 'available', '--json'))['devices'].items()):
        if 'iOS' in system:
            found.update({device['name']: (device['deviceTypeIdentifier'], system) for device in there})
    print('Devices here:', ', '.join(found))
    return {name: found[name] for name in [next(name for name in found if name.startswith(kind)) for kind in names or ('iPhone', 'iPad')]}


@contextmanager
def new_device(kind, system):
    """The number of a device that is there for this trial."""
    number = simctl('create', 'Trial', kind, system).strip()
    try:
        simctl('boot', number)
        simctl('spawn', number, '/bin/sh', '-c', REST, 'rest', *IDLE, check=False, stderr=subprocess.DEVNULL)
        simctl('bootstatus', number, '-b')
        yield number
    finally:
        simctl('shutdown', number, check=False)
        simctl('delete', number, check=False)


class Answer(BaseHTTPRequestHandler):
    def do_GET(self):
        """The original. The first time it comes slowly, and it breaks off when the player has left."""
        file, first = self.server.original, int((self.headers['Range'] or 'bytes=0-')[6:-1])
        self.server.asked.append(first)
        self.send_response(206 if first else 200)
        self.send_header('Content-Length', str(len(file) - first))
        self.send_header('Content-Range', f'bytes {first}-{len(file) - 1}/{len(file)}')
        self.end_headers()
        if len(self.server.asked) > 1:
            self.wfile.write(file[first:])
            return
        for place in range(0, len(file), 50_000):
            self.wfile.write(file[place:place + 50_000])
            if place > 20e6 and self.server.left.wait(1):  # the first 9.6 MB of it are other files
                break

    def do_POST(self):
        for event in json.loads(self.rfile.read(int(self.headers['Content-Length']))):
            self.server.told[event['payload'].get('name', 'view')] = time.monotonic()
        if self.server.silent:
            return time.sleep(120)
        answer = b'{"cache":"trial"}'
        self.send_response(200)
        self.send_header('Content-Length', str(len(answer)))
        self.end_headers()
        self.wfile.write(answer)

    def log_message(self, *_):
        pass


class Server(ThreadingHTTPServer):
    """Stands in for that of the statistics, and keeps when it was told what. While it is silent nobody gets an answer. And for that of the original, and keeps
    from which byte on it was asked for."""

    def __init__(self, original=b''):
        super().__init__(('127.0.0.1', 0), Answer)
        self.told, self.silent, self.original, self.asked, self.left = {}, False, original, [], threading.Event()
        threading.Thread(target=self.serve_forever, daemon=True).start()


class Phone:
    def __init__(self, name, number, out):
        self.name, self.number, self.out = name, number, out
        out.mkdir(parents=True, exist_ok=True)

    def begin(self, app):
        simctl('install', self.number, app)
        self.folder = Path(simctl('get_app_container', self.number, PACKAGE, 'data').strip()) / 'Documents'
        (self.folder / 'savedata').mkdir(parents=True, exist_ok=True)
        (self.folder / 'savedata/options.ini').write_text('')

    def open(self, *words, way=UPRIGHT, server=None):
        """Starts the app, or brings it back. Returns the number of its process. The Simulator offers a controller of its own, which would take the buttons
        from the glass."""
        world = {'SDL_JOYSTICK_MFI': '0', 'SDL_IOS_ORIENTATIONS': way, 'BEYOND_AS_PLAYER': '1'}
        world.update({'BEYOND_STATISTICS': f'http://localhost:{server.server_port}/'} if server else {'DO_NOT_TRACK': '1'})
        said = simctl('launch', f'--stdout={self.out}/said.txt', f'--stderr={self.out}/errors.txt', self.number, PACKAGE, '--mute', *words,
                      env={**os.environ, **{f'SIMCTL_CHILD_{name}': value for name, value in world.items()}})
        self.process = int(said.split(':')[1])
        os.setpriority(os.PRIO_PROCESS, self.process, 20)  # it draws without a graphics chip, and the Simulator itself has to go on
        return self.process

    def look_elsewhere(self, number, name, server):
        """Opens the folder of the app in Files, for longer than iOS lets an app go on that nobody sees, and comes back to the process with this number."""
        simctl('launch', self.number, 'com.apple.DocumentsApp')
        time.sleep(20)
        server.left.set()
        simctl('openurl', self.number, f'shareddocuments://{self.folder}', check=False)
        time.sleep(30)
        self.picture(name)
        if self.open() != number:
            raise SystemExit(f'{self.name}: the app has ended while another one was open.')

    def picture(self, name):
        file = self.out / f'{name}.png'
        simctl('io', self.number, 'screenshot', file, check=False, stderr=subprocess.DEVNULL)
        if file.exists():
            return file.read_bytes()
        print(f'{self.name}: there is no picture {name}', flush=True)

    def runs(self):
        try:
            return os.kill(self.process, 0) is None
        except ProcessLookupError:
            return False

    def tell_where(self):
        """What the app does while it shows nothing new: whether it still translates shaders or stands still."""
        said = subprocess.run(['sample', str(self.process), '3', '-mayDie'], text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False).stdout
        (self.out / 'where.txt').write_text(said)
        print('\n'.join(said.splitlines()[:90]), flush=True)

    def log(self):
        file = self.folder / 'log.txt'
        return file.read_text(errors='replace') if file.exists() else ''

    def wait(self, what, until, seconds, name, every=1):
        """Takes a picture `every` so many seconds until this is true, and keeps each that is not the same as the one before. `kept` says how many so far.
        A picture costs a small Mac as much time as one of the app."""
        began, last, self.kept = time.monotonic(), None, 0
        for second in count():
            if until():
                return print(f'{self.name}: {what} is there after {time.monotonic() - began:.0f} s', flush=True)
            if second % every == 0:
                now = f'{name}-{time.monotonic() - began:03.0f}'
                seen = self.picture(now)
                if seen and seen == last:
                    (self.out / f'{now}.png').unlink()
                elif seen:
                    self.kept += 1
                last = seen
            if time.monotonic() - began > seconds or not self.runs() and not until():
                if self.runs():
                    self.tell_where()
                raise SystemExit(f'{self.name}: {what} is not there after {time.monotonic() - began:.0f} s.')
            time.sleep(1)


def leave(phone, number, server):
    """Leaves the app and comes back, and nobody answers what it says then: iOS ends an app that asks for time to send something and does not give it back.
    It has to stand in its pause, of which it draws a picture in a few seconds: in the middle of one of the title an iPhone said nothing for a minute."""
    print(f'{phone.name}: left after it told {[*server.told]}', flush=True)
    server.told, server.silent, left = {}, True, time.monotonic()
    phone.look_elsewhere(number, 'files', server)
    if 'pace' not in server.told:
        raise SystemExit(f'{phone.name}: the app did not say how it ran when it was left, only {[*server.told]}.')
    print(f'{phone.name}: {server.told["pace"] - left:.1f} s after it was left the app has said how it ran', flush=True)


def play(phone, original):
    is_iphone, whole, part = phone.name.startswith('iPhone'), phone.folder / 'zeldadoi.port', phone.folder / 'zeldadoi.port.new'
    words = [*FAST, '10', '--pixels', '1']  # not fewer, or none of them shows how the first page goes over into the title
    if is_iphone:
        if original:
            shutil.copy(original, phone.folder / 'zeldadoi.zip')
        phone.open(*words)
    else:
        server = Server(load(original))
        number = phone.open(*words, '--from', f'http://localhost:{server.server_port}/zeldadoi.zip')
        phone.wait('a part of the original', lambda: part.exists() and part.stat().st_size > 1e6, 600, 'first')
        phone.look_elsewhere(number, 'files-early', server)
    phone.wait('all of the original', whole.exists, 600, 'rest')
    if not is_iphone:
        print(f'{phone.name}: the original was asked for from byte {server.asked} on', flush=True)
        if len(server.asked) < 2 or 0 in server.asked[1:]:
            raise SystemExit(f'{phone.name}: the original has not gone on where it stopped.')
    phone.wait('the game', lambda: 'The start: ' in phone.log(), 300, 'game')
    if is_iphone:
        phone.wait('a title that moves', lambda: phone.kept > 3, SLOW, 'moves')
    simctl('terminate', phone.number, PACKAGE)
    settings = phone.folder / 'savedata/options.ini'
    print(*(line for line in phone.log().splitlines() if 'First drawings:' in line or 'The start:' in line), sep='\n', flush=True)
    choices = settings.read_text()
    if 'HD2D="0"' not in choices or 'HD2DSlow=' not in choices:
        raise SystemExit('The simulator did not choose the flat view.\n' + phone.log())
    # Only the following walks talk to the test server.
    with settings.open('a') as file:
        file.write('\r\n[Statistics]\r\nSend="1"\r\n')
    pixels = '4' if is_iphone else '1'  # one of the two is fine enough for the page of a release
    for way, name, words in ((UPRIGHT, 'upright', walk(880, 1200, 100, 1200)), (ACROSS, 'across', walk(0, 400, 50))):
        shots, server = phone.out / name, Server()
        shots.mkdir(exist_ok=True)
        number = phone.open(*words, '--pixels', pixels, '--shots-to', shots, way=way, server=server)
        if way == UPRIGHT:
            phone.wait('the whole title', (shots / 'shot_1199.png').exists, SLOW, 'whole', 20)
            phone.picture('title')
            phone.wait('the pause', (shots / 'shot_2299.png').exists, SLOW, 'pause', 20)
            leave(phone, number, server)
        phone.wait(f'the end of the walk {name}', lambda: not phone.runs(), SLOW, name, 20)
        # In flat view the walk can finish before the Simulator takes three screenshots after returning. Compare the game's own pictures after unpausing.
        if way == UPRIGHT and len({(shots / f'shot_{step}.png').read_bytes() for step in (3599, 3699, 3799)}) < 3:
            raise SystemExit(f'{phone.name}: the game stood still after coming back.')
        (phone.out / f'log-{name}.txt').write_text(phone.log())
        if 'The program ends.' not in phone.log():
            raise SystemExit(f'{phone.name}: the app has not ended well.')
    time.sleep(5)
    phone.picture('home')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('app', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--original', type=Path)
    parser.add_argument('--device', action='append')
    args = parser.parse_args()
    for name, (kind, system) in devices(args.device).items():
        print(f'{name} with {system.split(".")[-1]}', flush=True)
        with new_device(kind, system) as number:
            phone = Phone(name, number, args.out.resolve() / name.replace(' ', '-').replace('(', '').replace(')', ''))
            phone.begin(args.app)
            try:
                play(phone, args.original)
            finally:
                for file in phone.folder.glob('*.txt'):
                    shutil.copy(file, phone.out)
                errors = phone.out / 'errors.txt'
                if errors.is_file():
                    print(errors.read_text(errors='replace'))


if __name__ == '__main__':
    main()
