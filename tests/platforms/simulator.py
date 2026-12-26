#!/usr/bin/env python3
"""Plays the app for iPhone and iPad in the Simulator of a Mac with Apple's processor and Xcode, and takes pictures of the whole display.

  python3 tests/platforms/simulator.py APP OUT [--original FILE] [--device NAME ...]

APP is what `platforms/build.py ios --simulator` makes, OUT gets a folder for each device. The first start loads the original from PortMaster, unless
FILE is PortMaster's zeldadoi.zip. While its title is there, somebody looks at its folder in Files and comes back. The next starts go through title and
menu into the forest, held upright and across. NAME is a kind of device, "iPhone 16 Pro". Without one it is the first iPhone and the first iPad of this Mac.
"""
import argparse
import json
import os
import shutil
import subprocess
import time
from pathlib import Path

PACKAGE = 'io.github.saschb2b.beyond'
# Apple's software renderer needs seconds for a picture, so there is one after every 50 steps, in the smallest quality
FAST = ['--fast', '--impatient', '--every', '50', '--pixels', '1']
# Through title and menu into the forest and up its path. Then the controller is switched off: the game pauses, and its buttons come onto the glass
WALK = [*FAST, '--steps', '1300', '--input',
        ','.join([*(f'{step}:1:{step + 4}' for step in range(40, 560, 40)), '600:12:700', '702:15:732', '734:12:1000', '1010:16:1300'])]
LOW = '[Display]\r\nHD2D="1"\r\nHD2DQuality="1"\r\n'
UPRIGHT, ACROSS = 'Portrait', 'LandscapeRight'


def simctl(*words, **more):
    return subprocess.run(['xcrun', 'simctl', *map(str, words)], **{'text': True, 'check': True, 'stdout': subprocess.PIPE, **more}).stdout


def devices(names):
    """The identifiers of these devices, by name, in the newest system that this Mac has."""
    found = {}
    for system, there in sorted(json.loads(simctl('list', 'devices', 'available', '--json'))['devices'].items()):
        if 'iOS' in system:
            found.update({device['name']: (device['udid'], system.split('.')[-1]) for device in there})
    print('Devices here:', ', '.join(found))
    return {name: found[name] for name in names or [next(name for name in found if name.startswith(kind)) for kind in ('iPhone', 'iPad')]}


class Phone:
    def __init__(self, name, number, out):
        self.name, self.number, self.out = name, number, out
        out.mkdir(parents=True, exist_ok=True)

    def begin(self, app):
        simctl('boot', self.number, check=False)
        simctl('bootstatus', self.number, '-b')
        simctl('install', self.number, app)
        self.folder = Path(simctl('get_app_container', self.number, PACKAGE, 'data').strip()) / 'Documents'
        (self.folder / 'savedata').mkdir(parents=True, exist_ok=True)
        (self.folder / 'savedata/options.ini').write_text(LOW)

    def open(self, *words, way=UPRIGHT):
        """Starts the app, or brings it back. Returns the number of its process. The Simulator offers a controller of its own, which would take the buttons
        from the glass."""
        world = {'DO_NOT_TRACK': '1', 'SDL_JOYSTICK_MFI': '0', 'SDL_IOS_ORIENTATIONS': way}
        said = simctl('launch', f'--stdout={self.out}/said.txt', f'--stderr={self.out}/errors.txt', self.number, PACKAGE, '--mute', *words,
                      env={**os.environ, **{f'SIMCTL_CHILD_{name}': value for name, value in world.items()}})
        number = int(said.split(':')[1])
        os.setpriority(os.PRIO_PROCESS, number, 20)  # it draws without a graphics chip, and the Simulator itself has to go on
        return number

    def picture(self, name):
        file = self.out / f'{name}.png'
        simctl('io', self.number, 'screenshot', file, check=False, stderr=subprocess.DEVNULL)
        if file.exists():
            return file.read_bytes()
        print(f'{self.name}: there is no picture {name}', flush=True)

    def runs(self):
        return PACKAGE in simctl('spawn', self.number, 'launchctl', 'list')

    def log(self):
        file = self.folder / 'log.txt'
        return file.read_text(errors='replace') if file.exists() else ''

    def wait(self, what, until, seconds, name):
        """Takes pictures until this is true, and keeps each that is not the same as the one before."""
        began, last = time.monotonic(), None
        while not until():
            now = f'{name}-{time.monotonic() - began:03.0f}'
            seen = self.picture(now)
            if seen and seen == last:
                (self.out / f'{now}.png').unlink()
            last = seen
            if time.monotonic() - began > seconds or not self.runs() and not until():
                raise SystemExit(f'{self.name}: {what} is not there after {time.monotonic() - began:.0f} s.\n{self.log()}')
            time.sleep(1)
        print(f'{self.name}: {what} is there after {time.monotonic() - began:.0f} s', flush=True)


def play(phone, original):
    if original:
        shutil.copy(original, phone.folder / 'zeldadoi.zip')
    number = phone.open(*FAST)
    phone.wait('the original', (phone.folder / 'zeldadoi.port').exists, 600, 'first')
    phone.wait('the title', lambda: 'The start: ' in phone.log(), 300, 'title')
    time.sleep(30)
    phone.picture('title')
    simctl('launch', phone.number, 'com.apple.DocumentsApp')
    time.sleep(20)
    simctl('openurl', phone.number, f'shareddocuments://{phone.folder}', check=False)
    time.sleep(10)
    phone.picture('files')
    if phone.open() != number:
        raise SystemExit(f'{phone.name}: the app has ended while another one was open.\n{phone.log()}')
    time.sleep(20)
    phone.picture('back')
    simctl('terminate', phone.number, PACKAGE)
    for way, name in ((UPRIGHT, 'upright'), (ACROSS, 'across')):
        shots = phone.out / name
        shots.mkdir(exist_ok=True)
        phone.open(*WALK, '--shots', ','.join(map(str, range(49, 1300, 50))), '--shots-to', shots, way=way)
        phone.wait(f'the end of the walk {name}', lambda: not phone.runs(), 900, name)
        (phone.out / f'log-{name}.txt').write_text(phone.log())
        if 'The program ends.' not in phone.log():
            raise SystemExit(f'{phone.name}: the app has not ended well.\n{phone.log()}')
    time.sleep(5)
    phone.picture('home')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('app', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--original', type=Path)
    parser.add_argument('--device', action='append')
    args = parser.parse_args()
    for name, (number, system) in devices(args.device).items():
        print(f'{name} with {system}', flush=True)
        phone = Phone(name, number, args.out.resolve() / name.replace(' ', '-').replace('(', '').replace(')', ''))
        phone.begin(args.app)
        try:
            play(phone, args.original)
        finally:
            for file in phone.folder.glob('*.txt'):
                shutil.copy(file, phone.out)
            print(phone.log())
            simctl('shutdown', number, check=False)


if __name__ == '__main__':
    main()
