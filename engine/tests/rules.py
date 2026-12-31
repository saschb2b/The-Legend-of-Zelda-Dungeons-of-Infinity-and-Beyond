#!/usr/bin/env python3
"""The rules of the game as numbers: rules.py PROGRAM PACK ORIGINAL [GROUP ...] [--quality 3] [--write]

Every number comes out of the running game: its own scripts run in an empty hall (tools/stage/scripts/NovaRules*.gml), somebody holds the buttons,
and this counts steps, pixels, hearts and prices. What it has counted has to be what stands in engine/tests/rules/GROUP.txt, one rule a line.
A rule that is broken is one line: what it is, what it should be and what it is now. After a change that somebody wants, --write notes down the
numbers of today, and the difference of these files says to everybody what has changed.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`.
"""
import argparse
import itertools
import math
import re
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory, last_words  # noqa: E402

HERE = Path(__file__).resolve().parent
KEPT = HERE / 'rules'
WAYS = {'up': (0, -1), 'down': (0, 1), 'left': (-1, 0), 'right': (1, 0)}
FACING = {None: 'nobody', 1: 'up', 2: 'down', 3: 'left', 4: 'right'}
SWORDS = ['basic', 'steel', 'long', 'dragon', 'blood', 'master']
STANDING, WALKING, HIT, PUSHING, SWORD, SPIN, POKE, SHOCKED, STAR, FALLING, BAG = 1, 2, 3, 11, 12, 13, 14, 20, 21, 22, 26
NAMES = {STANDING: 'stands', WALKING: 'walks', HIT: 'is hurt', SWORD: 'swings', SPIN: 'spins', POKE: 'pokes', SHOCKED: 'is shocked', FALLING: 'falls', BAG: 'looks into the bag'}
START = 420          # the step in which the hall is ready


def number(word):
    try:
        return float(word)
    except ValueError:
        return None if word == '-' else word


def short(value):
    """A number as somebody would write it."""
    if isinstance(value, bool):
        return 'yes' if value else 'no'
    return f'{round(value, 3):g}' if isinstance(value, (int, float)) else str(value)


class Trial:
    """Some steps of the game that begin with Link at a place of the hall, and what was seen of them. Step 0 is the one before he does anything."""

    def __init__(self, begin, steps, names):
        self.begin, self.steps, self.names, self.rows, self.told = begin, steps, names, [], {}

    def of(self, name):
        return [row[self.names.index(name)] for row in self.rows]

    def first(self, name, wanted):
        """The first step after which this is so, or -1."""
        return next((step for step, value in enumerate(self.of(name)) if value is not None and wanted(value)), -1)

    def count(self, name, wanted):
        return sum(value is not None and wanted(value) for value in self.of(name))

    def last(self, name):
        return self.of(name)[-1]


class Lab:
    """Puts one trial behind the other into the commands of one game."""

    def __init__(self):
        self.at, self.commands, self.trials = START, [], []

    def trial(self, steps, *lines, way='up', at=(0, 0), gear=(0, 0, -1, -1), sees=''):
        """Each of the lines is a step of the trial and a command of the stage."""
        begin = self.at
        self.commands += [f'{begin} rules fresh {at[0]} {at[1]} {way}', f'{begin} rules gear {" ".join(map(str, gear))}', f'{begin} rules sees {sees or "nothing"}']
        for line in lines:
            step, words = line.split(' ', 1)
            self.commands.append(f'{begin + int(step)} {words}')
        self.commands.append(f'{begin + steps + 1} rules hold none')  # so that a button that the next one needs is pressed anew
        self.trials.append(Trial(begin, steps, sees.split()))
        self.at = begin + steps + 3
        return self.trials[-1]

    def table(self, name, steps=1):
        """What a function of the laboratory counts and tells by itself."""
        self.commands += [f'{self.at} rules sees nothing', f'{self.at} rules fresh 0 0 up', f'{self.at + 1} rules table {name}']
        self.at += steps + 3

    def travel(self, floor, *lines, sees):
        """Link takes the stairs to this floor, or begins another adventure if it is 0, and one step is seen after he has come there.
        The hall is gone then, so this comes last."""
        self.commands += [f'{self.at} rules hold none', f'{self.at} rules sees nothing', f'{self.at} rules begin', *(f'{self.at} {line.split(" ", 1)[1]}' for line in lines), f'{self.at + 1} ' + (f'floor {floor}' if floor else 'rules again'), f'{self.at + 200} rules sees {sees}']
        self.trials.append(Trial(self.at + 200, 1, sees.split()))
        self.at += 204
        return self.trials[-1]

    def read(self, text):
        seen, once = {}, {}
        for line in text.splitlines():
            if line.startswith('[w] '):
                step, *values = line.split()[1:]
                seen[int(step)] = [number(word) for word in values]
            elif line.startswith('[r] '):
                step, *values = line.split()[1:]
                once[int(step)] = [number(word) for word in values]
        for trial in self.trials:
            if trial.names:
                trial.rows = [seen.get(step, [None] * len(trial.names)) for step in range(trial.begin, trial.begin + trial.steps + 1)]  # a step that changes rooms says nothing
            trial.told = {step - trial.begin: values for step, values in once.items() if trial.begin <= step <= trial.begin + trial.steps}


def sword(lab):
    see = 'oLink.State oLink.Facing oLink.SwordCharge oLink.Invincible'
    swings = {way: lab.trial(30, '0 rules hold B', '2 rules hold none', way=way, sees=see) for way in WAYS}
    # The button is held for good, and let go at the end
    charges = [lab.trial(130, '0 rules hold B', '80 rules hold none', gear=(level, 0, -1, -1), sees=see + ' ~Sound_SwordCharge') for level in range(6)]
    held = {steps: lab.trial(steps + 6, '0 rules hold B', f'{steps} rules hold none', gear=(2, 0, -1, -1), sees=see) for steps in range(55, 66)}
    paused = lab.trial(190, '0 rules hold B', '30 rules hold B&START', '32 rules hold B', '80 rules hold B&START', '82 rules hold B', gear=(2, 0, -1, -1), sees=see)
    ready = ('0 rules hold B', '15 set oLink SwordCharge 0.94', '18 rules hold none')
    spins = {way: lab.trial(70, *ready, way=way, gear=(2, 0, -1, -1), sees=see) for way in WAYS}
    # What each of them takes from the same one. He has more energy than anybody loses, and he is as hard as a Popo
    probe = 'rules probe oEnemy_Popo'
    pokes = [lab.trial(60, '0 rules hold B', f'20 {probe} 0 -20', gear=(level, 0, -1, -1), sees=see) for level in range(6)]
    takes = [lab.trial(30, f'0 {probe} 0 -14', '0 rules hold B', '2 rules hold none', '25 rules read oEnemy.Energy', gear=(level, 0, -1, -1)) for level in range(6)]
    poked = [lab.trial(40, '0 rules hold B', f'20 {probe} 0 -14', '35 rules read oEnemy.Energy', gear=(level, 0, -1, -1)) for level in range(6)]
    spun = [lab.trial(70, *ready, f'20 {probe} 0 -20', '60 rules read oEnemy.Energy', gear=(level, 0, -1, -1)) for level in range(2, 6)]
    above = lab.trial(30, f'0 {probe} 0 -14 0', '0 rules hold B', '2 rules hold none', '25 rules read oEnemy.Energy')
    around = lab.trial(70, *ready, f'20 {probe} 0 -20 0', '60 rules read oEnemy.Energy', gear=(2, 0, -1, -1))
    # Whom it reaches, in steps of six pixels
    places = [(column * 6, row * 6) for row in range(-7, 8) for column in range(-7, 8)]
    swung = {way: [lab.trial(17, f'0 {probe} {x} {y}', '0 rules hold B', '2 rules hold none', '16 rules read oEnemy.Energy', way=way) for x, y in places] for way in WAYS}
    out = {way: [lab.trial(24, '0 rules hold B', f'16 {probe} {x} {y}', '23 rules read oEnemy.Energy', way=way) for x, y in places] for way in WAYS}
    turned = [lab.trial(62, *ready, f'20 {probe} {x} {y}', '60 rules read oEnemy.Energy', gear=(2, 0, -1, -1)) for x, y in places]
    ahead = [[lab.trial(17, f'0 {probe} 0 {-far}', '0 rules hold B', '2 rules hold none', '16 rules read oEnemy.Energy', gear=(level, 0, -1, -1)) for far in range(16, 40)] for level in range(6)]
    wide = [[lab.trial(62, *ready, f'20 {probe} {far} -8', '60 rules read oEnemy.Energy', gear=(level, 0, -1, -1)) for far in range(20, 32)] for level in range(2, 6)]
    falls = lab.trial(150, '0 rules hold B', '0 rules ground hole -4 -5 8 3', '40 rules hold B&up', '75 rules hold none', gear=(2, 0, -1, -1), sees=see + ' #oSword')
    pots = [lab.trial(40, '0 rules pot 0 -20', '0 rules read #oPot', '1 rules hold B', '3 rules hold none', '35 rules read #oPot', gear=(level, 0, -1, -1)) for level in range(6)]
    yield

    def lost(it):
        return 1000 - next(iter(it.told.values()))[0]

    def shown(name, trials):
        for row in range(15):
            yield f'{name}, line {row + 1:2}', ' '.join(('X' if lost(it) else 'O') if column == row == 7 else '#' if lost(it) else '.' for column, it in enumerate(trials[row * 15:row * 15 + 15]))

    for way, it in swings.items():
        yield f'steps of a swing, {way}', it.count('oLink.State', lambda state: state == SWORD)
    for level, it in enumerate(charges):
        begins, ready = it.first('oLink.SwordCharge', lambda charge: charge > 0), it.first('oLink.SwordCharge', lambda charge: charge >= 0.95)
        yield f'{SWORDS[level]} sword, held: he holds it out from this step on', begins
        yield f'{SWORDS[level]} sword, held: steps until the spin is ready', ready - begins + 1 if ready >= 0 else 'never'
        yield f'{SWORDS[level]} sword, held: steps from there to the sound', it.first('~Sound_SwordCharge', lambda plays: plays) - ready if ready >= 0 else 'never'
        yield f'{SWORDS[level]} sword, held and let go: he spins', it.count('oLink.State', lambda state: state == SPIN) > 0
    yield 'steps that the button has to be held for a spin', min(steps for steps, it in held.items() if it.count('oLink.State', lambda state: state == SPIN))
    early = held[min(held)]
    yield 'let go early: what he does then, and the charge', f'{NAMES[early.last("oLink.State")]}, {short(early.last("oLink.SwordCharge"))}'
    charge = paused.of('oLink.SwordCharge')
    yield 'steps until the spin is ready with the bag open in between', sum(now > before for before, now in zip(charge, charge[1:]) if now < 0.97)
    yield 'steps in which the bag was open then', paused.count('oLink.State', lambda state: state == BAG)
    for way, it in spins.items():
        yield f'steps of a spin, {way}', it.count('oLink.State', lambda state: state == SPIN)
        yield f'nothing hurts him in a spin, {way}, for so many steps', it.count('oLink.Invincible', bool)
        yield f'he looks after a spin, {way}', FACING[it.last('oLink.Facing')]
    for level, it in enumerate(pokes):
        yield f'{SWORDS[level]} sword, held out against somebody: steps of the poke', len(list(itertools.takewhile(lambda state: state == POKE, itertools.dropwhile(lambda state: state != POKE, it.of('oLink.State')))))
    yield 'a swing takes, with each sword', ', '.join(short(lost(it)) for it in takes)
    yield 'a poke takes, with each sword', ', '.join(short(lost(it)) for it in poked)
    yield 'a spin takes, with each sword from the third on', ', '.join(short(lost(it)) for it in spun)
    yield 'a swing takes from somebody on the floor below', lost(above)
    yield 'a spin takes from somebody on the floor below', lost(around)
    for way in WAYS:
        yield from shown(f'whom a swing reaches, {way}', swung[way])
    for way in WAYS:
        yield from shown(f'whom the sword reaches that he holds out, {way}', out[way])
    yield from shown('whom a spin reaches', turned)
    yield 'a swing up reaches so far, with each sword', ', '.join(short(max((far for far, it in zip(range(16, 40), row) if lost(it)), default=0)) for row in ahead)
    yield 'a spin reaches so far to the right, with each sword from the third on', ', '.join(short(max((far for far, it in zip(range(20, 32), row) if lost(it)), default=0)) for row in wide)
    fell = falls.first('oLink.State', lambda state: state == FALLING)
    yield 'he falls: the charge and the swords that are left', f'{short(falls.of("oLink.SwordCharge")[fell + 1])}, {short(falls.of("#oSword")[fell + 1])}'
    yield 'a swing breaks a pot, with each sword', ', '.join(short(it.told[0][0] > it.told[35][0]) for it in pots)


def hurt(lab):
    see = 'oLink.x oLink.y oLink.Facing oLink.State oLink.Invincible'
    angles = {'right': 0, 'up': 90, 'left': 180, 'down': 270}
    thrown = {(way, to): lab.trial(100, f'0 let oLink LinkHit {angle} 1.25 12 1', way=way, sees=see) for way in WAYS for to, angle in angles.items()}
    pressed = lab.trial(40, '0 let oLink LinkHit 0 1.25 12 1', '0 rules hold down', sees=see)
    again = [lab.trial(100, '0 let oLink LinkHit 0 1.25 12 1', f'{step} let oLink LinkHit 0 1.25 12 1', sees=see) for step in range(76, 90)]
    falls = lab.trial(170, '0 rules ground hole -4 -5 8 3', '0 rules hold up', '40 rules hold none', sees=see + ' bag.Heart')
    spikes = lab.trial(330, '0 rules ground spikes -4 -4 8 8', sees=see + ' bag.Heart')
    shock = lab.trial(150, '0 spawn oEnemy_BuzzBlob 0 -18', '0 rules hold B', '2 rules hold none', '40 clear', sees=see + ' bag.Heart')
    foe = 'oEnemy.x oEnemy.y oEnemy.State oEnemy.Hit_Allowed oEnemy.Energy'
    struck = lab.trial(60, '0 rules probe oEnemy_Popo 0 -20', '0 set oEnemy State 3', '0 rules hold B', '2 rules hold none', sees=foe)
    stunned = lab.trial(300, '0 spawn oEnemy_Popo 0 -60', '0 let oEnemy Enemy_UpdateState 13', sees=foe)
    burning = lab.trial(200, '0 spawn oEnemy_Popo 0 -60', '0 let oEnemy Enemy_UpdateState 16', sees=foe + ' #oEnemy')
    frozen = lab.trial(500, '0 spawn oEnemy_Popo 0 -60', '0 let oEnemy Enemy_UpdateState 15', sees=foe + ' #oEnemy')
    for name in ('Defence', 'Shots', 'Shield', 'Touches'):
        lab.table(name)
    yield

    def moved(it, last=-1):
        return f'{short(it.of("oLink.x")[last] - it.of("oLink.x")[0])} {short(it.of("oLink.y")[last] - it.of("oLink.y")[0])}'

    for (way, to), it in thrown.items():
        yield f'he looks {way} and is thrown {to}: pixels right and down, and where he looks then', f'{moved(it)}, {FACING[it.last("oLink.Facing")]}'
    it = thrown['up', 'right']
    yield 'steps in which nothing can hurt him again after a hit', it.count('oLink.Invincible', bool)
    yield 'steps in which he cannot do anything after a hit', it.count('oLink.State', lambda state: state == HIT)
    yield 'thrown to the right with the button for down: pixels right and down after 12 steps', moved(pressed, 12)
    yield 'steps after a hit until the next one takes something', next((step for step, it in zip(range(76, 90), again) if it.count('oLink.State', lambda state: state == HIT) > 12), 'none')
    hearts = falls.of('bag.Heart')
    yield 'steps of a fall', falls.count('oLink.State', lambda state: state == FALLING)
    yield 'hearts that a fall takes', hearts[0] - hearts[-1]
    yield 'after a fall he stands so far from where he came in, and looks', f'{moved(falls)}, {FACING[falls.last("oLink.Facing")]}'
    yield 'steps in which nothing can hurt him after a fall', falls.count('oLink.Invincible', bool)
    hearts = spikes.of('bag.Heart')
    losses = [step for step in range(1, len(hearts)) if hearts[step] < hearts[step - 1]]
    yield 'he stands on spikes: hearts of each hit', hearts[0] - hearts[losses[0]]
    yield 'he stands on spikes: steps between two hits', losses[1] - losses[0]
    hearts = shock.of('bag.Heart')
    yield 'steps of a shock', shock.count('oLink.State', lambda state: state == SHOCKED)
    yield 'hearts that a shock of a Buzz Blob takes', hearts[0] - hearts[-1]
    yield 'steps in which nothing can hurt him after a shock', shock.count('oLink.Invincible', bool)
    away = [abs(y - struck.of('oEnemy.y')[0]) for y in struck.of('oEnemy.y')]
    hit = struck.first('oEnemy.State', lambda state: state == 10)
    yield 'somebody who is hit by the sword: steps until he can be hit again', next((step for step in range(hit, 60) if struck.of('oEnemy.Hit_Allowed')[step]), 99) - hit
    yield 'somebody who is hit by the sword: pixels that he is thrown', max(away[:hit + 21])
    yield 'steps that somebody is stunned', stunned.count('oEnemy.State', lambda state: state == 13)
    yield 'steps that somebody burns', burning.count('oEnemy.State', lambda state: state == 16)
    yield 'somebody who has burned is gone', burning.last('#oEnemy') == 0
    yield 'somebody who is frozen stays so for at least 500 steps', frozen.count('oEnemy.State', lambda state: state == 15) >= 500


def starry(it, lies):
    """Steps after it lies there: until the room goes on for him, and until he or his friend has the star"""
    goes_on = next((step - lies for step, waits in enumerate(it.of('global.Paused')) if step > lies and waits == 0), 'never')
    has_it = min((step - lies for name in it.names if name.endswith('oLink.State') for step, state in enumerate(it.of(name)) if state == STAR), default='never')
    return f'{goes_on}, {has_it}'


def move(lab):
    see = 'oLink.x oLink.y oLink.Facing oLink.State'
    eight = {'up': (0, -1), 'up and right': (1, -1), 'right': (1, 0), 'down and right': (1, 1), 'down': (0, 1), 'down and left': (-1, 1), 'left': (-1, 0), 'up and left': (-1, -1)}

    def keys(way, *more):
        return '&'.join([*way.split(' and '), *more])

    def start(way, far=60):
        return tuple(-far * part for part in eight[way])

    walks = {('walks', way): (lab.trial(62, f'0 rules hold {keys(way)}', at=start(way), sees=see), 0) for way in eight}
    walks |= {('runs', way): (lab.trial(62, f'0 rules hold {keys(way, "A")}', at=start(way), sees=see), 0) for way in eight}
    walks |= {('walks sideways', way): (lab.trial(62, f'0 rules hold {keys(way, "ZR")}', at=start(way), sees=see), 0) for way in eight}
    walks |= {('walks in water', way): (lab.trial(62, '0 rules ground water -11 -11 22 22', f'0 rules hold {keys(way)}', at=start(way), sees=see), 0) for way in eight}
    walks |= {('holds the sword out', way): (lab.trial(82, '0 rules hold B', f'20 rules hold {keys(way, "B")}', at=start(way), sees=see), 20) for way in eight}
    walks |= {('holds the sword out and runs', way): (lab.trial(82, '0 rules hold B', f'20 rules hold {keys(way, "A", "B")}', at=start(way), sees=see), 20) for way in ('up', 'right')}
    walks |= {('carries a pot', way): (lab.trial(102, '0 rules pot 0 -18', '1 rules hold A', '3 rules hold none', f'40 rules hold {keys(way)}', at=start(way, 40), sees=see + ' oLink.ItemHolding'), 40) for way in eight}
    # Where he looks: he stood so, holds a diagonal, and lets go of a half or of all
    turns = {}
    for way in WAYS:
        for both in ('up and right', 'down and right', 'down and left', 'up and left'):
            one, two = both.split(' and ')
            turns[way, both] = [lab.trial(30, f'0 rules hold {one}&{two}', f'10 rules hold {rest}', way=way, sees=see) for rest in (one, two, 'none')]
    against = {keys_: lab.trial(20, f'0 rules hold {keys_}', sees=see) for keys_ in ('up&down', 'left&right', 'up&down&left', 'left&right&down', 'up&down&left&right')}
    # A wall over the whole hall above him, and one to his left
    slides = {(way, both): lab.trial(62, '0 rules wall -11 -4 22 1', '0 rules wall -4 -11 1 22', f'0 rules hold {both.replace(" and ", "&")}', way=way, at=(0, 0), sees=see)
              for way, both in (('up', 'up and right'), ('right', 'up and right'), ('left', 'down and left'), ('down', 'down and left'), ('up', 'up and left'))}
    corners = {(way, side): lab.trial(60, f'0 rules wall {x} {y} 2 2', f'0 rules hold {way}', way=way, sees=see)
               for way, side, x, y in (('up', 'right', 0, -5), ('up', 'left', -2, -5), ('down', 'right', 0, 3), ('down', 'left', -2, 3), ('left', 'above', -5, -2), ('left', 'below', -5, 0), ('right', 'above', 3, -2), ('right', 'below', 3, 0))}
    walls = {way: lab.trial(60, f'0 rules wall {x} {y} {w} {h}', f'0 rules hold {way}', way=way, sees=see) for way, x, y, w, h in (('up', -4, -5, 8, 2), ('down', -4, 3, 8, 2), ('left', -5, -4, 2, 8), ('right', 3, -4, 2, 8))}
    free = lab.trial(60, '0 rules ground hole -4 -5 8 3', '0 rules hold up', sees=see)
    held = lab.trial(60, '0 rules ground hole -4 -5 8 3', '0 rules hold up', '16 rules hold right', sees=see)
    ice = lab.trial(40, '0 rules hold right', '20 rules hold none', sees=see)
    doors = {button: lab.trial(23 if button == 'none' else 18, f'0 rules through 40 {button}', sees=see + ' oLink.InDoorPassage') for button in ('none', 'A')}
    # Something throws him back beside stairs, and later he stands there once more and goes to them
    back = {what: lab.trial(222, '0 rules stairs 4 -4 2 8', *lines, '1 let oLink LinkBounceBack 180 2.5 10 0', '159 place 256 128', '160 rules hold right', sees=see) for what, lines in (
        ('nothing else', ()), ('he falls into a pit', ('0 rules ground hole -9 -4 7 8',)), ('he looks into his bag', ('3 rules hold START', '5 rules hold none', '80 rules hold START', '82 rules hold none')))}
    star = lab.trial(200, '0 rules through 40 none', '90 rules hold none', '93 rules thing Star 0 0 1', sees='oLink.State global.Paused')
    yield

    def moved(it, begin, end):
        return ' '.join(short(it.of(name)[end] - it.of(name)[begin]) for name in ('oLink.x', 'oLink.y'))

    for (what, way), (it, begin) in walks.items():
        yield f'he {what} {way}: pixels right and down in 60 steps', moved(it, begin, begin + 60)
        if what in ('walks sideways', 'holds the sword out') and way in WAYS:
            yield f'he looks up and {what} {way}: then he looks', FACING[it.last('oLink.Facing')]
    for (way, both), (first, second, none) in turns.items():
        one, two = both.split(' and ')
        yield f'he looks {way} and goes {both}: then he looks', FACING[first.of('oLink.Facing')[10]]
        yield f'he looks {way}, goes {both} and lets go of {two}, of {one}, of both: then he looks', ', '.join(FACING[it.last('oLink.Facing')] for it in (first, second, none))
    for held_, it in against.items():
        yield f'he holds {held_.replace("&", " and ")}: pixels right and down in 10 steps', moved(it, 0, 10)
    for (way, both), it in slides.items():
        yield f'he looks {way} and goes {both} along a wall: pixels right and down in 60 steps, and where he looks', f'{moved(it, 0, 60)}, {FACING[it.last("oLink.Facing")]}'
    for (way, side), it in corners.items():
        yield f'he goes {way} against the corner of a wall on the side {side}: pixels right and down in 60 steps, and where he looks', f'{moved(it, 0, 60)}, {FACING[it.last("oLink.Facing")]}'
    for way, it in walls.items():
        yield f'he goes {way} against a wall: pixels until he stands, the step in which he begins to push', f'{moved(it, 0, 60)}, {it.first("oLink.State", lambda state: state == PUSHING)}'
    for name, it in (('nothing', free), ('right', held)):
        fell = it.first('oLink.State', lambda state: state == FALLING)
        yield f'he falls and holds {name}: pixels right and down while he falls', moved(it, fell, fell + 10)
    yield 'he lets go of the button: pixels until he stands', moved(ice, 20, 40)
    for what, it in back.items():
        states = [short(state) for state in (FALLING, BAG) if it.count('oLink.State', lambda now, state=state: now == state)]
        yield f'he is thrown back, {what}, and later he goes to stairs: pixels right and down in 60 steps, and what he did before', f'{moved(it, 161, 221)}, {" ".join(NAMES[int(state)] for state in states) or "nothing"}'
    for button, it in doors.items():
        xs, ys, passage = it.of('oLink.x'), it.of('oLink.y'), it.of('oLink.InDoorPassage')
        paces = [(bool(passage[step - 1]), short(abs(xs[step] - xs[step - 1]) + abs(ys[step] - ys[step - 1]))) for step in range(3, len(xs))]
        before, within = ([pace for inside, pace in paces if inside == wanted] for wanted in (False, True))
        yield f'he {"runs" if button == "A" else "walks"} to a door: pixels of a step before it and in the doorway', f'{before[0] if before else "-"}, {within[0] if within else "-"}'
    yield 'a star lies where he still walks in through a door: steps until the room goes on, and until he has the star', starry(star, 93)


def foes(lab):
    """The tables come last, because after them nobody is where he was."""
    swing = ('1 rules hold B', '3 rules hold none', '61 rules hold B', '63 rules hold none', '121 rules hold B', '123 rules hold none')
    cannon = lab.trial(200, '0 spawn oEnemy_Cannon 60 -40', *swing, sees='#oRedBall oLink.State')
    long = lab.trial(100, '0 spawn oEnemy_Cannon 60 -40', '1 rules hold B', sees='#oRedBall oLink.State')
    medusa = lab.trial(500, '0 spawn oEnemy_Medusa 60 -60', '0 rules hold none', sees='#oRedBall')
    cape = lab.trial(500, '0 spawn oEnemy_Medusa 60 -60', '0 set oLink Cape 1', sees='#oRedBall')
    see = 'oEnemy_Wallmaster.x oEnemy_Wallmaster.y oEnemy_Wallmaster.State oEnemy_Wallmaster.CanHurtLink oEnemy_Wallmaster.SpawnWait bag.Heart oLink.State'
    comes = ('0 spawn oEnemy_Wallmaster 0 16 Dir_Init 90', '0 set oEnemy_Wallmaster FloorLevel 2')
    master = lab.trial(1200, *comes, sees=see)
    bag = lab.trial(400, *comes, '260 rules hold START', '262 rules hold none', '350 rules hold START', '352 rules hold none', sees=see)
    falling = lab.trial(330, comes[0].replace(' 16 ', ' 70 '), comes[1], '255 rules ground hole -4 -5 8 3', '255 rules hold up', '275 rules hold none', sees=see)
    pikit = {}
    for name, more in {'stands': (), 'is protected': ('0 set oLink Invincible 1',), 'has the cape on': ('0 set oLink Cape 1',), 'walks': ('0 rules wall 2 -4 1 8', '0 rules hold right'), 'falls': ('0 set oLink State 22', '0 set oLink image_speed 0'),
                       'swings his sword': ('20 rules hold B', '22 rules hold none', '40 rules hold B', '42 rules hold none', '60 rules hold B')}.items():
        pikit[name] = lab.trial(120, '0 give Rupee 0 100', '0 spawn oEnemy_Pikit 0 -26', '0 let oEnemy_Pikit Enemy_UpdateState 7', *more, sees='oEnemy_Pikit_Tongue.ItemGrabbed bag.Rupee oEnemy_Pikit_Tongue.Dist')
    for name in ('Bosses', 'Foes'):
        lab.table(name)
    arrives = {floor: lab.travel(floor, '0 rules challenge WallMaster 1', sees='oLink.x oLink.y oLink.Facing #oEnemy_Wallmaster oEnemy_Wallmaster.x oEnemy_Wallmaster.y') for floor in range(2, 14)}
    yield

    def shots(it, begin=0, end=None):
        balls = it.of('#oRedBall')[begin:end]
        return sum(max(now - before, 0) for before, now in zip(balls, balls[1:]))

    yield 'a Cannon shoots so often for three swings of the sword', shots(cannon)
    yield 'a Cannon shoots so often while the sword is held out', shots(long)
    balls = medusa.of('#oRedBall')
    first = [step for step in range(1, len(balls)) if balls[step] > balls[step - 1]]
    yield 'a Medusa shoots in these steps', ' '.join(map(str, first))
    yield 'a Medusa shoots so often while Link has the cape on', shots(cape)
    states, hearts, hurts = master.of('oEnemy_Wallmaster.State'), master.of('bag.Heart'), master.of('oEnemy_Wallmaster.CanHurtLink')
    yield 'the Wall Master waits so many steps before he comes', master.count('oEnemy_Wallmaster.SpawnWait', bool)
    yield 'the Wall Master can hurt from this step on', next(step for step, value in enumerate(hurts) if value)
    yield 'the Wall Master attacks in these steps', ' '.join(str(step) for step in range(1, len(states)) if states[step] == 7 and states[step - 1] != 7)
    yield 'the Wall Master takes hearts in these steps', ' '.join(f'{step}: {short(hearts[step - 1] - hearts[step])}' for step in range(1, len(hearts)) if hearts[step] < hearts[step - 1])
    fell = falling.first('oLink.State', lambda state: state == FALLING)
    for name, it, begin, end in (('while the bag is open', bag, 270, 340), ('in 30 steps while Link falls', falling, fell, fell + 30)):
        xs, ys = it.of('oEnemy_Wallmaster.x'), it.of('oEnemy_Wallmaster.y')
        yield f'the Wall Master moves so many pixels {name}', abs(xs[end] - xs[begin]) + abs(ys[end] - ys[begin])
    for floor, it in arrives.items():
        x, y, way, there, his_x, his_y = it.rows[-1]
        yield f'floor {floor} with the Wall Master: where Link looks when he comes there, and how far to the right and down the Wall Master is', f'{FACING[way]}, {short(his_x - x)} {short(his_y - y)}' if there else 'he is not there'
    for name, it in pikit.items():
        yield f'a Pikit takes something from a Link who {name}', it.count('oEnemy_Pikit_Tongue.ItemGrabbed', bool) > 0


def things(lab):
    """What each of the things does that he holds in his hand: how far, how long and for what."""
    def used(name, index, seen, *more, amount=1, steps=200, way='right', at=(-100, 0), gear=(0, 0, -1, -1)):
        see = f'{seen}.x {seen}.y #{seen} bag.Magic oLink.x oLink.y oLink.State ' + ('bag.Arrows' if name == 'Bow' else f'bag.{name}' if name in ('Bombs', 'Orb') else 'bag.Rupee')
        return seen, lab.trial(steps, f'0 give {name} {index} {amount}', *(['0 give Arrows 0 9'] if name == 'Bow' else []), *more, f'1 equip {name}', f'2 use {name}', way=way, at=at, gear=gear, sees=see)

    shots = {f'the bow, {way}': used('Bow', 0, 'oArrow', way=way, at=(0, 0)) for way in WAYS}
    shots |= {'the bow that spreads': used('Bow', 1, 'oArrow'), 'the boomerang': used('Boomerang', 0, 'oBoomerang'), 'the hookshot': used('Hookshot', 0, 'oHookshot')}
    shots |= {f'the rod {index + 1}': used('Rod', index, 'oRodBeam' if index < 3 else 'oCaneBeam', amount=5) for index in range(6)}
    shots |= {'the powder': used('Powder', 0, 'oPowder'), 'the medallion': used('Medallion', 0, 'oMedallion', steps=400), 'a bomb': used('Bombs', 0, 'oBomb', amount=5)}
    beam = 'oSwordBeam', lab.trial(150, '1 rules hold B', '3 rules hold none', way='right', at=(-100, 0), gear=(5, 0, -1, -1), sees='oSwordBeam.x oSwordBeam.y #oSwordBeam bag.Magic oLink.x oLink.y oLink.State bag.Rupee')
    empty = {name: lab.trial(60, *lines, sees=f'#{seen} bag.Magic oLink.State') for name, seen, lines in (
        ('the bow without arrows', 'oArrow', ('0 give Bow 0 1', '1 equip Bow', '2 use Bow')),
        ('a rod without a charge', 'oRodBeam', ('0 give Rod 1 1', '1 equip Rod', '2 use Rod', '25 rules read #oRodBeam', '26 use Rod')),
        ('the powder without magic', 'oPowder', ('0 give Powder 0 1', '0 give Magic 0 -62', '1 equip Powder', '2 use Powder')),
        ('the medallion without magic', 'oMedallion', ('0 give Medallion 0 1', '0 give Magic 0 -49', '1 equip Medallion', '2 use Medallion')))}
    cape = lab.trial(400, '0 give Cape 0 1', '1 equip Cape', '2 use Cape', '100 rules probe oEnemy_Popo 0 0', '120 clear', '320 use Cape', sees='bag.Magic oLink.Cape bag.Heart')
    # He lays a bomb 14 pixels to his right, and just before it bursts somebody stands so far from it on the other side
    blown = {far: lab.trial(130, '0 give Bombs 0 1', '1 equip Bombs', '2 use Bombs', f'108 rules probe oEnemy_Popo {14 + far} 0', '129 rules read oEnemy.Energy', way='right', sees='#oBombExplosion') for far in range(8, 48, 2)}
    hurts = {far: lab.trial(140, '0 give Bombs 0 1', '1 equip Bombs', '2 use Bombs', *([f'3 rules hold left', f'{3 + far} rules hold none'] if far else []), way='right', sees='bag.Heart') for far in range(0, 24, 2)}
    taken = {(name, level): lab.trial(40, f'0 rules thing {name} 0 -10 {level}', '0 give Heart 0 -10', '0 give Magic 0 -60', '1 rules hold up', '15 rules hold none', '39 rules read bag.Heart bag.Magic bag.Key bag.HeartPiece', sees=f'#oItem_{name}')
             for name in ('Heart', 'Magic', 'Fairy', 'Key', 'HeartPiece') for level in (1, 0)}
    for name in ('Items', 'Prices'):
        lab.table(name)
    yield

    for name, (seen, it) in [*shots.items(), ('the beam of the best sword', beam)]:
        there = [step for step, count in enumerate(it.of(f'#{seen}')) if count]
        if not there:
            yield name, 'nothing comes'
            continue
        xs, ys, his_x, his_y = (it.of(name_) for name_ in (f'{seen}.x', f'{seen}.y', 'oLink.x', 'oLink.y'))
        aways = [(xs[step] - his_x[there[0]], ys[step] - his_y[there[0]]) for step in there]
        most = max(aways, key=lambda away: abs(away[0]) + abs(away[1]))
        paces = [abs(xs[b] - xs[a]) + abs(ys[b] - ys[a]) for a, b in zip(there, there[1:]) if b == a + 1]
        paces = [pace for pace in paces if pace]
        yield f'{name}: how many, from where', f'{short(max(it.of(f"#{seen}")))}, {short(aways[0][0])} {short(aways[0][1])}'
        yield f'{name}: pixels of a step, how far, for how many steps', f'{short(max(paces, key=paces.count, default=0))}, {short(most[0])} {short(most[1])}, {len(there)}'
        yield f'{name}: magic and pieces that it takes', f'{short(it.of("bag.Magic")[1] - it.last("bag.Magic"))}, {short(it.rows[1][-1] - it.rows[-1][-1])}'
        yield f'{name}: steps in which he can do nothing else', it.count('oLink.State', lambda state: state not in (STANDING, WALKING))
    for name, it in empty.items():
        yield name, 'nothing happens' if not it.rows[-1][0] and max(it.rows[step][0] for step in range(27 if 'rod' in name else 0, 60)) == 0 else 'something comes'
    yield 'the cape: magic in 300 steps, he is there again with the second press', f'{short(cape.of("bag.Magic")[10] - cape.of("bag.Magic")[310])}, {short(not cape.last("oLink.Cape"))}'
    yield 'the cape: hearts that he loses when somebody touches him', cape.of('bag.Heart')[0] - cape.last('bag.Heart')
    yield 'a bomb bursts after so many steps', blown[8].first('#oBombExplosion', bool) - 2
    yield 'a bomb takes so much from others, up to so many pixels away', f'{short(1000 - blown[8].told[129][0])}, {max((far for far, it in blown.items() if it.told[129][0] < 1000), default=0)}'
    yield 'a bomb takes so many hearts from him when he goes away for 0, 2, 4, ... steps', ', '.join(short(it.of('bag.Heart')[0] - it.last('bag.Heart')) for it in hurts.values())
    for (name, level), it in taken.items():
        heart, magic, keys, pieces = it.told[39]
        yield f'he walks over {name} on {"his" if level else "the lower"} floor', 'it stays' if it.last(f'#oItem_{name}') else f'hearts {short(heart)}, magic {short(magic)}, keys {short(keys)}, heart pieces {short(pieces)}'


def shops(lab):
    """Something for 50 rupees lies on a counter, and the button A buys it."""
    ask, buy = ('1 rules hold up', '12 rules hold none', '14 rules hold A', '16 rules hold none'), ('60 rules hold A', '62 rules hold none')
    see = 'bag.Rupee #oItem_Potion #oDialogueBox oLink.State'

    def goes(*lines, rupees=60, thing='Potion 1', steps=330, sees=see, coupon=0):
        return lab.trial(steps, f'0 rules shop {thing} 50', f'0 give Rupee 0 {rupees}', *lines, f'{steps} rules read bag.Coupon.{coupon}', sees=sees)

    tried = {'he has 60 rupees and buys': goes(*ask, *buy), 'he has 50 rupees and buys': goes(*ask, *buy, rupees=50), 'he has 49 rupees and buys': goes(*ask, *buy, rupees=49),
             'he presses five times': goes(*ask, *(f'{60 + 4 * i} rules hold {"none" if i % 2 else "A"}' for i in range(10))),
             'he chooses Cancel': goes(*ask, '50 rules hold right', '52 rules hold none', *buy)}
    tried |= {f'he goes back after {step - 14} steps': goes(*ask, f'{step} rules hold B', f'{step + 2} rules hold none') for step in (17, 20, 25, 30, 40, 60)}
    coupons = {f'he holds {word} and buys {what}': goes(f'0 give Coupon {index} 2', '1 equip Coupon', *ask, *buy, rupees=100, thing=thing, coupon=index)
               for word, index in (('a blue coupon', 0), ('a silver one', 1), ('a gold one', 2)) for what, thing in (('a potion', 'Potion 1'),)}
    coupons['he holds a coupon that is not for this'] = goes('0 give Coupon 5 2', '1 equip Coupon', *ask, *buy, rupees=100, coupon=5)
    owned = goes('0 give Ring 0 1', *ask, *buy, thing='Ring 0', sees='bag.Rupee #oItem_Ring #oDialogueBox oLink.State')
    full = goes(*(f'0 give Food {index} 1' for index in range(5)), *ask, *buy)
    purses = {row: lab.trial(300, f'0 rules apply 0,0,0,0,0,{row},0,0,0,0,0,0', f'0 give Rupee 0 {[9990, 390, 290, 190][row]}', '1 rules earn 60', '290 rules apply 0,0,0,0,0,0,0,0,0,0,0,0', sees='bag.Rupee') for row in range(4)}
    yield

    for name, it in [*tried.items(), *coupons.items(), ('he has it already', owned), ('his bag is full', full)]:
        yield name, f'{short(it.rows[0][0] - it.rows[-1][0])} rupees are gone' + (f', {short(it.told[330][0])} coupons are left' if name in coupons else '') + f', {"it is still there" if it.rows[-1][1] else "it is gone"}'
    for row, it in purses.items():
        yield f'he earns 60 rupees and may have {["9999", "400", "300", "200"][row]}', it.last('bag.Rupee')


def bag(lab):
    """What fits, what stays after a save, after stairs and in the next adventure, and the light that he has put down."""
    lab.table('Bag')
    light = lab.trial(80, '0 rules drop Lamp', '45 rules read bag.Lamp #oItem_Lamp', '46 rules hold left', '66 rules hold none', '79 rules read bag.Lamp #oItem_Lamp', sees='#oItem_Lamp')
    has = ('give Sword 1 1', 'give Rupee 0 77', 'give Key 0 2', 'give Bombs 0 4', 'give Bow 0 1', 'give Potion 1 1', 'give Map 0 1', 'give Compass 0 1')
    lab.trial(12, *(f'0 {line}' for line in has), '1 rules status he goes on', '2 rules save', '3 rules load', '4 rules status he has saved and goes on',
              '5 rules drop Lamp', '5 rules status he has dropped his light', '6 rules save', '7 rules load', '8 rules status he has dropped his light, has saved and goes on',
              '9 rules apply 3,1,2,3,1,2,3,1,2,1,1,1', '9 set global Swordless 1', '9 set global StartingGear 5', '9 rules save', '10 rules load', '11 rules status with all challenges, he has saved and goes on',
              '12 rules apply 0,0,0,0,0,0,0,0,0,0,0,0')
    lab.trial(5, '0 give Lamp 1 1', '0 rules apply 0,0,0,3,0,0,0,0,0,0,0,0', '1 rules save', '2 rules load', '3 rules status without lights but with a lamp, he has saved and goes on', '4 rules apply 0,0,0,0,0,0,0,0,0,0,0,0')
    lab.travel(4, *(f'0 {line}' for line in has), sees='bag.Rupee')
    lab.commands.append(f'{lab.at} rules status after the stairs')
    lab.travel(0, *(f'0 {line}' for line in has), '0 rules apply 1,0,0,0,0,2,0,0,0,0,0,0', '0 set global StartingGear 1', sees='bag.Rupee')
    lab.commands.append(f'{lab.at} rules status in the next adventure, with 100 rupees and two challenges')
    yield

    yield 'he drops his light: he has none, and it lies there', f'{short(light.told[45][0] == -1 and light.told[45][1] == 1)}'
    yield 'he walks over the light that he has dropped: he has it again', f'{short(light.told[79][0] == 0 and light.told[79][1] == 0)}'


def gems(lab):
    lab.table('Gems')
    see = '#oZora #oItem_Pop #oItem_Gem oGemPondWater.GemsInWater oLink.State'
    throw = ('20 use Gem', '45 rules hold A', '47 rules hold none')
    one = lab.trial(300, '0 rules pond -4 -9 8 5', '0 give Gem 0 2', '1 equip Gem', *throw, sees=see)
    two = lab.trial(700, '0 rules pond -4 -9 8 5', '0 give Gem 0 2', '1 equip Gem', *throw, '120 use Gem', '145 rules hold A', '147 rules hold none', '699 rules read bag.Gem.0', sees=see)
    yield

    yield 'one gem in the pond: the gems in it, and whether Zora comes', f'{one.last("oGemPondWater.GemsInWater")}, {short(max(one.of("#oZora")) > 0)}'
    yield 'two gems in the pond: the gems in it, whether Zora comes, and how many he has left', f'{two.last("oGemPondWater.GemsInWater")}, {short(max(two.of("#oZora")) > 0)}, {short(two.told[699][0])}'


def challenges(lab):
    lab.table('Challenges')
    for row in range(4):
        lab.travel(2, f'0 rules apply 0,0,0,0,0,0,0,{row},0,0,0,0', sees='oLink.x')
        lab.commands.append(f'{lab.at} rules table Floor')
    yield


def plans(lab):
    """The floors of the game in all their turns, and one of each as it is built."""
    lab.table('Plans')
    for floor in range(1, 14):
        lab.travel(floor, sees='oLink.x')
        lab.commands.append(f'{lab.at} rules table Floor')
    yield


def chances(lab):
    lab.table('Chances')
    yield


def together(lab):
    """Two on one couch: how the second one comes in, what they do with each other, and how one helps the other up."""
    himself, rides, flies, floats = range(4)  # NovaPartyDoes
    see = 'oLink.x oLink.y oLink.State bag.Heart friend:oLink.x friend:oLink.y friend:oLink.State friend:oLink.NovaDoes friend:bag.Heart'
    beside, lift, throw = '0 rules friend 14 0 left', ('1 rules hold A', '3 rules hold none'), ('60 rules hold A', '62 rules hold none')

    def goes(steps, *lines, hearts=16):
        return lab.trial(steps, f'0 give Heart 0 {hearts - 16}', *lines, way='right', at=(-60, 0), sees=see)

    comes = {hearts: goes(60, '1 rules friend', '50 rules read friend:bag.HeartPiece friend:bag.Sword friend:bag.Shield friend:bag.Tunic friend:bag.Lamp', hearts=hearts) for hearts in (16, 5.5, 1)}
    pushed = goes(70, '0 rules friend 20 0 left', '1 rules hold right', '61 rules hold none')
    stopped = goes(70, '0 rules friend 20 0 left', '0 rules wall 0 -4 2 8', '1 rules hold right', '61 rules hold none')
    crowd = lab.trial(80, '0 rules friend 14 0 up', '0 rules wall -8 -5 7 2', '0 rules wall 1 -5 7 2', '1 rules hold up', '1 as 1 rules hold up', way='up', at=(-7, 0), sees=see)  # an opening for one, right between them
    thrown = goes(130, beside, *lift, *throw)
    off = goes(100, beside, *lift, '60 as 1 rules hold A', '62 as 1 rules hold none')
    over = goes(130, beside, '0 rules ground hole -4 -3 5 6', *lift, *throw)
    into = goes(260, beside, '0 rules ground hole -4 -3 14 6', *lift, *throw)
    struck = goes(60, beside, '1 as 1 let oLink LinkBounceBack 180 0 30', '2 rules hold A', '4 rules hold none')
    falls = goes(120, beside, '1 as 1 call HealthAdd -16')
    woken = goes(90, beside, '1 as 1 call HealthAdd -16', '60 as 1 let oLink UpdateState 1')
    raised = {hearts: goes(220, beside, '1 as 1 call HealthAdd -16', '100 rules hold A', '200 rules hold none', hearts=hearts) for hearts in (16, 1, 0.5, 0.25)}
    def help_up(*more, place=beside):
        return goes(220, place, '1 as 1 call HealthAdd -16', '100 rules hold A', '106 rules hold none', *more)

    tapped = help_up('101 rules read oLink.NovaRaises', '110 as 1 rules hold right', '158 as 1 rules hold none')
    walking = help_up('95 rules hold right', '100 rules hold right&A', '104 rules hold none')
    walks_off = help_up('150 rules hold left', '170 rules hold none')
    interrupted = help_up('130 let oLink LinkHit 180 0 12 1')
    both_press = help_up('100 as 1 rules hold A', '106 as 1 rules hold none', '128 rules hold A', '134 rules hold none')
    approaches = [help_up('101 rules read oLink.Facing', place=f'0 rules friend {dx * 26} {dy * 26} left') for dx, dy in WAYS.values()]
    gives = goes(120, '0 give Bombs 0 5', beside, '1 rules hold START', '3 rules hold none', '50 rules hold Y', '52 rules hold none', '110 rules read bag.Bombs friend:bag.Bombs')

    wear = 'bag.Sword bag.Tunic bag.Gloves bag.Lamp friend:bag.Sword friend:bag.Tunic friend:bag.Gloves friend:bag.Lamp'
    worn = goes(80, '0 give Sword 2', '0 give Tunic 1', '0 give Gloves 1', '0 give Lamp 0', beside, *(f'{step} rules gives {thing}' for step, thing in enumerate(('Sword', 'Tunic', 'Gloves', 'Lamp', 'Sword'), 5)),
                f'20 rules read {wear}', '25 as 1 rules gives Sword', f'30 rules read {wear}', '40 call NovaParty_TakeBack 1', '60 rules read bag.Sword bag.Tunic bag.Gloves bag.Lamp')
    bags = goes(40, '0 give BombBag 0', '0 give Bombs 0 12', beside, '1 as 1 give Bombs 0 3', '5 rules gives BombBag', '20 rules read bag.Bombs friend:bag.Bombs')
    hurt = beside, '1 call HealthAdd -6', '1 as 1 call HealthAdd -16'
    apart = '10 as 1 rules hold right', '34 as 1 rules hold none'
    caught_her = goes(140, *hurt, *apart, '40 rules thing Fairy 0 0 1')
    flew_to_her = goes(140, *hurt, *apart, '40 as 1 rules thing Fairy 0 0 1')
    both_well = goes(120, beside, '1 call HealthAdd -10', '30 rules thing Fairy 0 0 1')
    sung = lab.trial(420, *hurt, '10 rules hold A', '100 rules hold none', way='right', at=(-60, 0), sees='friend:oLink.NovaDoes ~Music_Fairy_Intro ~Music_Fairy_Main')

    pages = goes(130, '0 rules friend 48 0 left', '10 rules hold START', '10 as 1 rules hold SELECT', '13 rules hold none', '13 as 1 rules hold none', '40 as 1 rules hold down', '43 as 1 rules hold none',
                 '59 rules read friend:oMenu_Game.Focus oInventory.Cell', '60 rules hold down', '63 rules hold none', '79 rules read friend:oMenu_Game.Focus', '80 rules hold right', '83 rules hold none',
                 '99 rules read oInventory.Cell', '100 rules hold START', '100 as 1 rules hold down', '103 rules hold none', '103 as 1 rules hold none', '129 rules read friend:oMenu_Game.Focus #oInventory')

    def hall():
        lab.commands.append(f'{lab.at} rules hall')
        lab.at += 2

    def through(beside, behind):  # out of this hall, and the room there is the next one
        hall()
        return lab.trial(200, f'0 rules through 40 none {beside} {behind}', '95 rules hold none', '95 as 1 rules hold none', sees=see)

    doors = {'half beside each other': through(6, 0), 'one a step behind the other': through(0, 12), 'one far behind the other': through(0, 30)}

    def late(steps):
        hall()
        return lab.trial(300, '0 rules through 40 none 0 30 shuts', '1 as 1 rules hold none', f'{steps} as 1 rules hold on', '180 rules hold none', '180 as 1 rules hold none', sees=see)

    shuts = {steps: late(steps) for steps in range(60, 91, 5)}
    hall()
    parts = lab.trial(200, '0 rules through 40 none 0 30', '1 as 1 rules hold none', '95 rules hold none', '150 rules read #oDoor', '151 call NovaParty_TakeBack 1', '153 rules read #oDoor', sees=see)
    hall()
    leaves = lab.trial(260, '0 rules through 40 none 0 30', '1 as 1 rules hold none', '95 rules hold none', '150 as 1 call HealthAdd -16', sees=see)
    hall()
    opens = lab.trial(300, '0 rules through 40 none 0 30 shuts', '1 as 1 rules hold none', '60 as 1 rules hold on', '150 call Switch_Activate 1 -4', '180 rules hold none', '180 as 1 rules hold none', '299 rules read oDoor.Status', sees=see)
    hall()
    locked = lab.trial(240, '0 give Key 0 2', '0 rules through 40 none 10 0', '1 doors 2', '120 rules hold none', '120 as 1 rules hold none', '230 rules read bag.Key', sees=see)
    hall()
    ball = lab.trial(260, '0 rules through 40 none 0 30', '1 as 1 rules hold none', '95 rules hold none', '150 rules probe oEnemy_Soldier_Mace 0 14', '151 let oSoldierWeapon_Mace NovaRules_Circles',
                     *(f'{step} as 1 rules leaves' for step in range(160, 196)), '196 rooms oSoldierWeapon_Mace', '198 rules read #oSoldierWeapon_Mace', '199 as 1 rules read #oSoldierWeapon_Mace', '200 let oEnemy_Soldier_Mace Enemy_Destroy',
                     '202 rooms oSoldierWeapon_Mace', '204 rules read #oSoldierWeapon_Mace', '205 as 1 rules read #oSoldierWeapon_Mace', sees='oSoldierWeapon_Mace.y')
    hall()
    clouds = lab.trial(300, '0 rules through 40 none 0 30', '1 as 1 rules hold none', '95 rules hold none', '110 as 1 rules hold on',
                       *(f'{150 + 6 * n} rules falls {-90 + 45 * (n % 5)} {-60 - 30 * (n // 5)}' for n in range(15)), '215 as 1 rules hold none', '290 rules read #oItem_Key bag.Key', sees=see)
    hall()
    caught = goes(60, '0 rules friend 30 0 left', '10 rules wall -4 -1 2 2')
    alone = [lab.trial(60, '0 rules friend 48 0 left', *walls, '20 call NovaParty_TakeBack 1', way='right', at=(-60, 0), sees='oLink.x oLink.y oLink.FallSpawnX oLink.FallSpawnY')
             for walls in ((), [f'0 rules wall {wall}' for wall in ('-12 -5 2 10', '-5 -5 2 10', '-10 -5 5 2', '-10 3 5 2')])]
    carried = goes(100, beside, '1 as 1 rules hold A', '3 as 1 rules hold none', '60 call NovaParty_TakeBack 1', '70 rules hold left')
    helped = goes(100, beside, '1 call HealthAdd -16', '40 call NovaParty_TakeBack 1', '70 rules hold left')
    home = goes(110, '0 rules friend 48 0 left', '20 call NovaMinds_Parts')
    hall()
    star = lab.trial(200, '0 rules through 40 none 0 12', '90 rules hold none', '90 as 1 rules hold none', '105 rules thing Star 0 0 1', sees='oLink.State friend:oLink.State global.Paused')
    medallion = lab.trial(400, beside, '0 as 1 give Magic 0 64', '0 as 1 give Medallion 0 1', '1 as 1 equip Medallion',
                          '2 as 1 rules hold X', '4 as 1 rules hold none', '20 as 1 rules read #oMedallion',
                          '399 as 1 rules read #oMedallion oLink.State global.Paused', sees='oLink.State friend:oLink.State')
    both = goes(100, beside, '1 as 1 call HealthAdd -16', '40 call HealthAdd -16', '30 rules read #oLinkDeath', '99 rules read #oLinkDeath')  # nobody comes in after that
    yield

    away = lambda it, step=-1: it.of('friend:oLink.x')[step] - it.of('oLink.x')[step]
    flight = lambda it: (it.count('friend:oLink.NovaDoes', lambda does: does == flies), it.of('friend:oLink.x')[-1] - it.of('oLink.x')[-1])
    first = comes[16]
    begins, ready = first.first('friend:oLink.x', lambda x: x is not None), first.first('friend:oLink.State', lambda state: state == STANDING)
    yield 'a second one steps out of him: so many steps, so far to the right and down', f'{ready - begins}, {short(away(first))} {short(first.last("friend:oLink.y") - first.last("oLink.y"))}'
    for hearts, it in comes.items():
        yield f'a second one comes in beside somebody with {short(hearts)} hearts: his hearts, how many he can have, and those of the first one', f'{short(it.last("friend:bag.Heart"))}, {short(it.told[50][0])}, {short(it.last("bag.Heart"))}'
    yield 'he brings a sword, a shield, clothes and no lamp', ' '.join(short(value) for value in first.told[50][1:])
    for name, it in (('', pushed), (' before a wall', stopped)):
        yield f'somebody walks 60 steps against his friend{name}: how far both go', f'{short(it.last("oLink.x") - it.of("oLink.x")[0])}, {short(it.last("friend:oLink.x") - it.of("friend:oLink.x")[0])}'
    yield 'both walk side by side into an opening for one of them: how far each of them goes in 80 steps', ', '.join(short(crowd.of(name)[0] - crowd.last(name)) for name in ('oLink.y', 'friend:oLink.y'))
    lifted = thrown.first('friend:oLink.NovaDoes', lambda does: does == rides)
    yield 'he lifts his friend: steps until that one is on his hands', lifted - 1
    way = list(zip(thrown.of('friend:oLink.x'), thrown.of('friend:oLink.y')))[lifted - 1:lifted + 30]
    yield 'he lifts his friend: how high over him that one is then, and how far he goes in one step at most', f'{short(thrown.of("oLink.y")[lifted + 29] - way[-1][1])}, {short(max(math.dist(before, now) for before, now in zip(way, way[1:])))}'
    for name, it in (('he throws his friend', thrown), ('the friend gets off by himself', off), ('he throws his friend over a pit', over), ('he throws his friend into a pit', into)):
        steps, far = flight(it)
        yield f'{name}: steps in the air, how far away he is at the end, hearts that this takes from him', f'{steps}, {short(far)}, {short(16 - it.last("friend:bag.Heart"))}'
    states = [state for does, state in zip(struck.of('friend:oLink.NovaDoes'), struck.of('friend:oLink.State')) if does == rides]
    yield 'he lifts his friend whom something throws back right now: steps on his hands, and in how many of them he does something else', f'{len(states)}, {sum(state != 0 for state in states)}'
    yield 'thrown into a pit he falls', into.count('friend:oLink.State', lambda state: state == FALLING) > 0
    yield 'he loses his last heart: steps until he is a small light', falls.first('friend:oLink.NovaDoes', lambda does: does == floats) - 1
    yield 'the small light stays near his friend', f'{short(away(falls))} {short(falls.last("friend:oLink.y") - falls.last("oLink.y"))}'
    yield 'a door that has shut behind him lets the small light go on: steps in which he does anything', sum(does == floats and state != 0 for does, state in zip(woken.of('friend:oLink.NovaDoes'), woken.of('friend:oLink.State')))
    for hearts, it in raised.items():
        up = next((step for step, does in enumerate(it.of('friend:oLink.NovaDoes')) if step > 100 and does == himself), None)
        yield f'somebody with {short(hearts)} hearts helps him up: steps, hearts of both then', 'never' if up is None else f'{up - 100}, {short(it.last("bag.Heart"))} {short(it.last("friend:bag.Heart"))}'
    yield 'six steps on the button: progress on the first step, drift of the crystal and hearts afterwards', ', '.join(short(v) for v in (
        tapped.told[101][0], tapped.of('friend:oLink.x')[170] - tapped.of('friend:oLink.x')[100], tapped.last('bag.Heart'), tapped.last('friend:bag.Heart')))
    yield 'he presses while walking: the friend stands again', walking.last('friend:oLink.NovaDoes') == himself
    yield 'he walks away after 50 steps: his friend stays down and he keeps his hearts', walks_off.last('friend:oLink.NovaDoes') == floats and walks_off.last('bag.Heart') == 16
    yield 'a hit interrupts him even without knocking him away', interrupted.last('friend:oLink.NovaDoes') == floats and interrupted.count('oLink.State', lambda state: state == HIT) > 0
    yield 'both press and he presses again: steps until his friend stands, hearts given', f'{both_press.first("friend:bag.Heart", lambda v: v == 1) - 100}, {short(16 - both_press.last("bag.Heart"))}'
    yield 'he helps from 26 pixels above, below, left and right', ' '.join(short(it.last('friend:oLink.NovaDoes') == himself) for it in approaches)
    yield 'the first step turns him towards the crystal', ' '.join(FACING[it.told[101][0]] for it in approaches)
    yield 'the adventure is over when one has fallen, and when both have', f'{short(both.told[30][0] > 0)}, {short(both.told[99][0] > 0)}'
    yield 'he gives from five bombs: what both have then', ' '.join(short(value) for value in gives.told[110])
    dressed = lambda told: ' '.join(short(value) for value in told)
    yield 'he gives his sword, clothes, gloves and lamp, and once more his sword: what both wear then', f'{dressed(worn.told[20][:4])}, {dressed(worn.told[20][4:])}'
    yield 'the friend gives the sword back: what both wear then', f'{dressed(worn.told[30][:4])}, {dressed(worn.told[30][4:])}'
    yield 'and steps back: what the first one wears then', dressed(worn.told[60])
    yield 'he gives his bag with twelve bombs to a friend who has three: what both have then', dressed(bags.told[20])
    for how, it in (('he catches a small fairy while his friend has fallen', caught_her), ('a light floats to a small fairy', flew_to_her)):
        up = next((step for step, does in enumerate(it.of('friend:oLink.NovaDoes')) if step > 5 and does == himself), None)
        yield f'{how}: steps until both stand, hearts of both then', f'{short(up and up - 40)}, {short(it.last("bag.Heart"))} {short(it.last("friend:bag.Heart"))}'
    yield 'he catches one while both stand: hearts of both then', f'{short(both_well.last("bag.Heart"))} {short(both_well.last("friend:bag.Heart"))}'
    up = next(step for step, does in enumerate(sung.of('friend:oLink.NovaDoes')) if step > 5 and does == himself)
    yield 'he gets up: steps in which the beginning of the song of the fairies is there, and in which the rest of it is', ', '.join(str(sung.count(name, bool)) for name in sung.names[1:])
    yield 'both have a page open: the chosen row of the second one after he has pressed down, after the first one has, and after he has done so in the step in which the first one closes his bag', f'{short(pages.told[59][0])}, {short(pages.told[79][0])}, {short(pages.told[129][0])}'
    yield 'the place in the bag of the first one before and after he has pressed right, and whether it is closed in the end', f'{short(pages.told[59][1])}, {short(pages.told[99][0])}, {short(pages.told[129][1] == 0)}'
    for how, it in doors.items():
        stand = max(it.first(name, lambda x, last=it.last(name): x == last) for name in ('oLink.x', 'oLink.y', 'friend:oLink.x', 'friend:oLink.y'))
        yield f'two go through a door {how}: steps until both stand behind it, and how far apart', f'{stand}, {short(away(it))} {short(it.last("friend:oLink.y") - it.last("oLink.y"))}'
    yield 'a friend comes 60 to 90 steps later through a door that shuts behind the first one: how far behind him he stands in the end', ' '.join(short(abs(it.last('friend:oLink.y') - it.last('oLink.y'))) for it in shuts.values())
    yield 'the second one steps back while he is in another room: doors that are awake for the first one before and after', ' '.join(short(parts.told[step][0]) for step in (150, 153))
    apart = [math.dist(places[:2], places[2:]) for places in zip(*(leaves.of(name) for name in ('oLink.x', 'oLink.y', 'friend:oLink.x', 'friend:oLink.y')))]
    yield 'the second one loses his last heart in another room: how far from his friend he is then, steps until his light is there, and how far away it is in the end', f'{short(apart[149])}, {next(step for step, far in enumerate(apart) if step > 150 and far < 90) - 150}, {short(apart[-1])}'
    yield 'the room opens while the friend is still on his way into it: the door behind him stays open', opens.told[299][0] == 0
    yield 'two who walk side by side touch a locked door in the same step: how many of their two keys are left', short(locked.told[230][0])
    yield 'the friend goes home while the first one stands in a hall: pixels that this moves him', short(max(abs(alone[0].last(name) - alone[0].of(name)[0]) for name in ('oLink.x', 'oLink.y')))
    yield 'and between four walls over which he was thrown: he stands where he came into the room', alone[1].last('oLink.x') == alone[1].last('oLink.FallSpawnX') and alone[1].last('oLink.y') == alone[1].last('oLink.FallSpawnY')
    yield 'the friend goes home while he holds the first one on his hands: that one walks on by himself, and so far in 30 steps', short(carried.of('oLink.x')[69] - carried.last('oLink.x'))
    yield 'and while the first one has fallen: hearts that he has then, and how far he walks', f'{short(helped.last("bag.Heart"))}, {short(helped.of("oLink.x")[69] - helped.last("oLink.x"))}'
    light, gone = home.first('friend:oLink.NovaDoes', lambda does: does == floats), max(step for step, x in enumerate(home.of('friend:oLink.x')) if x is not None) + 1
    yield 'the second one steps back: steps until he is a small light and until he is gone, and how far from his friend it was then', f'{light - 20}, {gone - 20}, {short(away(home, gone - 1))}'
    beyond = [y is None for y in ball.of('oSoldierWeapon_Mace.y')[160:196]]
    yield 'the ball of a soldier flies over the border of a room that falls asleep behind the friend: in how many of 36 steps it is there, and how many balls are gone with him', f'{sum(beyond)}, {short(sum(ball.told[step][0] for step in (198, 199)) - sum(ball.told[step][0] for step in (204, 205)))}'
    yield 'fifteen enemies with a key fall one after the other while the friend comes in through the door: keys that lie there afterwards, and that somebody has', ' '.join(short(value) for value in clouds.told[290])
    out = caught.of('friend:oLink.x')
    yield 'something comes out of the floor where the friend stands: steps until he is beside it, and how far he goes', f'{next(step for step, x in enumerate(out) if x == out[-1]) - 10}, {short(out[-1] - out[0])}'
    yield 'a star lies where the first of two still walks in through a door: steps until the room goes on for him, and until one of them has the star', starry(star, 105)
    yield 'the friend uses the medallion in the same room: steps he stands still, and afterwards medallion, state and paused', f'{medallion.count("friend:oLink.State", lambda state: state != STANDING)}, {" ".join(short(v) for v in (*medallion.told[20], *medallion.told[399]))}'


def several(lab):
    """Three and four on one couch: how many enemies more they meet, whose place somebody gets, who is helped up by whom, and when an adventure is over."""
    lab.table('Guests')
    himself, rides, flies, floats = range(4)  # NovaPartyDoes
    others = 'friend:', 'friend2:', 'friend3:'
    everybody = ('', *others)
    places = ' '.join(f'{who}oLink.{axis}' for who in everybody for axis in 'xy')
    does = ' '.join(f'{who}oLink.NovaDoes' for who in others)
    hearts = ' '.join(f'{who}bag.Heart' for who in everybody)
    beside, behind, far = '0 rules friend 14 0 left', '0 rules friend -14 0 right', '0 rules friend 44 0 left'

    def goes(steps, *lines, at=(-40, 0), sees=''):
        return lab.trial(steps, *lines, way='right', at=at, sees=sees or f'{places} {does} {hearts}')

    def there(it, step):
        return [who for who in range(1, 4) if it.of(f'{others[who - 1]}oLink.x')[step] is not None]

    def stands(it):
        return [who for who in range(1, 4) if it.last(f'{others[who - 1]}oLink.NovaDoes') == himself]

    def falls(step, *who):
        return [f'{step} as {one} call HealthAdd -16' for one in who]

    comes = goes(150, '1 rules friend', '50 rules friend', '100 rules friend')
    leaves = goes(200, '1 rules friend', '50 rules friend', '100 as 1 call NovaParty_TakeBack 1', '150 rules friend')
    crowd = lab.trial(140, '0 rules friend 14 0 up', '0 rules friend 0 16 up', '0 rules friend 14 16 up', '0 rules wall -10 -5 9 2', '0 rules wall 1 -5 9 2', '1 rules hold up', *(f'1 as {who} rules hold up' for who in (1, 2, 3)),
                      way='up', at=(-7, 0), sees=places)
    twice = goes(220, beside, '0 rules friend 28 0 left', *falls(1, 1), '100 rules hold A', '100 as 2 rules hold A', '106 rules hold none', '106 as 2 rules hold none')
    small = goes(140, beside, far, *falls(1, 1, 2), '60 rules thing Fairy 0 0 1')
    both = goes(140, beside, far, *falls(1, 1, 2), '60 call NovaPartyLight_RaiseWith 8 1')
    one_by_one = goes(420, beside, behind, *falls(1, 1, 2), '100 rules hold A', '106 rules hold none', '240 rules hold left', '244 rules hold none', '250 rules hold A', '256 rules hold none')
    carried = goes(90, beside, '0 rules friend 28 0 left', '1 rules hold A', '3 rules hold none', '40 as 2 rules hold A', '42 as 2 rules hold none')
    second = goes(90, beside, behind, '1 rules hold A', '3 rules hold none', '40 as 2 rules hold A', '42 as 2 rules hold none')
    bag = goes(60, beside, '0 rules friend 28 0 left', '0 give Bombs 0 2', '1 as 1 give Bombs 0 3', '1 as 2 give Bombs 0 5', '20 as 2 call NovaParty_TakeBack 2', '40 rules read bag.Bombs friend:bag.Bombs')
    over = goes(200, beside, behind, far, *falls(1, 1, 2, 3), '80 rules read #oLinkDeath', '81 call HealthAdd -16', '180 rules read #oLinkDeath')

    yield
    yield 'three step out of him one after the other: who is there after each of them', ', '.join(' '.join(map(str, there(comes, step))) for step in (45, 95, 145))
    yield 'the second one goes, and somebody else comes in: who is there before that, in between and afterwards', ', '.join(' '.join(map(str, there(leaves, step))) for step in (95, 145, 195))
    yield 'four walk into an opening for one of them, two beside each other and two behind those: how far each of them goes in 140 steps', ', '.join(short(crowd.of(f'{who}oLink.y')[0] - crowd.last(f'{who}oLink.y')) for who in everybody)
    yield 'two get up the same friend at once: hearts that all three have then', ' '.join(short(twice.last(f'{who}bag.Heart')) for who in everybody[:3])
    yield 'two have fallen, and he catches a small fairy: who stands then', ' '.join(map(str, stands(small))) or 'nobody'
    yield 'two have fallen, and a great fairy comes: who stands then', ' '.join(map(str, stands(both))) or 'nobody'
    yield 'he gets up two, one after the other: hearts that all three have then', ' '.join(short(one_by_one.last(f'{who}bag.Heart')) for who in everybody[:3])
    yield 'he holds a friend on his hands, and a third one wants to lift that friend: steps that the third one holds somebody', short(sum(does == rides for does in carried.of('friend2:oLink.NovaDoes')) + 0)
    yield 'he holds a friend on his hands, and a third one behind him wants to lift him: whether he is lifted', any(x != second.of('oLink.x')[45] for x in second.of('oLink.x')[45:])
    yield 'the third one goes with five bombs in his bag: how many each of the others has then', ' '.join(short(value) for value in bag.told[40])
    yield 'three of four have fallen, and then the last one: whether it is over', ', '.join('yes' if over.told[step][0] else 'no' for step in (80, 180))


def towers(lab):
    """Lift, walk and throw with the players in either order. Only the bottom one of a flying tower has a flight."""
    himself, rides, flies = range(3)
    seats = ('', 'friend:', 'friend2:', 'friend3:')
    watches = ' '.join(place + name for place in seats for name in ('oLink.x', 'oLink.y', 'oLink.NovaDoes', 'oLink.Invincible', 'bag.Heart'))

    def hold(who, start, key='A', steps=3):
        return [f'{start} as {who} rules hold {key}', f'{start + steps} as {who} rules hold none']

    def build(order, *more, steps=230):
        first = order.index(0)
        friends = [f'0 rules friend {14 * (order.index(i) - first)} 0 right' for i in range(1, len(order))]
        lifts = [line for n in range(len(order) - 2, -1, -1) for line in hold(order[n], 85 - n * 40, steps=28)]
        return lab.trial(steps, *friends, *lifts, *more, way='right', at=(-60 + first * 14, 0), sees=watches)

    def at(it, who, step, name='NovaDoes'):
        return it.rows[step][it.names.index(seats[who] + 'oLink.' + name)]

    def together(it, order, step, base=himself):
        if at(it, order[0], step) != base:
            return False
        return all(at(it, b, step) == rides and at(it, a, step, 'x') == at(it, b, step, 'x')
                   and at(it, a, step, 'y') - at(it, b, step, 'y') >= 16 for a, b in zip(order, order[1:]))

    moves = {}
    for order in ((0, 1, 2), (2, 1, 0), (0, 1, 2, 3), (3, 2, 1, 0)):
        a, b = order[:2]
        moves[order] = build(order, *hold(a, 115, 'down', 8), *hold(a, 125, 'right', 12), *hold(a, 140), *hold(b, 172, 'right', 6), *hold(b, 185))
    both = {order: build(order, *(line for i in order for line in hold(i, 140, steps=50))) for order in ((0, 2, 1, 3), (3, 1, 2, 0))}
    order = (0, 1, 2, 3)
    hop = build(order, *hold(2, 120), *hold(2, 145))
    top = build(order, *hold(3, 120, 'up', 4), *hold(3, 126))
    again = build(order, *hold(1, 120, 'left', 5), *hold(1, 126), *hold(1, 150, 'right'), *hold(0, 155, 'left'), *hold(0, 170), *hold(0, 200), steps=250)
    hit = build(order, '120 let oLink LinkHit 180 1 10 1')
    leaves = build(order, '120 call NovaParty_TakeBack 1', '160 rules friend 14 0 left', *hold(1, 170), *hold(1, 205), steps=260)
    wall = build(order, '118 rules wall -3 -3 2 6', *hold(0, 120))
    low = build(order, '115 rules wall -3 -3 2.125 6', '116 set oWall:image_xscale=2.125 BlockItems 0', *hold(0, 125))
    across = build(order, '115 rules ground hole -4 -3 4 6', *hold(0, 125))
    pit = build(order, '118 rules ground hole -4 -3 14 6', *hold(0, 120), steps=330)
    pot = lab.trial(140, '0 rules friend 14 0 right', '0 rules friend -14 0 right', '0 rules pot 32 0', *hold(1, 5), *hold(0, 50), *hold(2, 85),
                    '120 rules read friend:#oPot friend:oLink.ItemHolding', way='right', sees=watches)
    yield
    for order, it in moves.items():
        a, b, c = order[:3]
        name = ' '.join(map(str, order))
        yield f'{name} walk and turn together, fly together and land together', (all(together(it, order, step) for step in range(115, 140))
            and together(it, order[1:], 151, flies) and together(it, order[1:], 170) and together(it, order[2:], 215))
        yield f'{name} pixels down, right, thrown, walked by the next one and thrown again', ' '.join(short(distance) for distance in (
            at(it, a, 139, 'y') - at(it, a, 114, 'y'), at(it, a, 139, 'x') - at(it, a, 114, 'x'), at(it, b, 170, 'x') - at(it, a, 139, 'x'),
            at(it, b, 184, 'x') - at(it, b, 170, 'x'), at(it, c, 215, 'x') - at(it, b, 184, 'x')))
    for order, it in both.items():
        a, b = order[:2]
        flight = [x for x, state in zip(it.of(seats[b] + 'oLink.x'), it.of(seats[b] + 'oLink.NovaDoes')) if state == flies]
        yield f'all hold the button with seat {a} at the bottom, one throw in three-pixel steps', (flight == [at(it, a, 139, 'x') + 3 * n for n in range(1, 22)]
            and together(it, order[1:], 151, flies) and together(it, order[1:], 205))
    yield 'the third one gets off with the fourth and throws him', (together(hop, (0, 1), 140) and together(hop, (2, 3), 140)
        and at(hop, 2, 140, 'x') - at(hop, 0, 140, 'x') == 18 and at(hop, 3, 180, 'x') - at(hop, 2, 180, 'x') == 66)
    yield 'the highest gets off to the north, one hop from the ground under him', (together(top, (0, 1, 2), 170) and at(top, 3, 170) == himself
        and at(top, 3, 170, 'x') == at(top, 0, 170, 'x') and at(top, 0, 170, 'y') - at(top, 3, 170, 'y') == 18)
    yield 'get off, walk back, lift again and throw to the left', (together(again, (1, 2, 3), 140) and together(again, (0, 1, 2, 3), 196)
        and together(again, (1, 2, 3), 240) and at(again, 0, 196, 'x') - at(again, 1, 240, 'x') == 66)
    yield 'after a hit the other three stand behind him', together(hit, (1, 2, 3), 160) and at(hit, 1, 160, 'x') < at(hit, 0, 160, 'x')
    yield 'the second one leaves, the two above land together, he returns and throws the first', (together(leaves, (0, 1, 2, 3), 119) and together(leaves, (2, 3), 155)
        and at(leaves, 0, 200) == rides and at(leaves, 0, 212) == flies and not at(leaves, 0, -1, 'Invincible'))
    yield 'thrown at a wall, all three stop on this side', together(wall, (1, 2, 3), 170) and 0 < at(wall, 1, 170, 'x') - at(wall, 0, 170, 'x') < 36
    yield 'the same distance over a low wall and over a pit', all(together(it, (1, 2, 3), 170) and at(it, 1, 170, 'x') - at(it, 0, 170, 'x') == 66 for it in (low, across))
    yield 'thrown into a pit, all four come back with all their hearts and can be hurt again', all(at(pit, i, -1) == himself and not at(pit, i, -1, 'Invincible')
        and pit.last(seats[i] + 'bag.Heart') == 16 for i in range(4))
    yield 'a pair with a pot keeps it and cannot become a tower of three', together(pot, (0, 1), 120) and pot.told[120][0] == 1 and pot.told[120][1] > 0


def purses(lab):
    """The purse in Bags, through the same buttons as any other cell. A long last press must only give once."""
    def press(at, button):
        return [f'{at} rules hold {button}', f'{at + 2} rules hold none']

    opens = [line for i, button in enumerate(('START', 'R', 'A')) for line in press(1 + i * 6, button)]
    eleven = [*press(44, 'left'), *press(50, 'up')]
    others = ('0 rules friend -20 0 right', '0 rules friend 0 24 up')
    read = 'bag.Rupee friend:bag.Rupee friend2:bag.Rupee friend3:bag.Rupee'

    def tries(*steps, amount=40, end='A', far=14):
        return lab.trial(110, f'0 give Rupee 0 {amount}', f'0 rules friend {far} 0 left', *opens, *steps, f'70 rules hold {end}', '96 rules hold none', sees=read)

    approach = ('0 rules friend 44 0 left', *press(1, 'START'), '7 rules hold R', '24 as 1 rules hold left', '44 as 1 rules hold none', '63 rules hold none')
    gifts = {
        'holds the button that opens the purse': lab.trial(110, '0 give Rupee 0 40', '0 rules friend 14 0 left', *opens[:-1], sees=read),
        'a friend comes close while he holds the page button': lab.trial(110, '0 give Rupee 0 40', *approach, *press(71, 'A'), sees=read),
        'holds confirm on one rupee': tries(),
        'his friend stands exactly 34 pixels away': tries(far=34),
        'his friend stands one pixel too far': tries(far=35),
        'his friend falls before he can give': tries('50 as 1 call HealthAdd -16'),
        'picks eleven and goes back': tries(*eleven, end='B'),
        'gives eleven to the next of three friends': tries(*others, *eleven, *press(57, 'R')),
        'his friend walks away while another stays': tries(others[0], '39 as 1 rules hold right'),
        'his friend starts to leave while another stays': tries(others[0], '68 call NovaParty_Part 1'),
        'a purchase leaves him too little': tries(*eleven, '68 set oHUD AddRupees -35'),
        'he can give from a pickup before the counter has caught up': tries(*press(30, 'left'), *press(37, 'left'), *press(46, 'up'), '6 set oHUD AddRupees 80', amount=0),
        'a friend is still paying for a purchase': tries('1 as 1 give Rupee 0 35', *eleven, '68 as 1 set oHUD AddRupees -26'),
        'the last ten he found are still being counted': tries(*eleven, '68 set oHUD AddRupees 10', amount=11),
        'the gift would no longer fit': tries(*eleven, '68 as 1 give Rupee 0 9989'),
        'the challenge leaves room for just one': tries('0 rules apply 0,0,0,0,0,3,0,0,0,0,0,0', '1 as 1 give Rupee 0 199', '96 rules apply 0,0,0,0,0,0,0,0,0,0,0,0'),
        'the last pickup fills the purse': tries('1 as 1 give Rupee 0 9979', '68 as 1 set oHUD AddRupees 20'),
        'he has nothing to give': tries(amount=0),
    }
    yield
    for name, trial in gifts.items():
        yield name, ' '.join(short(trial.last(key)) for key in read.split() if trial.last(key) is not None)


def hands(lab):
    """A game of chance with all that two of them have (NovaRulesHands.gml). It ends the program as soon as it is over."""
    lab.trial(60000, '0 rules friend 14 0 left', '1 rules hands 3000', way='right', at=(-60, 0))
    yield


GROUPS = {function.__name__: function for function in (sword, hurt, move, foes, things, shops, bag, gems, challenges, chances, plans, together, several, towers, purses, hands)}


def play(given, name):
    """The rules of a group as this program has them: (what it is, its number), and what went wrong."""
    lab, facts = Lab(), []
    group = GROUPS[name](lab)
    next(group)
    commands = ['1 day 5 10', '2 play 0', '160 floor 3', f'{START - 20} rules hall', f'{START - 2} state', *lab.commands]
    with tempfile.TemporaryDirectory() as folder:
        (Path(folder) / 'nova-stage.txt').write_text('\n'.join(sorted(commands, key=lambda line: int(line.split()[0]))) + '\n')
        (Path(folder) / 'options.ini').write_text(f'[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="{int(given.quality > 0)}"\r\nHD2DQuality="{given.quality}"\r\n')
        call = [given.program, '--additions', given.pack, '--saves', folder, '--hidden', '--fast', '--strict', '--seed', '6', '--screen', '320x240', '--every', '10',
                '--steps', str(lab.at + 2), given.original]
        done = subprocess.run(call, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=3600)
    if given.keep:
        given.keep.mkdir(parents=True, exist_ok=True)
        (given.keep / f'{name}.txt').write_text('\n'.join(commands) + '\n\n' + done.stdout)
    wrong = [line for line in done.stdout.splitlines() if re.match(r'\[stage\] \d+ error', line) or line.startswith('error') or 'script error' in line]
    if done.returncode or wrong:
        return [], wrong[:5] + [f'the program ended with {done.returncode}', *(last_words(done.stdout.splitlines()) if done.returncode else [])]
    lab.read(done.stdout)
    try:
        for what, value in group:
            facts.append((what, short(value)))
    except (TypeError, ValueError, KeyError, IndexError, StopIteration) as error:  # what it looks for has not happened at all
        wrong.append(f'behind "{facts[-1][0] if facts else "the beginning"}" nothing can be measured any more: {error!r}')
    told = [line[7:].partition(': ') for line in done.stdout.splitlines() if line.startswith('[rule] ')]
    facts += [(what, value.strip() or 'nothing') for what, _, value in told]
    return facts, wrong


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('program')
    parser.add_argument('pack')
    parser.add_argument('original')
    parser.add_argument('groups', nargs='*', metavar='GROUP', help=f'only these: {", ".join(GROUPS)}')
    parser.add_argument('--quality', type=int, default=0, help='0 is the flat view, 1 to 3 the HD-2D view')
    parser.add_argument('--write', action='store_true', help='note down the numbers of today')
    parser.add_argument('--jobs', type=int, default=3, help='groups that run at the same time')
    parser.add_argument('--keep', type=Path, metavar='FOLDER', help='the commands and the log of each group')
    given = parser.parse_args()
    begun, rules, broken = time.monotonic(), 0, 0
    names = given.groups or list(GROUPS)
    with ThreadPoolExecutor(given.jobs) as pool:
        for name, (facts, wrong) in zip(names, pool.map(lambda name: play(given, name), names)):
            file = KEPT / f'{name}.txt'
            if given.write and not wrong:
                KEPT.mkdir(exist_ok=True)
                file.write_text('\n'.join(f'{what} = {value}' for what, value in facts) + '\n')
            should = [line.split(' = ', 1) for line in file.read_text().splitlines()] if file.exists() else []
            now, was = dict(facts), dict(should)
            if facts:
                wrong += [f'{what}: {was[what]} is right, it is {now[what]}' for what in was if what in now and now[what] != was[what]]
                wrong += [f'{what}: {was[what]} is right, and now nobody says it' for what in was if what not in now]
                wrong += [f'{what}: nobody has said what is right, it is {now[what]}' for what in now if what not in was]
            rules, broken = rules + len(facts), broken + len(wrong)
            print(*(f'{name}: {line}' for line in wrong), sep='\n', end='\n' if wrong else '')
    print(f'{rules} rules, {broken} broken, {time.monotonic() - begun:.0f} s')
    return broken > 0


if __name__ == '__main__':
    sys.exit(main())
