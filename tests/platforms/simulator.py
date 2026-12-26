#!/usr/bin/env python3
"""Plays the app for iPhone and iPad in the Simulator of a Mac with Apple's processor and Xcode.

  python3 tests/platforms/simulator.py APP OUT [--original FILE] [--device NAME ...]

APP is what platforms/build.py makes with the SDK `iphonesimulator`. OUT gets pictures and logs, a folder for each device. The first start loads the
original from PortMaster, unless FILE is PortMaster's zeldadoi.zip. The second one goes through title and menu into the forest, held across, the
third the same upright. NAME is a kind of device, "iPhone 16 Pro". Without one it is the newest iPhone and the newest iPad there are.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

PACKAGE = 'io.github.saschb2b.beyond'
# Through the title and the menu into the forest and up its path, as in start.py
WALK = ['--input', '40:1:44,120:1:124,200:1:204,280:1:284,600:12:700,702:15:732,734:12:1000,1004:13:1296']


def simctl(*words, **more):
    return subprocess.run(['xcrun', 'simctl', *map(str, words)], text=True, check=more.pop('check', True), stdout=more.pop('stdout', subprocess.PIPE), **more).stdout


def devices(names):
    """The identifiers of these devices, by name, in the newest system that this Mac has."""
    found = {}
    for system, there in sorted(json.loads(simctl('list', 'devices', 'available', '--json'))['devices'].items()):
        if 'iOS' in system:
            found.update({device['name']: (device['udid'], system.split('.')[-1]) for device in there})
    print('Devices here:', ', '.join(found))
    if not names:
        names = [max(name for name in found if name.startswith(kind)) for kind in ('iPhone', 'iPad')]
    return {name: found[name] for name in names}


class Phone:
    def __init__(self, name, number, out):
        self.name, self.number, self.out = name, number, out
        out.mkdir(parents=True, exist_ok=True)

    def start(self, app):
        simctl('boot', self.number, check=False)
        simctl('bootstatus', self.number, '-b')
        simctl('install', self.number, app)
        self.folder = Path(simctl('get_app_container', self.number, PACKAGE, 'data').strip()) / 'Documents'

    def open(self, *words, way=''):
        """Starts the app. Nobody hears of that, and with `way` it is held like that."""
        more = {'SIMCTL_CHILD_DO_NOT_TRACK': '1', **({'SIMCTL_CHILD_SDL_IOS_ORIENTATIONS': way} if way else {})}
        simctl('launch', '--terminate-running-process', f'--stdout={self.out}/said.txt', f'--stderr={self.out}/errors.txt', self.number, PACKAGE, '--mute', *words,
               env={**os.environ, **more})

    def close(self):
        simctl('terminate', self.number, PACKAGE, check=False)

    def picture(self, name):
        simctl('io', self.number, 'screenshot', self.out / f'{name}.png', check=False, stderr=subprocess.DEVNULL)

    def runs(self):
        return PACKAGE in simctl('spawn', self.number, 'launchctl', 'list')

    def log(self):
        file = self.folder / 'log.txt'
        return file.read_text(errors='replace') if file.exists() else ''


def play(phone, original):
    began = time.monotonic()
    if original:
        phone.folder.mkdir(parents=True, exist_ok=True)
        shutil.copy(original, phone.folder / 'zeldadoi.zip')
    phone.open()
    for number in range(200):  # what somebody sees who opens it for the first time
        time.sleep(1 if number < 10 else 3)
        if number < 10 or number % 5 == 0:
            phone.picture(f'first-{number:03}')
        if (phone.folder / 'zeldadoi.port').exists():
            print(f'{phone.name}: the original is there after {time.monotonic() - began:.0f} s')
            break
        if not phone.runs():
            raise SystemExit(f'{phone.name}: the app has ended.\n{phone.log()}')
    else:
        raise SystemExit(f'{phone.name}: the original does not come.\n{phone.log()}')
    for number in range(8):
        time.sleep(5)
        phone.picture(f'title-{number}')
    phone.close()
    for way, name in (('LandscapeLeft LandscapeRight', 'across'), ('Portrait', 'upright')):
        phone.open(*WALK, way=way)
        for number in range(24):
            time.sleep(5)
            phone.picture(f'{name}-{number:02}')
        if not phone.runs():
            raise SystemExit(f'{phone.name}: the app has ended.\n{phone.log()}')
        (phone.out / f'log-{name}.txt').write_text(phone.log())
        phone.close()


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
        phone.start(args.app)
        try:
            play(phone, args.original)
        finally:
            for file in phone.folder.glob('*.txt'):
                shutil.copy(file, phone.out)
            print(phone.log())
            simctl('shutdown', number, check=False)


if __name__ == '__main__':
    main()
