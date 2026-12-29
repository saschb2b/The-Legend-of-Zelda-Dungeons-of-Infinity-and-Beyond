#!/usr/bin/env python3
"""Somebody walks to everything there is to do in a room, and back to its door: walks.py PROGRAM PACK ORIGINAL [--view]

PLACES lists rooms with the place behind their door and those before their things, in pixels from the corner of the room. The game says where one
bumps into something (`walls`, tools/stage/), this looks for a way that keeps away from it, and then holds the buttons down for as long as that
takes. Link has to arrive every time. At a machine with a screen that has to open, and close when he goes. Where somebody strolls about he crosses
that way and does not go along it. Still they may meet, so what went wrong is tried again, at another time, before it counts. --view does it in the
HD-2D view.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`.
"""
import argparse
import heapq
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory, last_words  # noqa: E402

UP, DOWN, LEFT, RIGHT = 12, 13, 14, 15
WAYS = {UP: (0, -1), DOWN: (0, 1), LEFT: (-1, 0), RIGHT: (1, 0)}
SPEED = 1.5                 # pixels a step
GRID = 3                    # pixels: two steps
WIDE = 32                   # so wide a way has to be everywhere, for two who meet
SLOW = 7                    # seconds that a way may take
TRIES = 3

# floor, room: the door, where somebody strolls (left, top, wide, high), and what there is: name, the place before it, which way he looks there, whether a
# screen opens
PLACES = {
    (6, 7): ((256, 452), [(111, 242, 288, 10), (169, 125, 178, 8)], [
        ('the claw machine', (62, 416), UP, False), ('the pop machine', (98, 416), UP, False), ('Pitfall', (170, 416), UP, True), ('Zerberk', (196, 416), UP, True),
        ('the plates of the stage', (275, 383), UP, False), ('the manager', (380, 456), UP, False), ('the pinball machines', (84, 119), UP, False), ('the rain of balls', (256, 106), UP, False),
        ('the race', (390, 150), UP, False), ('the round table', (154, 230), UP, False), ('the machines in the corner', (400, 231), UP, False), ('a small table', (70, 182), UP, False),
        ('the tower with the bell', (256, 230), UP, False), ('the cucco to ride', (450, 280), UP, False), ('the ice table', (300, 284), LEFT, False)]),
}


def play(program, pack, original, folder, commands, buttons, steps, view):
    folder.mkdir(parents=True, exist_ok=True)
    (folder / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
    (folder / 'options.ini').write_text(f'[Display]\r\nHD2D="{int(view)}"\r\nHD2DQuality="1"\r\n')
    command = [program, '--additions', pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--seed', '1', '--screen', '640x480', '--steps', str(steps),
               *(['--every-picture'] if view else [])]
    done = subprocess.run(command + (['--input', ','.join(buttons)] if buttons else []) + [original], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=1800)
    (folder / 'log.txt').write_text(done.stdout)
    if done.returncode:
        sys.exit(f'The game ended with {done.returncode}:\n' + '\n'.join(last_words(done.stdout.splitlines(), 6)))
    return done.stdout


class Floor:
    """Where the middle of somebody may be."""

    def __init__(self, answer, strolls=(), side=512):
        own, walls = re.search(r'walls (\S+):(.*)', answer).groups()
        self.own, self.strolls, self.side = [round(float(number)) for number in own.split(',')], strolls, side
        solid = [[0] * side for _ in range(side)]
        for wall in walls.split():
            left, top, wide, high = [round(float(number)) for number in wall.split(',')]
            for y in range(max(top, 0), min(top + high, side)):
                for x in range(max(left, 0), min(left + wide, side)):
                    solid[y][x] = 1
        self.sums = [[0] * (side + 1) for _ in range(side + 1)]
        for y in range(side):
            for x in range(side):
                self.sums[y + 1][x + 1] = solid[y][x] + self.sums[y][x + 1] + self.sums[y + 1][x] - self.sums[y][x]

    def is_free(self, x, y, more=0):
        left, top, wide, high = self.own
        x1, y1, x2, y2 = x + left - more, y + top - more, x + left + wide + more, y + top + high + more
        if x1 < 0 or y1 < 0 or x2 > self.side or y2 > self.side:
            return False
        return self.sums[y2][x2] - self.sums[y1][x2] - self.sums[y2][x1] + self.sums[y1][x1] == 0

    def is_walked(self, x, y):
        left, top, wide, high = self.own
        return any(x + left < s_left + s_wide and x + left + wide > s_left and y + top < s_top + s_high and y + top + high > s_top for s_left, s_top, s_wide, s_high in self.strolls)

    def find_way(self, start, end, more=0):
        """Which way for how many steps. It would rather keep away from everything and everybody, and rarely turn."""
        goal = min(((abs(x - end[0]) + abs(y - end[1]), x, y) for x in range(start[0] % GRID, self.side, GRID) for y in range(start[1] % GRID, self.side, GRID)
                    if self.is_free(x, y)), default=None)
        if goal is None or goal[0] > 14:
            return None
        goal = goal[1:]
        far, before, heap = {}, {}, [(0, start, 0, None)]
        while heap:
            cost, at, way, last = heapq.heappop(heap)
            if (at, way) in far:
                continue
            far[at, way], before[at, way] = cost, last
            if at == goal:
                moves, now = [], (at, way)
                while before[now]:
                    moves.append(now[1])
                    now = before[now]
                return moves[::-1]
            for turned, (right, down) in WAYS.items():
                there = at[0] + right * GRID, at[1] + down * GRID
                before_it = abs(there[0] - goal[0]) + abs(there[1] - goal[1]) < WIDE  # at the end he only has to stand there
                if (there, turned) in far or not self.is_free(*there, 0 if before_it or at == start else more):
                    continue
                close = sum(not self.is_free(*there, near) for near in (2, 4, 7))
                heapq.heappush(heap, (cost + 1 + close * 0.8 + 3 * self.is_walked(*there) + 4 * (way not in (0, turned)), there, turned, (at, way)))
        return None


def go(play_it, ground, door, places):
    """Link goes to each of these places and back again: what went wrong, by the name of the place."""
    commands, buttons, at, asked, wrong = [], [], 220, [], {}
    for name, place, looks, opens in places:
        commands.append(f'{at} place {door[0]} {door[1]}')
        at += 4
        for moves, last, which in ((ground.find_way(door, place), looks, 'to'), (ground.find_way(place, door), DOWN, 'back from')):
            if which != 'to':  # he had gone on as far as he could
                commands.append(f'{at} place {place[0]} {place[1]}')
                at += 4
            i = 0
            while i < len(moves):
                end = i
                while end < len(moves) and moves[end] == moves[i]:
                    end += 1
                steps = round((end - i) * GRID / SPEED)
                buttons.append(f'{at}:{moves[i]}:{at + steps}')
                at, i = at + steps, end
            if which == 'to':  # up against it
                buttons.append(f'{at}:{last}:{at + 14}')
                at += 16
            commands += [f'{at + 6} state', f'{at + 6} get global ArcadeVP_Show']
            asked.append((name, which, place if which == 'to' else door, opens and which == 'to'))
            at += 8
    log = play_it(commands, buttons, at + 4)
    stood = [(int(x), int(y)) for x, y in re.findall(r'\[state\] .*?Link at (-?\d+),(-?\d+)', log)]
    shown = [float(number) for number in re.findall(r'ArcadeVP_Show\D*?([\d.]+)', log)]
    if not len(stood) == len(asked) == len(shown):
        sys.exit(f'{len(stood)} answers to {len(asked)} questions')
    for (name, which, (x, y), opens), (own_x, own_y), screen in zip(asked, stood, shown):
        if abs(own_x - x) > 7 or abs(own_y - y) > 9:
            wrong.setdefault(name, []).append(f'{which} {name}: he stands at {own_x},{own_y} instead of {x},{y}')
        if bool(screen) != opens:
            wrong.setdefault(name, []).append(f'{which} {name}: the screen is {"there" if screen else "not there"}')
    return wrong


def main():
    fill_memory()
    words = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    words.add_argument('program')
    words.add_argument('pack')
    words.add_argument('original')
    words.add_argument('--view', action='store_true')
    words.add_argument('--keep', help='a folder for the logs')
    given = words.parse_args()
    wrong = []
    with tempfile.TemporaryDirectory() as passing:
        base = Path(given.keep or passing)
        for (floor, room), (door, strolls, places) in PLACES.items():
            begin = ['2 play 0', f'16 floor {floor}', '199 safe', f'200 room {room}', f'206 place {door[0]} {door[1]}']
            ground = Floor(play(given.program, given.pack, given.original, base / f'{floor}_{room}_walls', begin + ['212 walls'], [], 216, False), strolls)
            left = []
            for name, place, looks, opens in places:
                there = ground.find_way(door, place)
                if not there or not ground.find_way(place, door):
                    wrong.append(f'there is no way to {name}')
                    continue
                left.append((name, place, looks, opens))
                seconds = len(there) * GRID / SPEED / 60
                print(f'  {name}: {seconds:.1f} s')
                if seconds > SLOW:
                    wrong.append(f'it takes {seconds:.1f} s to {name}')
                if ground.find_way(door, place, (WIDE - ground.own[2]) // 2 - 1) is None:
                    wrong.append(f'the way to {name} is not {WIDE} pixels wide everywhere')
            for attempt in range(TRIES):
                stopped = go(lambda commands, buttons, steps: play(given.program, given.pack, given.original, base / f'{floor}_{room}_{attempt}', begin + commands, buttons, steps, given.view),
                             ground, door, left)
                left = [place for place in left if place[0] in stopped]
                if not left:
                    break
                print(f'  try {attempt + 1}: ' + '; '.join(text for texts in stopped.values() for text in texts))
            wrong += [text for texts in stopped.values() for text in texts]
            print(f'floor {floor}, room {room}: {len(places)} things')
    for text in wrong:
        print('  wrong:', text)
    print(f'{len(wrong)} wrong')
    return bool(wrong)


if __name__ == '__main__':
    sys.exit(main())
