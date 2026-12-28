#!/usr/bin/env python3
"""First starts by the clock, in which the program gets ready for the game while the original comes (app/head_start.h), with every end that this can have.

head_start.py PROGRAM ZIP PACK [CASE…]    `beyond`, PortMaster's zeldadoi.zip and the pack of tools/additions.py that fits the program. No window appears.
                                          Each case takes about 20 seconds, and its name is what it prints. The shaders are new every time.
"""
import os
import re
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from bad_server import BadServer

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

MARK, READY = 'making-shaders', 'shaders were made in'
PHONE = ['--screen', '1080x2400', '--touch', '2.625']
mistakes = []


class Player:
    def __init__(self, name, program, pack, server, root):
        self.name, self.program, self.pack, self.server = name, program, pack, server
        self.folder = root / name.replace(' ', '-').replace(',', '')
        self.folder.mkdir()
        # A home of its own, because Mesa keeps every shader that it has translated there. Nothing is told to anybody.
        self.settings = dict(os.environ, CURL_CA_BUNDLE=str(server.certificate), SSL_CERT_FILE=str(server.certificate), DO_NOT_TRACK='1',
                             HOME=str(self.folder), XDG_CACHE_HOME=str(self.folder / 'cache'), XDG_DATA_HOME=str(self.folder / 'share'))
        self.said, self.before = '', None

    def check(self, good, what):
        if not good:
            mistakes.append(what)
            print(f'WRONG {self.name}: {what}. It said:\n{self.said}', flush=True)

    def log(self):
        """That of the present start. Until the program has one the file is still that of the start before."""
        file = self.folder / 'log.txt'
        return file.read_text(errors='replace') if file.exists() and file.stat().st_ino != self.before else ''

    def start(self, route, address, *more, until='At the end', after=0.0, by=signal.SIGTERM, patience=90):
        """Ends the program with this signal so many seconds after its log says `until`, and gives how long that took. Without a route it goes the way of this
        system."""
        command = [str(self.program), '--data', str(self.folder), '--additions', str(self.pack), '--from', self.server.addresses['https'] + address,
                   '--hidden', *(['--head-start', route] if route else []), *(more or PHONE)]
        begin = time.monotonic()
        file = self.folder / 'log.txt'
        self.before = file.stat().st_ino if file.exists() else None
        with open(self.folder / 'said.txt', 'w') as said:
            run = subprocess.Popen(command, env=self.settings, stdout=said, stderr=subprocess.STDOUT)
            while run.poll() is None and until not in self.log() and time.monotonic() - begin < patience:
                time.sleep(0.05)
            found = until in self.log()
            time.sleep(after)
            left = time.monotonic()
            run.send_signal(by)
            run.wait(60)
        self.said = self.log()
        self.check(found, f'its log does not say "{until}"')
        self.check(by == signal.SIGKILL or run.returncode == 0, f'it ended with {run.returncode}')
        self.check(by == signal.SIGKILL or time.monotonic() - left < 6, f'it needed {time.monotonic() - left:.1f} seconds to end')
        return time.monotonic() - begin

    def promised(self):
        """The quality that the test of the chip has found, or None. The processor is not measured."""
        found = re.search(r'There should be time for (\w+)', self.said)
        return found and found[1]

    def has_chip(self):
        return not re.search('^Graphics:.*(llvmpipe|softpipe|SwiftShader)', self.said, re.M)

    def keep(self, **settings):
        """Only these are in its settings, as an earlier start (HD2DMeasured) or the player has left them."""
        file = self.folder / 'savedata/options.ini'
        file.parent.mkdir(exist_ok=True)
        file.write_text('\n'.join(['[Display]', *(f'{key}="{value}"' for key, value in settings.items())]) + '\n')

    def is_marked(self):
        return (self.folder / MARK).exists()

    def shows(self):
        """What the log says about the shaders, in a line."""
        lines = [line for line in self.said.splitlines() if re.search(f'^(.*{READY}|Shaders:|The start:|.*There should be|.*measured (Low|Medium|High)|.*goes without)', line)]
        print(f'{self.name}\n   ' + '\n   '.join(line[:230] for line in lines), flush=True)


def all_ready(one, where):
    """Every shader that the title waits for was made before, in this way. A driver that keeps them itself may give back those of the thread more quickly than
    we do (draw/kept_programs.h), and then the others come from there. False if the computer is so busy that nothing can be said about how many there are."""
    made = re.search(rf'(\d+) {READY} ([0-9.]+) seconds while the original came, {where}', one.said)
    one.check(made, 'no shaders were made early')
    found = re.search(r'Shaders: (\d+) of (\d+) were made while the original came(.*), ([0-9.]+) seconds of waiting', one.said)
    one.check(found and (found[1] == found[2] or 'keeps them itself' in found[3]), f'the title waits for shaders: {found and found[0]}')
    one.check(not one.is_marked(), 'the mark is left')
    if not made or not found:
        return False
    each = float(made[2]) / int(made[1])
    if each > 0.15:
        print(f'{one.name}: {each:.2f} seconds for a shader. The computer is too busy to say whether they come in time')
        return False
    one.check(int(made[1]) >= 60, f'only {made[1]} shaders were made early')
    one.check(float(found[4]) < 0.6 * float(made[2]), f'the title waits too long: {found[0]}')
    return True


GAME, SHOWN = '/slow=3500000/zip', 'now drawn in quality'  # The original takes 13 seconds.


def between_the_pictures(one):
    one.start('here', GAME, until=SHOWN, after=2)
    if all_ready(one, 'between the pictures'):
        drew = re.search(r'They drew for the first time in (\d+) ways', one.said)
        one.check(drew and (int(drew[1]) > 80 or not one.has_chip()), f'they did not all draw while the original came, but {drew and drew[0]}')


def in_a_thread(one):
    one.start('aside', GAME, until=SHOWN, after=2)
    if all_ready(one, 'in a thread'):
        one.check(f'{SHOWN} {one.promised()}' in one.said, f'the title does not begin with {one.promised()}')


def the_original_comes_at_once(one):
    for route in ('none', 'here', 'aside', None):
        (one.folder / 'zeldadoi.port').unlink(missing_ok=True)
        one.keep()
        one.start(route, '/zip', until=SHOWN)
        one.check(not one.is_marked(), 'the mark is left')
        one.check(route == 'none' or not one.has_chip() or f'{SHOWN} {one.promised()}' in one.said, f'the title does not begin with {one.promised()}')
        print(f'{route or "as this system does it"}: {(re.search("The start:.*", one.said) or [""])[0]}')


def the_original_is_there(one):
    """So nobody waits for it, and what an earlier start has not found out is measured in the dark. 3.0.0-beta.4 had its own way: its numbers have none for that,
    and it gave the fastest phones the smallest quality for seven starts."""
    one.start('none', '/zip', until=SHOWN)
    old, new = ({'HD2DMeasured': '1 4 4 6 0'}, {'HD2DMeasured': '2 4 0 0 0'}), ({'HD2DMeasured': '1 4 4 6 0 2'}, {'HD2DMeasured': '3 4 4 0 0'})
    for settings in ({}, *old, *new, {'HD2DQuality': '2'}, {'HD2D': '0'}):
        one.keep(**settings)
        one.start(None, '/zip', until='The start:' if 'HD2D' in settings else SHOWN)
        said = ' '.join(f'{key} {value}' for key, value in settings.items()) or 'nothing'
        is_measured = one.has_chip() and (not settings or settings in old)
        one.check(bool(one.promised()) == is_measured, f'with {said}: measured in the dark: {bool(one.promised())}')
        wanted = one.promised() or {'1 4 4 6 0 2': 'Low', '3 4 4 0 0': 'High'}.get(settings.get('HD2DMeasured')) or ('Medium' if 'HD2DQuality' in settings else None)
        one.check(not wanted or not one.has_chip() or f'{SHOWN} {wanted}' in one.said, f'with {said}: the title does not begin with {wanted}')
        one.check(READY not in one.said and not one.is_marked(), f'with {said}: it made shaders early')


def turned_while_it_comes(one):
    one.start('aside', GAME, *PHONE, '--turn', '100', until=SHOWN, after=2)
    all_ready(one, 'in a thread')


def the_context_is_lost(one):
    for route, step in (('here', 45), ('here', 200), ('aside', 45), ('aside', 200)):
        (one.folder / 'zeldadoi.port').unlink(missing_ok=True)
        one.start(route, GAME, *PHONE, '--lose', str(step), until=SHOWN)
        one.check('There is a new OpenGL context' in one.said, 'the context is not lost')
        one.check(READY not in one.said, 'it goes on with what was in another context')
        one.check(not one.is_marked(), 'the mark is left')


def the_player_goes(one):
    for route in ('here', 'aside'):
        one.start(route, GAME, until='Graphics:', after=2.5)
        one.check('The program ends.' in one.said and not one.is_marked(), 'it does not end well')


def killed(one):
    for route in ('here', 'aside'):
        one.start(route, GAME, until='Graphics:', after=2.5, by=signal.SIGKILL)
        one.check(one.is_marked(), 'nobody could know that it was in the middle of it')
        one.start(route, GAME, until=SHOWN)
        one.check('goes without' in one.said and READY not in one.said, 'the next start does the same again')
        one.check(not one.is_marked(), 'the mark is left')
        (one.folder / 'zeldadoi.port').unlink()


def nobody_wants_it(one):
    one.start('none', GAME, until=SHOWN)
    one.check(READY not in one.said and 'There should be' not in one.said, 'it does it all the same')


def main():
    fill_memory()
    if len(sys.argv) < 4:
        sys.exit(__doc__.strip())
    program, package, pack = (Path(word).resolve() for word in sys.argv[1:4])
    cases = [between_the_pictures, in_a_thread, the_original_comes_at_once, the_original_is_there, turned_while_it_comes, the_context_is_lost, the_player_goes,
             killed, nobody_wants_it]
    with tempfile.TemporaryDirectory() as place:
        root = Path(place)
        (root / 'files').mkdir()
        (root / 'files' / 'zip').symlink_to(package)
        with BadServer(root / 'files') as server:
            for case in cases:
                name = case.__name__.replace('_', ' ')
                if sys.argv[4:] and name not in sys.argv[4:]:
                    continue
                good = len(mistakes)
                for again in ('', ' once more'):  # A busy computer can hold up anything here. A real mistake is there the second time as well.
                    del mistakes[good:]
                    one = Player(name + again, program, pack, server, root)
                    case(one)
                    one.shows()
                    if len(mistakes) == good:
                        break
    print(f'{len(mistakes)} wrong')
    return bool(mistakes)


if __name__ == '__main__':
    sys.exit(main())
