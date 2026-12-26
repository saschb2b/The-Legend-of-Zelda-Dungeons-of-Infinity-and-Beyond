"""Somebody plays with a finger on the glass: every picture of a start, title, menu and forest upright, then the device is turned. An iPhone that folds is
opened and closed. The finger is AXe (https://github.com/cameroncooke/AXe).

  python trial/fingers.py APP OUT AXE
"""
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, 'tests/platforms')
import simulator as s  # noqa: E402

app, out, axe = Path(sys.argv[1]), Path(sys.argv[2]).resolve(), Path(sys.argv[3]).resolve()
# Where the buttons lie, in points
UPRIGHT = {'A': (356, 569), 'B': (304, 622), 'up': (95, 527), 'right': (138, 569), 'pause': (143, 724), 'options': (63, 180)}
ACROSS = {'A': (782, 300), 'B': (730, 353), 'up': (142, 256), 'right': (188, 300), 'pause': (336, 359), 'options': (287, 120)}
PAD_UPRIGHT = {'A': (761, 903), 'B': (690, 972), 'up': (136, 845), 'right': (199, 903), 'pause': (328, 1049), 'options': (132, 286)}
PAD_ACROSS = {'A': (1143, 702), 'B': (1074, 772), 'up': (133, 645), 'right': (193, 706), 'pause': (475, 783), 'options': (296, 304)}
WORLD = {**s.os.environ, 'SIMCTL_CHILD_DO_NOT_TRACK': '1', 'SIMCTL_CHILD_SDL_JOYSTICK_MFI': '0'}


def small(folder):
    subprocess.run(['sips', '-Z', '1100', *map(str, folder.glob('*.png'))], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


class Player(s.Phone):
    def finger(self, *words):
        done = subprocess.run([axe, *map(str, words), '--udid', self.number], text=True, capture_output=True)
        print(f'{self.name}: {" ".join(map(str, words))}: {done.returncode} {(done.stdout + done.stderr).strip()[:600]}', flush=True)

    def press(self, place, seconds=1.0, then=4.0):
        self.finger('touch', '-x', place[0], '-y', place[1], '--down', '--up', '--delay', seconds)
        time.sleep(then)

    def start(self, *words):
        """As a player has it: the device may be turned."""
        s.simctl('launch', f'--stdout={self.out}/said.txt', f'--stderr={self.out}/errors.txt', self.number, s.PACKAGE, '--mute', *words, env=WORLD)

    def every_picture(self, what):
        shots = self.out / what
        shots.mkdir()
        self.start('--fast', '--pixels', '1', '--steps', '240', '--shots', ','.join(map(str, range(0, 240, 3))), '--shots-to', shots)
        began, count = time.monotonic(), 0
        while self.runs() and time.monotonic() - began < 900:
            self.picture(f'{what}/display-{time.monotonic() - began:03.0f}')
            count += 1
            time.sleep(1)
        print(f'{self.name}: {what} has ended after {time.monotonic() - began:.0f} s, {count} pictures of the display', flush=True)
        (self.out / f'log-{what}.txt').write_text(self.log())
        small(shots)

    def play(self, places, what):
        self.picture(f'{what}-00')
        for n in range(1, 15):
            self.press(places['A'])
            if n < 9 or n == 14:
                self.picture(f'{what}-{n:02}-A')
        time.sleep(30)
        self.picture(f'{what}-20-forest')
        self.press(places['up'], 8, 1)
        self.picture(f'{what}-21-up')
        self.press(places['right'], 5, 1)
        self.picture(f'{what}-22-right')
        self.press(places['B'], 1, 0)
        self.picture(f'{what}-23-B')
        self.menus(places, what)

    def menus(self, places, what):
        self.press(places['pause'], 1, 10)
        self.picture(f'{what}-30-pause')
        self.press(places['options'], 1, 8)
        self.picture(f'{what}-31-options')
        self.press(places['B'], 1, 6)
        self.picture(f'{what}-32-back')
        self.press(places['B'], 1, 6)
        self.picture(f'{what}-33-on')


def play(name, upright, across):
    number, system = s.devices([name])[name]
    print(f'{name} with {system}', flush=True)
    phone = Player(name, number, out / name.split('(')[0].strip().replace(' ', '-'))
    phone.begin(app)
    if name.startswith('iPhone'):
        phone.every_picture('first')
        phone.every_picture('later')
    phone.start('--fast', '--impatient', '--pixels', '1', '--every', '10')
    phone.wait('the original', (phone.folder / 'zeldadoi.port').exists, 600, 'wait')
    time.sleep(90)
    phone.finger('displays')
    phone.play(upright, 'upright')
    phone.finger('rotate', 'left')
    time.sleep(20)
    phone.finger('displays')
    phone.picture('across-00')
    phone.press(across['up'], 6, 1)
    phone.picture('across-01-up')
    phone.menus(across, 'across')
    print(phone.log(), flush=True)
    small(phone.out)
    s.simctl('shutdown', number, check=False)


def fold(name):
    number, system = s.devices([name])[name]
    print(f'{name} with {system}', flush=True)
    phone = Player(name, number, out / name.replace(' ', '-'))
    phone.begin(app)
    phone.start(*s.FAST)
    phone.wait('the original', (phone.folder / 'zeldadoi.port').exists, 600, 'wait')
    time.sleep(90)
    for n, angle in enumerate(('open', 'tabletop', 'closed')):
        phone.finger('displays')
        phone.finger('screenshot', '--output', phone.out / f'fold-{n}-axe.png')
        phone.picture(f'fold-{n}')
        phone.finger('hinge', 'set', angle)
        time.sleep(30)
    phone.finger('displays')
    phone.picture('fold-3')
    print(phone.log(), flush=True)
    small(phone.out)
    s.simctl('shutdown', number, check=False)


for step in (lambda: play('iPhone 17', UPRIGHT, ACROSS), lambda: play('iPad Pro 11-inch (M5)', PAD_UPRIGHT, PAD_ACROSS), lambda: fold('iPhone Duo')):
    try:
        step()
    except BaseException as problem:  # the others go on
        print('ended:', repr(problem)[:3000], flush=True)
