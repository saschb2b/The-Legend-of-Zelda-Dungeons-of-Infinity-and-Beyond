#!/usr/bin/env python3
"""Two programs play one adventure over a line: friends.py PROGRAM PACK ORIGINAL KIND... [--seeds 2,6,9] [--view QUALITY] [--jobs N] [--keep FOLDER]

The host's stage (tools/stage/) invites in a step of its own, the guest comes in with a folder of his own, and between them stands a Line that is as late,
forgetful and disorderly as the test wants. In every second both have to have the same sum, and from the moment on when the guest has the game both have to
write the same into their logs: the first line that differs tells where they part. No script may make an error, and everything in the guest's folder has to
be as before.

  floors    every floor of --floors with two bots, from its door to its stairs, as fast as it goes
  whole     the whole adventure with two bots, from the title to the end. The guest comes at the castle's wall
  direct    the same, but both programs press the bots' buttons by themselves. They play as well as on the couch then and have to win
  alike     every variable of both programs, compared every 400 steps. What differs is told, and it has to belong to one device only
  lines     two who press anything, by the clock, over lines from good to very bad: 80, 150 and 250 ms for there and back, 1 and 5 of a hundred packets
            lost, some before their turn, and nothing at all for 5 and for 40 seconds
  comings   the guest comes in every kind of moment, goes, comes back, is killed. Both fall. The host saves, goes, is killed, and plays on alone tomorrow
  devices   a controller or only keys, on both sides, and every hero has to walk
  first     both start this version for the first time, and their steps are not counted: only then the pages are there that wait for shaders. The guest joins
            on floor 3 as soon as he can, and while his program makes the shaders of that room, the line has to stay
With --online FILE and --through epic the packets go through Epic, and there is no Line of ours.
"""
import argparse
import heapq
import os
import random
import re
import select
import shutil
import signal
import socket
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

ENDS = re.compile(r'^\[bot\] (HERO \d+ )?\d+ end$')
SUM = re.compile(r'^Together: step (\d+) sum ([0-9a-f]+) heroes (\d+) delay (\d+)')
CODE = re.compile(r'^Together: code (\d+-\d+-\d+-\d+)')
DIFFERS = re.compile(r'^Together: step (\d+) differs')
SENDS, TAKES, HOME, ALONE = 'Together: sending', 'Together: received', 'Together: back home', 'Together: playing on'
PLAYED = re.compile(r'\[play\] (?:HERO (\d) )?floor (\S+) plan (\d+): (.+?) after (\d+) steps, rooms (\d+) of (\d+), lost ([\d.]+), now at step (\d+), (.*)')
PLACE = re.compile(r'floor \S+ room \d+')
OWN = ('Together:', 'Shaders:', 'beyond:', '[time]', 'Quality', 'HD-2D', 'Input:', 'The view', 'The game takes', '[like]', 'Internet', 'Shutdown handler',
       'Left the lobby')  # what each program says about itself
BOTS = ('[bot] ', '[hurt] ', '[press] ', '[play] ', '[gear] ')  # and what a hero does who plays by himself, if each program has its own one
ORDER = re.compile(r'\[stage\] \d+ hero \d+: (auto|in the other program)')  # what a bot is told that only one program has
A, B, X, Y, L, R, ZR, SELECT, START, UP, DOWN, LEFT, RIGHT = 1, 0, 2, 3, 4, 5, 7, 8, 9, 12, 13, 14, 15
KEYS = {UP: 38, DOWN: 40, LEFT: 37, RIGHT: 39, A: 162}  # the arrows and the left control key, which says yes on every page
# As whole_game.py: the title and a new adventure, the bushes, the bomb at the castle's wall
BUTTONS = '430:1:434,640:1:644,1120:1:1124'
BUSH = ['hands', 'beside oBush below', 'press A', 'wait 40', 'press A', 'wait 50', 'take oItem_Bombs']
FIELD = ['walk 184 40', 'press up 60', 'wait until free', *BUSH * 8, 'hands', 'beside oCastleWallDoor below']
BANG = ['press X 6', 'wait 11', 'press down 45', 'wait 240']
CASTLE = ['walk 168 100', 'press up 120', 'wait 100', 'wait until free']


class Line(threading.Thread):
    """Carries packets between the guest, who thinks that the host is at port + 1, and the host at port. Times in seconds, `trip` there and back."""

    def __init__(self, port, trip=0.0, shakes=0.0, loses=0.0, seed=1):
        super().__init__(daemon=True)
        self.trip, self.shakes, self.loses, self.dice = trip, shakes, loses, random.Random(seed)
        self.front, self.back = (socket.socket(socket.AF_INET, socket.SOCK_DGRAM) for _ in range(2))
        self.front.bind(('127.0.0.1', port + 1))
        self.back.bind(('127.0.0.1', 0))
        for end in (self.front, self.back):
            end.setblocking(False)
            end.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4 << 20)
        self.host, self.guest = ('127.0.0.1', port), None
        self.silent_until, self.over = 0.0, False
        self.carried = self.lost = 0

    def cut(self, seconds):
        self.silent_until = time.monotonic() + seconds

    def run(self):
        due, number = [], 0
        while not self.over:
            now = time.monotonic()
            while due and due[0][0] <= now:
                _, _, end, packet, to = heapq.heappop(due)
                try:
                    end.sendto(packet, to)
                except OSError:
                    pass
            for end in select.select([self.front, self.back], [], [], max(0, min(0.05, due[0][0] - now)) if due else 0.05)[0]:
                now = time.monotonic()
                for _ in range(64):
                    try:
                        packet, who = end.recvfrom(2048)
                    except OSError:
                        break
                    if end is self.front:
                        self.guest, other, to = who, self.back, self.host
                    else:
                        other, to = self.front, self.guest
                    if to is None or now < self.silent_until or self.dice.random() < self.loses:
                        self.lost += 1
                        continue
                    self.carried += 1
                    number += 1
                    late = self.trip / 2 + self.dice.random() * self.shakes
                    if late > 0:
                        heapq.heappush(due, (now + late, number, other, packet, to))
                        continue
                    try:
                        other.sendto(packet, to)
                    except OSError:
                        pass
        self.front.close()
        self.back.close()


class Game:
    """One of the two programs, and everything that it says, with the time when it did."""

    def __init__(self, given, name, folder, options, commands='', fast=True, seed=1):
        self.name, self.folder, self.lines = name, folder, []
        folder.mkdir(parents=True, exist_ok=True)
        (folder / 'nova-stage.txt').write_text(commands)
        call = [given.program, *['--additions', given.pack] * (given.pack != '-'), '--saves', str(folder), '--hidden', '--strict', '--seed', str(seed),
                '--screen', '320x240', *['--fast'] * fast,
                *map(str, options), given.original]
        home = folder.parent / (folder.name + '_home')
        home.mkdir(exist_ok=True)
        self.log = open(folder.parent / (name + '.txt'), 'w', buffering=1, encoding='utf-8')
        self.log.write('# ' + ' '.join(call).replace(given.online or '\0', 'ONLINE') + '\n')
        self.process = subprocess.Popen(call, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, start_new_session=True,
                                        env={**{key: value for key, value in os.environ.items() if key != 'XDG_CACHE_HOME'}, 'HOME': str(home), 'XDG_DATA_HOME': str(home / '.local/share')})
        self.reader = threading.Thread(target=self.read, daemon=True)
        self.reader.start()

    def read(self):
        for line in self.process.stdout:
            text = line.decode(errors='replace').rstrip('\n')
            self.lines.append((time.monotonic(), text))
            self.log.write(text + '\n')
        self.log.close()

    def find(self, what, after=0):
        """The place of the first line from `after` on that begins with it, or that it knows. None if there is none."""
        for i in range(after, len(self.lines)):
            if what.search(self.lines[i][1]) if hasattr(what, 'search') else self.lines[i][1].startswith(what):
                return i
        return None

    def wait_for(self, what, seconds, after=0):
        end = time.monotonic() + seconds
        while (place := self.find(what, after)) is None:
            if self.process.poll() is not None:
                self.reader.join(2)
                if (place := self.find(what, after)) is not None:
                    break
                raise RuntimeError(f'{self.name} ended with {self.process.returncode} before it said "{getattr(what, "pattern", what)}": ' + ' | '.join(text[:200] for _, text in self.lines[-3:]))
            if time.monotonic() > end:
                raise RuntimeError(f'{self.name} has not said "{getattr(what, "pattern", what)}" in {seconds} s, but: ' + ' | '.join(text[:200] for _, text in self.lines[-3:]))
            time.sleep(0.02)
        return place

    def kill(self):
        if self.process.poll() is None:
            os.killpg(self.process.pid, signal.SIGKILL)
        self.process.wait()
        self.reader.join(5)


def pressed(buttons, has_keys=False):
    """The option that presses them. With `has_keys` no controller is there at all, and he has only the keys of his computer."""
    buttons = buttons or f'9:{UP}:10'
    if not has_keys:
        return ['--input', buttons]
    return ['--keys', ','.join(f'{down}:{KEYS[int(button)]}:{up}' for down, button, up in (one.split(':') for one in buttons.split(',')))]


def where(part):
    """Up to which step its longest second went, if that was a pause that somebody notices."""
    return f' before step {part["longest_at"]}' if part['longest'] > 3 else ''


def files_of(folder):
    return {str(path.relative_to(folder)): path.read_bytes() for path in sorted(folder.rglob('*')) if path.is_file()}


def looks(quality, other=False):
    """The options of one of them. `other`: he has chosen everything differently from somebody who has never opened that page, his language, too."""
    display = f'HD2D="{int(quality > 0)}"\r\nHD2DQuality="{max(quality, 1)}"\r\n'
    if not other:
        return f'[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\n{display}[Preferences]\r\nLanguage="en"\r\n'
    return (f'[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\nVibration="0"\r\n[Display]\r\n{display}Camera="1"\r\nFrameRate="2"\r\nHD2DBlur="0"\r\nSmoothMotion="2"\r\n'
            'SquarePixels="1"\r\nIntegerScale="1"\r\n[Controls]\r\nButtonPictures="3"\r\nLetters="1"\r\nLookInvert="1"\r\nLookSpeed="9"\r\nTouchStick="0"\r\n'
            '[Preferences]\r\nLanguage="de"\r\nLantern="0"\r\nSeasons="0"\r\nAppList="0"\r\n')


def presses(seed, begin, end):
    """Somebody who presses anything: he walks, strikes, uses his item, lifts, and sometimes opens a page and closes it."""
    dice, found, at = random.Random(seed), [], begin
    while at < end:
        length = dice.choice((dice.randint(6, 40), dice.randint(40, 120)))
        found += [(at, way, at + length) for way in dice.choice(((UP,), (DOWN,), (LEFT,), (RIGHT,), (UP, LEFT), (UP, RIGHT), (DOWN, LEFT), (DOWN, RIGHT)))]
        for _ in range(dice.randint(0, 3)):
            down = at + dice.randint(0, length)
            found.append((down, dice.choice((B, A, A, X, Y, L, R, ZR)), down + dice.choice((2, 3, 4, 12, 40))))
        at += length + dice.randint(1, 12)
        if dice.random() < 0.04:
            found += [(at, START, at + 4), (at + 60, START, at + 64)]
            at += 90
    return ','.join(f'{down}:{button}:{up}' for down, button, up in sorted(found))


def counted(steps):
    """Without a number the program runs as for somebody who plays."""
    return ['--steps', steps] if steps else []


class Pair:
    """A host in a folder, and one guest after the other."""

    def __init__(self, given, name, port, commands, *, host='', steps=1000000, fast=True, seed=2, line=None, view=None, guest_view=None, keys=(False, False)):
        self.given, self.name, self.port, self.fast, self.seed, self.steps = given, name, port, fast, seed, steps
        traces = [f'{int(line.split()[0]) + 1} net trace' for line in commands if line.endswith('net invite')] * given.trace
        commands = sorted([*commands, *traces, *given.do], key=lambda line: int(line.split()[0]))
        self.keys = keys
        self.view = given.view if view is None else view
        self.guest_view = self.view if guest_view is None else guest_view
        if given.guest_view >= 0:
            self.guest_view = given.guest_view
        self.folder = given.keep / re.sub(r'\W+', '_', name)
        if self.folder.exists():
            shutil.rmtree(self.folder)
        self.line = None
        if not given.online:
            self.line = line or Line(port, seed=seed)
            self.line.start()
        self.wrong, self.guests, self.parts, self.notes = [], [], [], []
        (self.folder / 'host').mkdir(parents=True)
        (self.folder / 'host/options.ini').write_text(looks(self.view, given.apart == 'host'))
        if given.old:
            commands = [line for line in commands if 'net ' not in line]
        # The page that asks him whether the friend may come in, if it is still there: he goes to "Yes" and presses it.
        # Not where both programs press for both heroes: there a button of his own would move him in his program only.
        direct = any(' net direct' in line for line in commands)
        asked = [int(line.split()[0]) for line in commands if line.endswith('net invite') and not direct]
        host = ','.join(filter(None, (host, *(f'{step + 50}:{UP}:{step + 54},{step + 70}:{A}:{step + 74}' for step in asked))))
        self.host = Game(given, 'host', self.folder / 'host', [*self.way(port), *(['--together', 'invite'] if given.old else []), *pressed(host, keys[0]), *counted(steps), *self.drawn(self.view)],
                         '\n'.join(commands) + '\n', fast, seed)
        self.asked, self.commands = 0, commands

    def way(self, port):
        return ['--through', 'epic', '--online', self.given.online] if self.given.online else ['--through', f'home:{port}']

    def drawn(self, quality):
        return ['--every-picture', '--every', str(self.given.pictures)] if quality and self.fast or self.given.pictures != 30 else []

    def guest(self, buttons='', steps=1000000, wait=300, folder='guest', does=''):
        """The next one who comes, as soon as the host has a code. He has played before, and nothing of that may change."""
        place = self.host.wait_for(CODE, wait, self.asked)
        self.asked = place + 1
        home = self.folder / folder
        if not home.exists():
            home.mkdir()
            (home / 'options.ini').write_text(looks(self.guest_view, self.given.apart == 'guest'))
            (home / 'records.ini').write_text('[Previous]\nScore="123"\n')
        commands = '1 day 7 3\n' + does + '230 state\n320 state\n400 net tell\n'  # what he has at home, and what he has there again
        (home / 'nova-stage.txt').write_text(commands)
        before = files_of(home)
        one = Game(self.given, f'guest_{len(self.guests) + 1}', home, [*self.way(self.port + 1), '--together', 'join:' + CODE.search(self.host.lines[place][1])[1], *pressed(buttons, self.keys[1]),
                                                                        *counted(steps), *self.drawn(self.guest_view)], commands, self.fast, self.seed + 40)
        one.before, one.asked = before, place
        self.guests.append(one)
        one.wait_for(TAKES, 90)
        return one

    def end(self, limit, killed=()):
        """Waits until all have ended, and looks at everything that they have said and written."""
        games, end = [self.host, *self.guests], time.monotonic() + limit
        while time.monotonic() < end and any(game.process.poll() is None for game in games):
            time.sleep(0.1)
            for one in self.guests:  # he is at home again, and his own stage has gone on: nobody has to wait for him
                if self.host.process.poll() is not None and one.process.poll() is None and one.find('[stage] 400 tells', one.find(HOME) or 10 ** 9) is not None:
                    one.kill()
                    killed = [*killed, one]
            if self.host.process.poll() is not None:
                end = min(end, time.monotonic() + 40)
        for game in games:
            if game.process.poll() is None:
                self.wrong.append(f'{game.name} has not ended, its last words: ' + ' | '.join(text[:160] for _, text in game.lines[-3:]))
                game.kill()
            game.reader.join(5)
            if game.process.returncode != 0 and game not in killed and not any(game.name + ' has not ended' in one for one in self.wrong):
                self.wrong.append(f'{game.name} ended with {game.process.returncode}: ' + ' | '.join(text[:200] for _, text in game.lines[-4:]))
            errors = [text for _, text in game.lines if 'script error' in text or text.startswith('error') or '] error' in text or ' error: ' in text]
            if errors:
                self.wrong.append(f'{game.name}: {len(errors)} errors, the first: {errors[0][:260]}')
        if self.line:
            self.line.over = True
        for i, one in enumerate(self.guests):
            until = self.guests[i + 1].asked if i + 1 < len(self.guests) else len(self.host.lines)
            self.compare(one, one.asked, until)
            after = files_of(one.folder) if i + 1 == len(self.guests) or self.guests[i + 1].folder != one.folder else self.guests[i + 1].before
            changed = sorted(name for name in one.before.keys() | after.keys() if one.before.get(name) != after.get(name))
            if changed:
                self.wrong.append(f'the files of {one.name} have changed: ' + ', '.join(changed))
        return not self.wrong

    def compare(self, guest, begin, until):
        host = self.host.lines
        sent = [i for i in range(begin, until) if host[i][1].startswith(SENDS)]
        taken = [i for i, (_, text) in enumerate(guest.lines) if text.startswith(TAKES)]
        if not sent or not taken:
            return self.wrong.append(f'{guest.name} never had the game')
        close = next((i for i in range(sent[-1], until) if host[i][1].startswith(ALONE)), until)
        left = next((i for i in range(taken[-1], len(guest.lines)) if guest.lines[i][1].startswith(HOME)), len(guest.lines))
        ours, theirs = host[sent[-1] + 1:close], guest.lines[taken[-1] + 1:left]
        sums = [{int(m[1]): m[2] for m in (SUM.match(text) for _, text in lines) if m} for lines in (ours, theirs)]
        both = sorted(sums[0].keys() & sums[1].keys())
        alike = sum(sums[0][n] == sums[1][n] for n in both)
        part = {'who': guest.name, 'seconds': len(both), 'alike': alike, 'copies': len(sent) - 1, 'bytes': int(re.search(r'sending (\d+)', host[sent[0]][1])[1])}
        delays = [int(m[4]) for m in (SUM.match(text) for _, text in ours + theirs) if m]
        times = [(stamp, int(SUM.match(text)[1])) for stamp, text in ours if SUM.match(text)]
        gaps = [b[0] - a[0] for a, b in zip(times, times[1:])]
        longest = max(range(len(gaps)), key=gaps.__getitem__, default=None)
        part.update(delay=(min(delays), max(delays)) if delays else (0, 0), longest=max(gaps, default=0), pace=60 * len(gaps) / sum(gaps) if gaps else 0,
                    longest_at=0 if longest is None else times[longest + 1][1], waited=sum(max(0, gap - 1.03) for gap in gaps), silent=sum(text.startswith('Together: silent') for _, text in ours))
        self.parts.append(part)
        if len(sent) > 1:
            self.wrong.append(f'the game was sent {len(sent) - 1} times again')
        for name, lines in (('host', host[begin:until]), (guest.name, guest.lines)):
            for i, (_, text) in enumerate(lines):
                if DIFFERS.match(text):
                    self.wrong.append(f'{name}: {text[:300]}' + (f' / {lines[i + 1][1][:1500]}' if i + 1 < len(lines) and lines[i + 1][1].startswith('Together:') else ''))
                    break
        if alike != len(both) or not both:
            self.wrong.append(f'{alike} of {len(both)} sums are the same')
        direct = any(' net direct' in line for line in self.commands)
        own = OWN if direct else OWN + BOTS
        a, b = ([text for _, text in lines if not text.startswith(own) and (direct or not ORDER.match(text))] for lines in (host[sent[0] + 1:close], guest.lines[taken[0] + 1:left]))
        for i in range(min(len(a), len(b))):
            if a[i] != b[i]:
                if a[i].startswith('[trace]') and b[i].startswith('[trace]'):
                    ours, theirs = a[i].split(), b[i].split()
                    ours, theirs = ([word for word in one if word not in other] for one, other in ((ours, theirs), (theirs, ours)))
                    earlier = [text for text in a[max(0, i - 400):i] if not text.startswith('[trace]')][-1:]
                    self.wrong.append(f'the first step that differs is {a[i].split()[1]}, after "{"".join(earlier)[:160]}":\n        host   {" ".join(ours)[:600]}\n        guest  {" ".join(theirs)[:600]}')
                    break
                place = next((PLACE.search(text)[0] for text in reversed(a[:i]) if PLACE.search(text)), 'nowhere yet')
                self.wrong.append(f'the logs part after {i} lines, {place}:\n        both   {a[i - 1][:200] if i else ""}\n        host   {a[i][:240]}\n        guest  {b[i][:240]}')
                break

    def needs(self, game, what, why):
        """Something that has to stand in its log."""
        if game.find(what) is None:
            self.wrong.append(f'{why}: "{getattr(what, "pattern", what)}" is not in the log of {game.name}')

    def tell(self, more=''):
        parts = '; '.join(f'{p["seconds"]} s together, {p["alike"]} sums the same, delay {p["delay"][0]} to {p["delay"][1]}, {p["pace"]:.0f} steps/s, longest second {p["longest"]:.1f} s{where(p)}, '
                          f'waited {p["waited"]:.1f} s, {p["bytes"] // 1024} KiB' for p in self.parts)
        print(f'{"right" if not self.wrong else "WRONG"}  {self.name}: {parts}{more}' + ''.join(f'\n      {one}' for one in dict.fromkeys(self.wrong)), flush=True)
        for home in self.folder.glob('*_home'):
            shutil.rmtree(home, ignore_errors=True)
        return not self.wrong

    def stop(self):
        for game in [self.host, *self.guests]:
            game.kill()
        if self.line:
            self.line.over = True


STILL = []  # when this computer itself stood still, and for how long: a line that breaks then says nothing about the game


def watch_the_computer():
    before = time.monotonic()
    while True:
        time.sleep(0.2)
        now = time.monotonic()
        if now - before > 2:
            STILL.append((before, now))
        before = now


def broke(pair):
    """Nobody was to go. If the line broke all the same: where, and how long both had said nothing."""
    for game in (pair.host, *pair.guests):
        texts = [text for _, text in game.lines]
        if 'Together: gone' not in texts:
            continue
        i = texts.index('Together: gone')
        others = [one for one in (pair.host, *pair.guests) if one is not game]
        if any(one.process.returncode == 0 and any(ENDS.match(text) for _, text in one.lines[-20:]) for one in others):
            continue  # that one was through with its play, and has closed its program some steps earlier
        at, before = game.lines[i][0], next((stamp for stamp, text in reversed(game.lines[:i]) if not text.startswith('Together: silent')), 0)
        place = next((PLACE.search(text)[0] for text in reversed(texts[:i]) if PLACE.search(text)), 'nowhere yet')
        still = sum(min(at, end) - max(before, begin) for begin, end in STILL if end > before and begin < at)
        pair.wrong.append(f'the line broke, {game.name} at {place}, {at - before:.1f} s after its last word' + f'; this computer stood still for {still:.1f} s of them' * (still > 0))


def played(pair, play, *arguments, **more):
    """One play from its beginning to its verdict. Whatever goes wrong with it is told, and the others go on."""
    try:
        more = play(pair, *arguments, **more) or ''
    except RuntimeError as error:
        pair.wrong.append(str(error))
        pair.stop()
        more = ''
    return pair.tell(more)


def went(pair):
    broke(pair)
    ways = [m for m in (PLAYED.match(text) for _, text in pair.host.lines) if m and not m[2].endswith('s')]
    lost = [f'hero {m[1] or 0} floor {m[2]} {m[4]}' for m in ways if 'WINS' not in m[4] and 'stairs' not in m[4] and 'goes on' not in m[4]]
    return f', {len(ways)} ways, the last: ' + (f'floor {ways[-1][2]} {ways[-1][4]} at step {ways[-1][9]}' if ways else 'none') + (', ' + '; '.join(lost[:4]) if lost else '')


def one_floor(given, port, floor, seed):
    commands = ['1 day 5 10', '2 play 0', f'60 floor {floor}', '120 safe', f'121 dice {seed}', '200 net invite', '390 auto press up 40', '391 auto wait 20', '400 auto minds', '401 auto party',
                f'402 auto play {given.steps}', '403 auto end']

    def play(pair):
        pair.guest()
        pair.end(given.limit * 60)
        return went(pair)
    return played(Pair(given, f'floor {floor} seed {seed}' + (f' quality {given.view}' if given.view else ''), port, commands, seed=seed), play)


LIKE = re.compile(r'^\[like\] (\d+) (?:global (\w+) |(hero \d \w+) (\d+) )(.*)$')


def likes_of(game):
    """Everything that a program has told after `net likes`: {(step, whose, which one, variable): value}"""
    found = {}
    for _, text in game.lines:
        if m := LIKE.match(text):
            if m[2]:
                found[int(m[1]), 'global', '', m[2]] = m[5]
                continue
            first, *others = re.split(r'  (?=\w+=)', m[5])
            found[int(m[1]), m[3], m[4], 'place'] = first
            for other in others:
                name, _, value = other.partition('=')
                found[int(m[1]), m[3], m[4], name] = value
    return found


def alike(given, port, floor, seed):
    """Not only where everything stands, as the sums ask, but every variable that there is, in both programs. What belongs to one device differs, and is told, too:
    whoever reads the list has to know that nothing in the adventure asks for it."""
    at = [step for step in range(700, given.steps, 400)]
    commands = ['1 day 5 10', '2 play 0', f'60 floor {floor}', '120 safe', f'121 dice {seed}', '200 net invite', '201 net direct', '390 auto press up 40', '391 auto wait 20',
                '400 auto minds', '401 auto party', f'402 auto play {given.steps}', '403 auto end', *(f'{step} net likes {step + 1} {step + 1}' for step in at)]

    def play(pair):
        guest = pair.guest()
        pair.end(given.limit * 60)
        ours, theirs, told = likes_of(pair.host), likes_of(guest), {}
        both = {step for step, *_ in theirs}
        for key in sorted(ours.keys() | theirs.keys()):
            step, whose, which, name = key
            if step in both and ours.get(key) != theirs.get(key):
                told.setdefault((whose, name), []).append((step, which, ours.get(key, 'nothing'), theirs.get(key, 'nothing')))
        lines = [f'{len(ours)} values of the host and {len(theirs)} of the guest, {len(told)} variables differ']
        for (whose, name), cases in sorted(told.items()):
            step, which, a, b = cases[0]
            cut = next((i for i, (c, d) in enumerate(zip(a, b)) if c != d), min(len(a), len(b)))
            lines.append(f'{whose} {name}: {len(cases)} times, first in step {step}: ...{a[max(0, cut - 40):cut + 60]} | ...{b[max(0, cut - 40):cut + 60]}')
        (pair.folder / 'differ.txt').write_text('\n'.join(lines) + '\n')
        print('\n   '.join(lines), flush=True)
        return went(pair)
    return played(Pair(given, f'alike on floor {floor} seed {seed}' + (f' quality {given.view}' if given.view else ''), port, commands, seed=seed), play)


def whole(given, port, seed, direct=False):
    after = ['party', *CASTLE, *[f'play {200000 if direct else given.steps}'] * 26, 'end']
    commands = ['1 day 5 10', '2 auto minds', *(f'1345 auto {words}' for words in (*FIELD, *BANG)), '4690 safe', '4700 net invite',
                *['4701 net direct'] * direct,  # `safe` is for both in both programs, that of a bot only in his own
                *(f'4800 auto {words}' for words in after)]
    if given.begin:  # on a later floor
        commands = ['1 day 5 10', '2 play 0', f'60 floor {given.begin}', '120 safe', f'121 dice {seed}', '200 net invite', *['201 net direct'] * direct, '390 auto press up 40', '391 auto wait 20',
                    '400 auto minds', *(f'401 auto {words}' for words in (after[0], *after[1 + len(CASTLE):]))]

    def play(pair):
        pair.guest()
        pair.end(given.limit * 60)
        if direct and not any('WINS' in text for _, text in pair.host.lines):
            pair.wrong.append('they have not won')
        return went(pair)
    name = f'adventure {seed}' + ', direct' * direct + f' from floor {given.begin}' * (given.begin > 0) + (f' quality {given.view}' if given.view else '')
    return played(Pair(given, name, port, commands, host='' if given.begin else BUTTONS, seed=seed), play)


LINES = {  # there and back, how much later some are, how many are lost of a hundred, and for how long nothing comes through
    'a good line': (0.020, 0.002, 0, 0), '80 ms': (0.080, 0.004, 0, 0), '80 ms, 1 lost': (0.080, 0.004, 1, 0), '80 ms, 5 lost': (0.080, 0.004, 5, 0),
    '150 ms': (0.150, 0.008, 0, 0), '150 ms, 5 lost': (0.150, 0.008, 5, 0), '250 ms': (0.250, 0.010, 0, 0), '250 ms, 5 lost': (0.250, 0.010, 5, 0),
    '80 ms, in no order, 5 lost': (0.080, 0.060, 5, 0), 'silent for 5 s': (0.080, 0.004, 1, 5), 'silent for 40 s': (0.080, 0.004, 1, 40),
}


def one_line(given, port, name, seed):
    trip, shakes, loses, silent = LINES[name]
    seconds, floor = given.seconds, 1 + seed % 11
    commands = ['1 day 5 10', '2 play 0', f'60 floor {floor}', '120 safe', f'121 dice {seed}', '300 net invite', *(f'{step} safe' for step in range(600, 60 * seconds, 300)), f'{60 * seconds - 60} net tell']

    def play(pair):
        guest = pair.guest(presses(seed + 7, 420, 60 * seconds), steps=60 * seconds + 400 + 60 * silent)
        if silent:
            time.sleep(seconds / 4)
            pair.line.cut(silent)
        pair.end(seconds * 2 + silent + 60)
        if silent > 10:
            pair.needs(pair.host, ALONE, 'the host plays on')
            pair.needs(guest, HOME, 'the guest is in his own game again')
        elif silent:
            pair.needs(pair.host, 'Together: back', 'they go on')
        return f', {pair.line.lost} of {pair.line.lost + pair.line.carried} packets lost' if pair.line else ', through Epic'
    return played(Pair(given, f'{name}, floor {floor} seed {seed}', port, commands, host=presses(seed, 420, 60 * seconds), steps=60 * seconds, fast=False, seed=seed,
                       line=Line(port, trip, shakes, loses / 100, seed)), play)


# A name, the commands of the stage, what the host presses beside them, and how it ends. In all of them both press anything as soon as the guest is there, if not `still`
BEGIN = ['1 day 5 10', '2 play 0']
SCENES = {
    'he comes in the forest': (['690 state', '700 net invite'], '', {}),
    'he comes while Link walks into the forest': (['1180 net invite', '1700 state', '1710 as 1 state'], BUTTONS, {'still': True, 'title': True}),
    'one goes on in the forest and the other stays behind': (['300 net invite', '1500 state', '1510 as 1 state'], f'700:{UP}:1300,900:{RIGHT}:935', {'still': True}),
    'he comes in the middle of floor 3': (['60 floor 3', '121 dice 5', '300 room 5', '600 net invite'], '', {}),
    'he comes in a shop': (['60 floor 3', '121 dice 5', '300 room {shop}', '500 state', '600 net invite'], '', {}),
    'he comes while they fight with the boss of floor 3': (['60 floor 3', '121 dice 5', '300 room boss', '620 net invite'], '', {}),
    'he comes while they fight with the boss of floor 11': (['60 floor 11', '121 dice 5', '300 room boss', '620 net invite'], '', {}),
    'he comes while the bag is open': (['60 floor 3', '121 dice 5', '630 state', '640 net invite'], f'590:{START}:594,900:{START}:904', {'still': True}),
    'he comes while the pause page is open': (['60 floor 3', '121 dice 5', '630 state', '640 net invite'], f'590:{SELECT}:594,900:{B}:904', {'still': True}),
    'he comes while the map is open': (['60 floor 3', '121 dice 5', '630 state', '640 net invite'], f'590:{Y}:594,900:{Y}:904', {'still': True}),
    'he comes 10 steps after the stairs': (['60 floor 3', '121 dice 5', '600 floor 5', '610 net invite'], '', {}),
    'he comes 60 steps after the stairs': (['60 floor 3', '121 dice 5', '600 floor 5', '660 net invite'], '', {}),
    'he comes 100 steps after the stairs': (['60 floor 3', '121 dice 5', '600 floor 5', '700 net invite'], '', {}),
    'he comes 150 steps after the stairs': (['60 floor 3', '121 dice 5', '600 floor 5', '750 net invite'], '', {}),
    'he goes and comes back': (['60 floor 3', '121 dice 5', '500 net invite', '1300 net leave 1', '1690 net tell', '1700 net invite', '2800 net tell'], '', {'again': True}),
    'the host goes': (['60 floor 3', '121 dice 5', '500 net invite', '1500 net leave 0', '1700 net tell'], '', {'home': True}),
    "the guest's program is killed": (['60 floor 3', '121 dice 5', '500 net invite', '100000 net tell'], '', {'kill': 'guest'}),
    "the host's program is killed": (['60 floor 3', '121 dice 5', '500 net invite'], '', {'kill': 'host'}),
    'the second one falls and is raised': (['60 floor 3', '121 dice 5', '500 net invite', '800 as 1 call HealthAdd -99', '900 state', '1000 auto raise', '1500 state', '1510 as 1 state'], '', {'still': True}),
    'the first one falls and is raised': (['60 floor 3', '121 dice 5', '500 net invite', '800 call HealthAdd -99', '900 state', '1000 as 1 auto raise', '1500 state', '1510 as 1 state'], '', {'still': True}),
    'both fall': (['60 floor 3', '121 dice 5', '500 net invite', '800 as 1 call HealthAdd -99', '900 call HealthAdd -99', '1500 state', '2400 state', '2410 net tell'], f'1600:{A}:1604', {'still': True}),
    'the host saves in the tent and goes on alone tomorrow': (['60 floor 5', '121 dice 5', '300 net invite', '700 save 6', '1000 spawn oSave', '1150 state', '1200 floor 7', '1700 state', '1710 net tell'],
                                                               f'1050:{A}:1054', {'still': True, 'alone': 'floor 7'}),
}


def shop_of(given, floor, seed):
    """The number of a room with a shop on that floor."""
    folder = given.keep / 'shop'
    folder.mkdir(parents=True, exist_ok=True)
    (folder / 'options.ini').write_text(looks(0))
    game = Game(given, 'rooms', folder / 'saves', ['--steps', 330, '--input', '9:12:10'], '\n'.join([*BEGIN, f'60 floor {floor}', f'121 dice {seed}', '300 rooms']) + '\n', True, 2)
    game.process.wait(400)
    game.reader.join(5)
    text = next((text for _, text in game.lines if text.startswith('[stage] 300 rooms')), '')
    found = re.search(r', (\d+) shop', text)
    return found[1] if found else None


def one_scene(given, port, name):
    commands, buttons, how = SCENES[name]
    if any('{shop}' in line for line in commands):
        floor = int(re.search(r'\d+ floor (\d+)', ' '.join(commands))[1])
        shop, floor = next(((room, f) for f in range(floor, 14) if (room := shop_of(given, f, 5))), (None, 0))
        if shop is None:
            print('WRONG  no floor has a shop', flush=True)
            return False
        commands = [re.sub(r'floor \d+', f'floor {floor}', line).replace('{shop}', shop) for line in commands]
    from_title = how.get('title')  # with the film that leads into the adventure
    commands = sorted([*BEGIN[:1 if from_title else 2], *([] if 'fall' in name or from_title else ['120 safe']), *commands], key=lambda line: int(line.split()[0]))
    begin = max(int(line.split()[0]) for line in commands if 'net invite' in line and not line.startswith('1700'))
    steps = 100000 if how.get('kill') else 3000
    anything = '' if how.get('still') else presses(len(name), begin + 60, 6000)

    def play(pair):
        guest = pair.guest('' if how.get('still') else presses(len(name) + 1, 300, 6000), steps=100000 if how.get('kill') == 'guest' else 8000)
        killed = []
        if how.get('kill'):
            killed = [pair.host if how['kill'] == 'host' else guest]
            guest.wait_for('Together: step 300 sum', 60)
            killed[0].kill()
            if how['kill'] == 'guest':
                pair.host.wait_for(ALONE, 60)
                time.sleep(3)
                pair.host.kill()
                killed.append(pair.host)
        if how.get('again'):
            guest.wait_for(HOME, 60)
            guest.process.wait(120)
            pair.guest(presses(len(name) + 2, 300, 6000), steps=8000)
        pair.end(given.limit * 60, killed)
        if how.get('kill') == 'host' or how.get('home') or how.get('again'):
            pair.needs(guest, HOME, 'he is in his own game again')
            pair.needs(guest, '[state] 320', 'his own stage goes on')
        if how.get('again'):
            pair.needs(pair.host, ALONE, 'the host plays on')
            pair.needs(pair.host, 'Together: heroes 1', 'he steps back into the host')
        if 'raised' in name:
            pair.needs(guest if name.startswith('the first') else pair.host, re.compile('has got his friend up'), 'his friend raises him')
        if how.get('alone'):
            states = '\n'.join(f'{step} state' for step in range(300, 901, 100))
            alone = Game(given, 'alone', pair.folder / 'host', ['--steps', 1000, '--input', f'60:{A}:64,500:{UP}:560'], f'1 day 5 11\n2 menu\n50 state\n{states}\n', True, 77)
            alone.process.wait(120)
            alone.reader.join(5)
            pair.needs(alone, re.compile(r'\[state\] 50 .*Continue'), 'the menu offers the saved adventure')
            pair.needs(alone, re.compile(r'\[state\] [5-9]00 playing; ' + how['alone']), 'he goes on with it alone')
            if alone.process.returncode != 0:
                pair.wrong.append(f'alone it ended with {alone.process.returncode}: ' + ' | '.join(text[:200] for _, text in alone.lines[-3:]))
    return played(Pair(given, name + (f' quality {given.view}' if given.view else ''), port, commands, host=','.join(filter(None, (buttons, anything))), steps=steps, seed=11), play)


def first_start(given, port, seed):
    # Whenever he knocks. The page takes nothing in its first 20 steps: were A much later than the way to "Yes", it could be the first press that counts, and say no
    yes = ','.join(f'{step}:{UP}:{step + 4},{step + 5}:{A}:{step + 9}' for step in range(650, 60 * 60 * int(given.limit), 120))

    def play(pair):
        guest = pair.guest(steps=None)
        at = guest.lines[guest.find(TAKES)][0]
        end = at + 60 * given.limit
        while time.monotonic() < end and guest.find('Together: step 600 sum') is None and all(game.find('Together: gone') is None and game.process.poll() is None for game in (pair.host, guest)):
            time.sleep(0.1)
        pair.needs(guest, 'Together: step 600 sum', 'they have not played for ten seconds together')
        for game in (pair.host, guest):
            for what in (DIFFERS, 'Together: gone'):
                if game.find(what) is not None:
                    pair.wrong.append(f'{game.name}: {game.lines[game.find(what)][1][:200]}')
        begun = guest.find('Together: step 60 sum')
        pair.stop()
        return f'the first second together was over {guest.lines[begun][0] - at:.1f} s after he had the game' if begun is not None else ''
    return played(Pair(given, f'first start {seed}' + (f' quality {given.view}' if given.view else ''), port, ['1 day 5 10', '2 play 0', '60 floor 3', f'121 dice {seed}', '300 room 5', '600 net invite',
                       *(f'{step} safe' for step in range(610, 60 * 60 * int(given.limit), 300))], host=yes, steps=None, fast=False, seed=seed), play)


def with_devices(given, port, host_has, guest_has):
    """Each walks to and fro with what he has at home. Whatever the other one plays with, both heroes have to move."""
    def walk(begin):
        # He has pressed something before they meet, as everybody has who comes through the menu: from then on the library knows whose device it is
        return f'100:{DOWN}:104,130:{UP}:134,' + ','.join(f'{step}:{RIGHT if step // 100 % 2 else LEFT}:{step + 60}' for step in range(begin, 3000, 100))

    def play(pair):
        pair.guest(walk(500), steps=8000, does='2 menu\n')  # its pages ask whose the devices are, and none of that may come along into the adventure
        pair.end(given.limit * 60)
        said = '\n'.join(text for _, text in pair.host.lines)
        for hero, where_he_is in (('host', r'^\[state\] \d+ playing; .*Link at (\d+,\d+)'), ('guest', r'^\[stage\] \d+ hero 1: playing; .*Link at (\d+,\d+)')):
            places = set(re.findall(where_he_is, said, re.M))
            if len(places) < 3:
                pair.wrong.append(f'the {hero} does not walk: {" ".join(sorted(places)) or "nowhere told"}')
    looks_at = [line for step in range(900, 2500, 130) for line in (f'{step} state', f'{step + 1} as 1 state')]
    return played(Pair(given, f'{host_has} and {guest_has}' + (f' quality {given.view}' if given.view else ''), port, [*BEGIN, '60 floor 3', '120 safe', '121 dice 5', '300 net invite', *looks_at],
                       host=walk(700), steps=2600, seed=11, keys=(host_has == 'keys', guest_has == 'keys')), play)


def own_play(given, port):
    """The smallest one that shows something: `play --do "60 floor 3" --do "300 net invite" --press "400:13:460" --press-too "400:12:460"`."""
    def play(pair):
        pair.guest(given.press_too, steps=given.steps + 2000)
        pair.end(given.limit * 60)
    commands = BEGIN
    return played(Pair(given, 'own play', port, commands, host=given.press, steps=given.steps, fast=not given.clock, seed=int(given.seeds.split(',')[0])), play)


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('program')
    parser.add_argument('pack', help='beyond.pack, or - for the one inside a release')
    parser.add_argument('original')
    parser.add_argument('kinds', nargs='+', choices=('floors', 'whole', 'direct', 'alike', 'lines', 'comings', 'devices', 'first', 'play'))
    parser.add_argument('--seeds', default='2,6,9')
    parser.add_argument('--floors', default='1,2,3,4,5,6,7,8,9,10,11,12,13')
    parser.add_argument('--only', default='', help='of the lines and comings those whose names have this')
    parser.add_argument('--view', type=int, default=0, metavar='QUALITY', help='in the HD-2D view, 1 to 4')
    parser.add_argument('--guest-view', type=int, default=-1, metavar='QUALITY', help='the guest sees it otherwise: 0 is the plain view')
    parser.add_argument('--apart', choices=('guest', 'host'), default='', help='he has chosen everything in his options differently from the other one, his language, too')
    parser.add_argument('--begin', type=int, default=0, metavar='FLOOR', help='where a whole adventure begins, if not at the title')
    parser.add_argument('--steps', type=int, default=60000, help='for one floor')
    parser.add_argument('--seconds', type=int, default=90, help='for one of the lines')
    parser.add_argument('--limit', type=float, default=8, metavar='MINUTES', help='for one play')
    parser.add_argument('--jobs', type=int, default=2)
    parser.add_argument('--port', type=int, default=21400, help='the first of those that are used. From 32768 on Linux gives them to other programs')
    parser.add_argument('--online', metavar='FILE', help='through Epic, with these settings')
    parser.add_argument('--do', action='append', default=[], metavar='COMMAND', help='for the stage, beside what the play tells it')
    parser.add_argument('--press', default='', help='what the host presses in it')
    parser.add_argument('--press-too', default='', help='and the guest')
    parser.add_argument('--pictures', type=int, default=30, metavar='N', help='as fast as it goes they draw every N-th step, 1 finds what only a picture breaks')
    parser.add_argument('--trace', action='store_true', help='tell in every step who has moved, to find the first one that differs')
    parser.add_argument('--clock', action='store_true', help='as fast as people play')
    parser.add_argument('--old', action='store_true', help='the stage of this program knows no `net`: it invites in step 240')
    parser.add_argument('--keep', type=Path, default=Path('build/friends'))
    given = parser.parse_args()
    seeds, floors = [int(seed) for seed in given.seeds.split(',')], [int(floor) for floor in given.floors.split(',')]
    all_works = {
        'floors': [(one_floor, floor, seed) for seed in seeds for floor in floors],
        'whole': [(whole, seed) for seed in seeds],
        'direct': [(whole, seed, True) for seed in seeds],
        'alike': [(alike, floor, seed) for seed in seeds for floor in floors],
        'lines': [(one_line, name, seeds[i % len(seeds)]) for i, name in enumerate(LINES) if given.only in name],
        'comings': [(one_scene, name) for name in SCENES if given.only in name],
        'devices': [(with_devices, host, guest) for host in ('controller', 'keys') for guest in ('controller', 'keys') if given.only in f'{host} and {guest}'],
        'first': [(first_start, seed) for seed in seeds],
        'play': [(own_play,)],
    }
    works = [work for kind in given.kinds for work in all_works[kind]]  # in the order in which they were named
    began = time.monotonic()
    threading.Thread(target=watch_the_computer, daemon=True).start()
    with ThreadPoolExecutor(given.jobs) as pool:
        ends = list(pool.map(lambda work: work[1][0](given, given.port + 2 * work[0], *work[1][1:]), enumerate(works)))
    print(f'{len(ends)} plays, {ends.count(False)} wrong, {time.monotonic() - began:.0f} s', flush=True)
    sys.exit(1 if False in ends else 0)


if __name__ == '__main__':
    main()
