"""What simulator.py does not look at, on an iPhone of the Simulator: a download that breaks off, another app while it loads and while the game is
read, a phone that somebody turns, and the dark lines on the ground of the forest.

  python trial/more.py APP OUT
"""
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, 'tests/platforms')
import simulator as s  # noqa: E402

ANOTHER_APP = 'com.apple.Preferences'
RELEASES = '185.199.108.0/22'  # where GitHub keeps the files of releases


def said(text):
    print(f'== {time.strftime("%T")} {text}', flush=True)


def size(file):
    try:
        return file.stat().st_size
    except FileNotFoundError:
        return 0


def anew(phone, app):
    s.simctl('uninstall', phone.number, s.PACKAGE, check=False)
    s.simctl('install', phone.number, app)
    phone.folder = Path(s.simctl('get_app_container', phone.number, s.PACKAGE, 'data').strip()) / 'Documents'
    (phone.folder / 'savedata').mkdir(parents=True, exist_ok=True)
    (phone.folder / 'savedata/options.ini').write_text(s.LOW)


def until(what, true, seconds=300):
    began = time.monotonic()
    while not true():
        if time.monotonic() - began > seconds:
            raise SystemExit(f'{what}: not after {seconds} s')
        time.sleep(0.1)
    said(f'{what} after {time.monotonic() - began:.0f} s')


def broken(phone, app):
    """The way to GitHub's files is closed for a moment, and what has come has to stay."""
    anew(phone, app)
    whole, part = phone.folder / 'zeldadoi.port', phone.folder / 'zeldadoi.port.new'
    phone.open(*s.FAST)
    until('a part is there', lambda: size(part) > 20e6 or whole.exists())
    subprocess.run(['sudo', 'pfctl', '-ef', '-'], input=f'block return out quick proto tcp from any to {RELEASES}\n', text=True, stderr=subprocess.STDOUT)
    subprocess.run(['sudo', 'pfctl', '-F', 'states'], stderr=subprocess.STDOUT)
    time.sleep(3)
    before = size(part)
    time.sleep(9)
    phone.picture('broken')
    said(f'closed: {before} and then {size(part)} bytes, whole {whole.exists()}')
    subprocess.run(['sudo', 'pfctl', '-d'], stderr=subprocess.STDOUT)
    sizes = []

    def comes():
        if whole.exists():
            return True
        sizes.append(size(part))
        return False

    until('open again, all of it is there', comes)
    said(f'the least of it in between: {min(sizes, default=0)} bytes, so it went on: {min(sizes, default=0) >= before}')
    s.simctl('terminate', phone.number, s.PACKAGE, check=False)
    print(phone.log(), flush=True)


def away(phone, app):
    """Another app is in front while the original comes, and once more while the game is read."""
    anew(phone, app)
    whole, part = phone.folder / 'zeldadoi.port', phone.folder / 'zeldadoi.port.new'
    number = phone.open()
    until('a part is there', lambda: size(part) > 20e6 or whole.exists())
    s.simctl('launch', phone.number, ANOTHER_APP)
    time.sleep(40)
    said(f'after 40 s behind another app {size(part)} bytes, whole {whole.exists()}')
    said(f'back in the same process: {phone.open() == number}')
    until('all of it is there', whole.exists)
    time.sleep(4)
    said(f'the game is read already: {"The start: " in phone.log()}')
    s.simctl('launch', phone.number, ANOTHER_APP)
    time.sleep(15)
    said(f'back in the same process: {phone.open() == number}')
    until('the title', lambda: 'The start: ' in phone.log())
    time.sleep(10)
    phone.picture('away')
    s.simctl('terminate', phone.number, s.PACKAGE, check=False)
    print(phone.log(), flush=True)


def turned(phone):
    subprocess.run(['open', '-a', 'Simulator', '--args', '-CurrentDeviceUDID', phone.number])
    time.sleep(20)
    s.simctl('launch', phone.number, s.PACKAGE, '--mute', *s.FAST, env={**s.os.environ, 'SIMCTL_CHILD_DO_NOT_TRACK': '1', 'SIMCTL_CHILD_SDL_JOYSTICK_MFI': '0'})
    time.sleep(45)
    phone.picture('turn-0')
    for n, way in enumerate(('Left', 'Left', 'Right', 'Right'), 1):
        item = f'click menu item "Rotate {way}" of menu 1 of menu bar item "Device" of menu bar 1'
        subprocess.run(['osascript', '-e', 'tell application "Simulator" to activate', '-e', 'delay 2',
                        '-e', f'tell application "System Events" to tell process "Simulator" to {item}'])
        time.sleep(25)
        phone.picture(f'turn-{n}')
        subprocess.run(['screencapture', '-x', phone.out / f'turn-{n}-desktop.png'])
    s.simctl('terminate', phone.number, s.PACKAGE, check=False)
    print(phone.log(), flush=True)


def lines(phone, name, quality, *words):
    (phone.folder / 'savedata/options.ini').write_text(s.LOW.replace('Quality="1"', f'Quality="{quality}"'))
    shots = phone.out / name
    shots.mkdir()
    phone.open(*s.WALK, '--shots', '799,849,899,949,999', '--shots-to', shots, *words, way=s.ACROSS)
    phone.wait(name, lambda: not phone.runs(), 420, name)
    (phone.out / f'log-{name}.txt').write_text(phone.log())


def main():
    app, out = Path(sys.argv[1]), Path(sys.argv[2]).resolve()
    name, (number, system) = next(iter(s.devices([]).items()))
    phone = s.Phone(name, number, out)
    phone.begin(app)
    for task in (lambda: broken(phone, app), lambda: away(phone, app), lambda: turned(phone), lambda: lines(phone, 'kinds', 1, '--kinds'),
                 lambda: lines(phone, 'seed-1', 1, '--seed', '1'), lambda: lines(phone, 'medium', 2)):
        try:
            task()
        except (Exception, SystemExit) as wrong:
            said(f'WRONG: {wrong!r}')


main()
