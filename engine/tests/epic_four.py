#!/usr/bin/env python3
"""Four live devices. Run only on request, with a separate writable home for each."""
import argparse
import itertools
import os
from pathlib import Path
import re
import subprocess
import threading
import time


class Device:
    def __init__(self, given, number, relay, code=''):
        self.number = number
        home = given.build / 'epic-devices' / str(number)
        home.mkdir(mode=0o700, parents=True, exist_ok=True)
        env = dict(os.environ, HOME=str(home), XDG_DATA_HOME=str(home), XDG_CONFIG_HOME=str(home),
                   XDG_CACHE_HOME=str(home), BEYOND_TEST_ONLINE_RELAY='1' if relay else '0')
        call = [given.build / 'test_net_epic', '--online', given.settings, 'four']
        if code:
            call.extend([str(number), code])
        self.child = subprocess.Popen(call, cwd=home, env=env, text=True, errors='replace', stdin=subprocess.PIPE,
                                      stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        self.changed = threading.Condition()
        self.lines = []
        self.reader = threading.Thread(target=self.read)
        self.reader.start()

    def read(self):
        for line in self.child.stdout:
            with self.changed:
                self.lines.append((time.monotonic(), line.strip()))
                self.changed.notify_all()
        with self.changed:
            self.lines.append((time.monotonic(), 'ended'))
            self.changed.notify_all()

    def wait(self, pattern, after=0):
        end = time.monotonic() + 40
        with self.changed:
            cursor = 0
            while True:
                for stamp, text in self.lines[cursor:]:
                    if stamp < after:
                        continue
                    if text.startswith(('WRONG', 'ended', 'Four places require')):
                        raise RuntimeError(f'device {self.number}, expected {pattern}, got {text}')
                    match = re.fullmatch(pattern, text)
                    if match:
                        return match.groups()
                cursor = len(self.lines)
                if not self.changed.wait(end - time.monotonic()):
                    raise RuntimeError(f'device {self.number}, timed out waiting for {pattern}')

    def order(self, action, place):
        self.child.stdin.write(f'{action}{place}\n')
        self.child.stdin.flush()

    def stop(self):
        if not self.child.stdin.closed:
            self.child.stdin.close()

    def finish(self):
        self.stop()
        try:
            status = self.child.wait(timeout=12)
        except subprocess.TimeoutExpired:
            self.child.kill()
            self.child.wait()
            raise RuntimeError(f'device {self.number} did not close') from None
        self.reader.join()
        self.child.stdout.close()
        if status:
            raise RuntimeError(f'device {self.number} ended with {status}')


def run(given, order, relay):
    began = time.monotonic()
    path = 'relay' if relay else 'direct'
    players = {}
    places = {}
    visits = [0] * 4

    def say(text):
        print(f'{order} {path} {time.monotonic() - began:6.2f}s {text}', flush=True)

    def start(n):
        players[n] = Device(given, n, relay, code)

    def knock(n, since):
        place, visit = map(int, host.wait(f'knock {n} ([123]) ([0-9]+)', since))
        if place in places.values() or visit != visits[place] + 1:
            raise RuntimeError('a place or visit was reused')
        visits[place] = visit
        places[n] = place

    def admit(n):
        since = time.monotonic()
        host.order('y', places[n])
        for device in (host, players[n]):
            actual, = device.wait(f'open {n} (direct|relay)', since)
            if actual != path:
                raise RuntimeError(f'expected {path}, got {actual}')

    def sums():
        since = time.monotonic()
        result = []
        for n in sorted(places):
            count, total = host.wait(f'sum {n} ([0-9]+) ([0-9a-f]+)', since)
            other, = players[n].wait(f'sum {n} {count} ([0-9a-f]+)')
            if total != other:
                raise RuntimeError(f'visitor {n} differs at {count}')
            result.append(f'{n}/{count}/{total}')
        say('matched visitor/packets/sum ' + ' '.join(result))

    def leave(n):
        since = time.monotonic()
        players.pop(n).finish()
        host.wait(f'left {n} {places.pop(n)}', since)
        say(f'visitor {n} left')

    host = Device(given, 0, relay)
    players[0] = host
    try:
        code, = host.wait(r'code ([0-9-]+)')
        say('open')
        for place, n in enumerate(map(int, order), 1):
            since = time.monotonic()
            start(n)
            knock(n, since)
            if order == '123' and n == 2:
                host.order('n', places.pop(n))
                players[n].wait('refused')
                players.pop(n).finish()
                say('refused, same device tries again')
                since = time.monotonic()
                start(n)
                knock(n, since)
            if places[n] != place:
                raise RuntimeError('wrong arrival order')
            admit(n)
            say(f'visitor {n} admitted at {place}')
        sums()
        if order == '123':
            start(4)
            players[4].wait('full')
            players.pop(4).finish()
            say('fifth saw full')
            leave(2)
            since = time.monotonic()
            start(4)
            knock(4, since)
            if places[4] != 2:
                raise RuntimeError('wrong replacement place')
            admit(4)
            say('replacement at 2')
            sums()
            since = time.monotonic()
            host.order('c', 2)
            host.wait('silent 4', since)
            players[4].wait('silent 4', since)
            elapsed, = host.wait(r'cut 4 ([0-9.]+)', since)
            players[4].wait('gone')
            players.pop(4).finish()
            places.pop(4)
            say(f'line 2 cut for {elapsed}s, host ended it')
            sums()
            leave(3)
            since = time.monotonic()
            start(2)
            start(3)
            knock(2, since)
            knock(3, since)
            say('two knocks waiting at once')
            admit(3)
            admit(2)
            sums()
        since = time.monotonic()
        host.stop()
        for n in places:
            players[n].wait('gone', since)
        host.wait('Left the lobby[.]', since)
        say('host closed the lobby, three guests saw gone')
    finally:
        for device in players.values():
            device.stop()
        errors = []
        for device in players.values():
            try:
                device.finish()
            except RuntimeError as error:
                errors.append(str(error))
        if errors:
            raise RuntimeError(', '.join(errors))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build', type=Path)
    parser.add_argument('settings', type=Path)
    parser.add_argument('--order', choices=[''.join(p) for p in itertools.permutations('123')])
    parser.add_argument('--relay', action='store_true')
    args = parser.parse_args()
    args.build = args.build.resolve()
    args.settings = args.settings.resolve()
    for arrival in [args.order] if args.order else map(''.join, itertools.permutations('123')):
        run(args, arrival, args.relay)
