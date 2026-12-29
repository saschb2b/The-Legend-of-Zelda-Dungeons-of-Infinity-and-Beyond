#!/usr/bin/env python3
"""One hidden game per player, through a separate UDP line per guest with a fixed round trip."""
import argparse
import heapq
import os
from pathlib import Path
import random
import selectors
import socket
import subprocess
import tempfile
import threading
import time

from online import CODE, ROOT, SUM, fill_memory


def port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.bind(('127.0.0.1', 0))
        return sock.getsockname()[1]


class Link:
    def __init__(self, host, delay, loss, seed):
        self.socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.socket.bind(('127.0.0.1', 0))
        self.port = self.socket.getsockname()[1]
        self.host = ('127.0.0.1', host)
        self.delay = delay / 2000
        self.loss = loss / 100
        self.random = random.Random(seed)
        self.until = 0
        self.one_way = False
        self.done = False
        self.thread = threading.Thread(target=self.forward)
        self.thread.start()

    def open(self, now, to):
        return now >= self.until or (self.one_way and to == self.host)

    def forward(self):
        guest = None
        queue = []
        number = 0
        while not self.done:
            now = time.monotonic()
            while queue and queue[0][0] <= now:
                _, _, to, packet = heapq.heappop(queue)
                if self.open(now, to):
                    self.socket.sendto(packet, to)
            self.socket.settimeout(max(0.0001, min(0.05, queue[0][0] - now)) if queue else 0.05)
            try:
                packet, peer = self.socket.recvfrom(2048)
            except socket.timeout:
                continue
            if peer != self.host:
                guest = peer
            to = guest if peer == self.host else self.host
            if to and self.open(time.monotonic(), to) and self.random.random() >= self.loss:
                number += 1
                heapq.heappush(queue, (time.monotonic() + self.delay, number, to, packet))

    def close(self):
        self.done = True
        self.thread.join()
        self.socket.close()


class Adventure:
    def __init__(self, args, folder):
        self.args = args
        self.folder = folder
        self.host = port()
        self.lines = {}
        self.players = {}
        self.sums = {}
        self.buffers = {}
        self.events = selectors.DefaultSelector()
        self.limit = time.monotonic() + args.timeout
        self.code = None
        self.notices = []
        self.visits = {}
        self.left = False
        self.bad_sum = False
        self.delays = set()
        self.expired = None

    steps = 90000

    def stage(self, i):
        lines = ['1 day 5 10', *(['2 menu'] if i else ['2 play 0', '60 floor 1', '205 safe'])]
        if not i and self.args.fault == 'journey':
            lines.append('11200 net leave 2')
        if not i and self.args.fault == 'leave':
            lines.append('2100 net leave 2')
        return lines

    def buttons(self, i):
        end = 65000 if self.args.fault == 'journey' else 15000
        return '206:12:210,' + ','.join(f'{at}:{12 + (n + i) % 4}:{at + 16},{at + 25}:0:{at + 28}' for n, at in enumerate(range(480, end, 103)))

    def start(self, i):
        folder = self.folder / str(i)
        folder.mkdir()
        (folder / 'options.ini').write_text(f'[Display]\nHD2D="{int(self.args.hd)}"\nHD2DQuality="1"\n')
        (folder / 'nova-stage.txt').write_text('\n'.join(self.stage(i)) + '\n')
        if i:
            self.lines[i] = Link(self.host, self.args.delay, self.args.loss, i)
        through = f'home:{self.lines[i].port if i else self.host}'
        command = [self.args.build / 'beyond', '--hidden', '--fast', '--strict', '--screen', '320x240', '--seed', str(2 + i),
                   '--saves', folder, '--additions', self.args.build / 'stage/beyond.pack', '--input', self.buttons(i),
                   '--through', through, '--steps', str(self.steps), '--together', 'invite' if not i else 'join:' + self.code, self.args.game]
        if self.args.fault == 'journey':
            command[1:1] = ['--every', '15']
        if self.args.fault == 'resync' and i == self.args.players - 1:
            command[-1:-1] = ['--set', 'oLink.x=12345@359']
        env = dict(os.environ, SDL_VIDEODRIVER='offscreen', SDL_AUDIODRIVER='dummy', LIBGL_ALWAYS_SOFTWARE='1', LP_NUM_THREADS='1')
        game = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env)
        self.events.register(game.stdout, selectors.EVENT_READ, i)
        self.players[i] = game
        self.buffers[i] = b''
        self.sums[i] = {}

    def wait(self, ready):
        while not ready():
            events = self.events.select(max(0, self.limit - time.monotonic()))
            if not events:
                raise RuntimeError('No matching steps before the time limit')
            for key, _ in events:
                i = key.data
                data = os.read(key.fd, 65536)
                if not data:
                    raise RuntimeError(f'{i} went home')
                with (self.folder / str(i) / 'output').open('ab') as log:
                    log.write(data)
                lines = (self.buffers[i] + data).split(b'\n')
                self.buffers[i] = lines.pop()
                for raw in lines:
                    line = raw.decode(errors='replace')
                    if line.startswith('[stage]') and ' error:' in line:
                        raise RuntimeError(f'{i} {line}')
                    if match := CODE.search(line):
                        self.code = match[1]
                    if line.startswith('Together:'):
                        self.notices.append((i, line))
                    if 'Together: received step' in line:
                        self.visits.setdefault(i, []).append(int(line.split()[-1]))
                    if i == self.expired and line in ('Together: gone', 'Together: back home'):
                        continue
                    if i == 2 and self.args.fault in ('leave', 'journey') and 'Together: back home' in line:
                        self.left = True
                        break
                    if self.args.fault == 'resync' and ' differs,' in line and i in (0, self.args.players - 1):
                        self.bad_sum = True
                        continue
                    if ' differs,' in line or 'Together: gone' in line or 'Together: back home' in line:
                        raise RuntimeError(f'{i} {line}')
                    if match := SUM.search(line):
                        frame, value, heroes, delay = match.groups()
                        entry = value, int(heroes)
                        if self.args.fault == 'resync' and i == self.args.players - 1 and len(self.visits[i]) < 2:
                            continue
                        for other in self.sums.values():
                            if other.get(int(frame), entry) != entry:
                                raise RuntimeError(f'{i} disagrees at {frame}')
                        self.sums[i][int(frame)] = entry
                        self.delays.add(int(delay))
                        if not 2 <= int(delay) <= 12:
                            raise RuntimeError(f'Bad delay {delay}')

    def together(self, seconds):
        count = len(self.players)
        first = max(max(sums, default=0) for sums in self.sums.values())
        def ready():
            end = min(max(sums, default=0) for sums in self.sums.values())
            return end >= first + seconds * 60 and all(sums.get(n, ('', 0))[1] == count for sums in self.sums.values()
                                                      for n in range(end - (seconds - 1) * 60, end + 1, 60))
        self.wait(ready)
        end = min(max(sums) for sums in self.sums.values())
        print(f'{count} programs, {self.args.delay} ms, {self.args.loss}% loss, {seconds} matching sums through {end}, last {self.sums[0][end][0]}', flush=True)

    def stop(self, i):
        game = self.players.pop(i)
        self.events.unregister(game.stdout)
        self.sums.pop(i)
        game.kill()
        game.wait()

    def journey(self):
        # Count game seconds from the first guest, so a slow machine has the same adventure.
        for i, second in enumerate((0, 40, 120), 1):
            if second:
                self.wait(lambda: min(max(s, default=0) for s in self.sums.values()) >= second * 60)
            self.start(i)
            self.together(5)
        self.wait(lambda: self.left)
        self.stop(2)
        self.together(5)
        self.start(4)
        self.together(5)
        self.expired = 3
        self.lines[3].until = time.monotonic() + 12
        self.wait(lambda: (0, 'Together: place 3 away') in self.notices)
        self.wait(lambda: time.monotonic() >= self.lines[3].until and self.sums[0][max(self.sums[0])][1] == 3)
        self.stop(3)
        self.together(5)
        self.start(5)
        self.together(self.args.seconds)
        self.check_copies()
        print(f'Guests at 0, 40 and 120 s. Place 2 left, place 3 silent for 12 s. Both returned. Delay {min(self.delays)} to {max(self.delays)} steps.')

    def check_copies(self):
        # A first picture that takes over a second can put a guest away and bring him back.
        places = {1: 1, 2: 2, 3: 3, 4: 2, 5: 3}
        for guest, place in places.items():
            received = self.visits.get(guest, [])
            if not received or any(i != place for i in received):
                raise RuntimeError(f'Unexpected places {self.visits}')
        for place in (1, 2, 3):
            returns = self.notices.count((0, f'Together: place {place} back'))
            extra = sum(len(self.visits[i]) - 1 for i in places if places[i] == place)
            if extra != returns:
                raise RuntimeError(f'Place {place} came back {returns} times and got {extra} fresh copies')
            if extra:
                print(f'Place {place} received {extra} fresh copies after silence.')

    def play(self):
        self.start(0)
        self.wait(lambda: self.code)
        if self.args.fault == 'journey':
            return self.journey()
        for i in range(1, self.args.players):
            self.start(i)
            if self.args.fault == 'resync' and i == self.args.players - 1:
                self.wait(lambda: len(self.visits.get(i, [])) == 2)
                if not self.bad_sum:
                    raise RuntimeError('No difference before replacement')
            self.together(self.args.seconds if i >= 2 else 2)
        if self.args.fault == 'resync':
            if self.visits != {i: [i, i] if i == self.args.players - 1 else [i] for i in range(1, self.args.players)}:
                raise RuntimeError(f'Unexpected copies {self.visits}')
            print('Only the guest with a bad sum got another copy')

        if self.args.fault in ('silence', 'one-way'):
            before = max(self.sums[0])
            self.lines[2].one_way = self.args.fault == 'one-way'
            self.lines[2].until = time.monotonic() + 3
            self.wait(lambda: (0, 'Together: place 2 away') in self.notices)
            self.wait(lambda: (0, 'Together: place 2 back') in self.notices)
            if max(self.sums[0]) <= before + 60:
                raise RuntimeError('The others waited for the missing guest')
            self.wait(lambda: len(self.visits[2]) == 2)
            self.together(5)
            if self.visits != {i: [i, i] if i == 2 else [i] for i in range(1, self.args.players)}:
                raise RuntimeError(f'Unexpected copies {self.visits}')
            print('Only place 2 caught up after three seconds away')
        if self.args.fault in ('leave', 'kill'):
            if self.args.fault == 'leave':
                self.wait(lambda: self.left)
            self.stop(2)
            self.together(4)
            self.start(4)
            self.together(5)
            if self.visits.get(4) != [2]:
                raise RuntimeError(f'Unexpected place after replacement {self.visits}')
            print('The new guest took the empty middle place')

    def close(self):
        for game in self.players.values():
            if game.poll() is None:
                game.kill()
            game.wait()
        self.events.close()
        for line in self.lines.values():
            line.close()


if __name__ == '__main__':
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build')
    parser.add_argument('--game', type=Path, default=os.environ.get('BEYOND_ORIGINAL', ROOT.parent / 'data'))
    parser.add_argument('--players', type=int, default=4, choices=[3, 4])
    parser.add_argument('--delay', type=int, default=40)
    parser.add_argument('--loss', type=int, default=0)
    parser.add_argument('--seconds', type=int, default=60)
    parser.add_argument('--timeout', type=int, default=360)
    parser.add_argument('--keep', type=Path)
    parser.add_argument('--hd', action='store_true', help='play in HD-2D')
    parser.add_argument('--fault', choices=['silence', 'one-way', 'leave', 'kill', 'resync', 'journey'])
    args = parser.parse_args()
    if args.fault == 'journey' and args.players != 4:
        parser.error('The journey is for four players')
    if args.fault == 'leave' and args.seconds > 5:
        parser.error('Use --seconds 5 or less so all guests arrive before the departure')
    with tempfile.TemporaryDirectory() as work:
        folder = args.keep or Path(work)
        folder.mkdir(exist_ok=True, parents=True)
        adventure = Adventure(args, folder)
        try:
            adventure.play()
        finally:
            adventure.close()
