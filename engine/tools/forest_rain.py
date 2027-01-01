#!/usr/bin/env python3
"""The opening storm, hand-drawn drops and a loop of sound made from scratch. Run forest_rain.py [GAME_FOLDER] to remake the four sheets and the loop."""
import array
import math
import random
import subprocess
import sys
from pathlib import Path

from PIL import Image

from firework_sounds import RATE, high_pass, low_pass, noise

# The air moves a drop three pixels to the left for eight down. Its bright end is lowest.
DROP = [
    '........',
    '......a.',
    '......a.',
    '.....b..',
    '.....b..',
    '.....b..',
    '....c...',
    '....c...',
    '....c...',
    '...c....',
    '...d....',
    '..ad....',
    '..d.....',
    '..e.....',
    '.e......',
    '.d......',
]

# Contact at (4, 5), spray drifting to the left, then a glint on the ground.
SPLASH = [
    ('........', '........', '........'),
    ('........', '........', '........'),
    ('........', '..c.....', '........'),
    ('..c.....', '.b....d.', '........'),
    ('...d.c..', '....a.b.', 'a.......'),
    ('...dec..', '..c...d.', '.....b..'),
    ('....b...', '...bc...', '..ab....'),
    ('........', '........', '........'),
]

# Give the tail enough light to read against the bare greens of No Lights.
STORM = {'a': '9acaf986', 'b': 'a2d4fba2', 'c': 'b4dcffc8', 'd': 'c2e1f9df', 'e': 'ddf4fff1'}
DAY = {'a': 'aad4fa89', 'b': 'bce4fa99', 'c': 'baecf7aa', 'd': 'ceeeffbd', 'e': 'f0fbffcf'}


def paint(folder):
    for suffix, palette in [('', STORM), ('_NoLights', DAY)]:
        for name, rows in [('Drop', DROP), ('Splash', [''.join(row) for row in SPLASH])]:
            sheet = Image.new('RGBA', (len(rows[0]), len(rows)))
            for y, row in enumerate(rows):
                for x, ink in enumerate(row):
                    if ink != '.':
                        sheet.putpixel((x, y), tuple(bytes.fromhex(palette[ink])))
            sheet.save(folder / f'sNovaRain{name}{suffix}.png', optimize=True)


def patter(count, dice, strikes, low, high, decay):
    """A scatter of short impacts. Where the recording ends, the rest of a drop wraps to its beginning."""
    sound = [0.0] * count
    for _ in range(strikes):
        start = dice.randrange(count)
        loud = dice.uniform(0.18, 1) ** 2
        lasts = decay * dice.uniform(0.65, 1.4)
        turn = math.tau * dice.uniform(low, high) / RATE
        hiss = 0
        for i in range(round(6 * lasts * RATE)):
            t = i / RATE
            hiss += 0.57 * (dice.uniform(-1, 1) - hiss)
            strike = math.sin(turn * i) * math.exp(-t / 0.0013) + hiss * 1.65
            sound[(start + i) % count] += loud * strike * min(t / 0.0007, 1) * math.exp(-t / lasts)
    return sound


def balance(sound, rms):
    scale = rms / math.sqrt(sum(x * x for x in sound) / len(sound))
    return [x * scale for x in sound]


def forest():
    # Keep it in the mixer's short sound cache, in mono. The wash of the canopy runs on behind nearer drops.
    dice = random.Random(582)
    count = 6 * RATE
    overlap = RATE // 2
    canopy = noise((count + overlap) / RATE, dice)
    far = balance(high_pass(low_pass(canopy, 350), 105), 0.091)
    near = balance(low_pass(low_pass(high_pass(canopy, 630), 3200), 4900), 0.048)
    air = [a + b for a, b in zip(far, near)]
    # Equal power through the join. At sample zero we hear the very next sample after the end.
    for i in range(overlap):
        angle = math.pi * 0.5 * i / overlap
        air[i] = math.cos(angle) * air[i + count] + math.sin(angle) * air[i]
    leaves = balance(patter(count, dice, 1150, 1400, 4600, 0.0038), 0.054)
    earth = balance(patter(count, dice, 270, 450, 1390, 0.005), 0.033)
    # A gust brings nearer drops. The ripple of the leaves comes and goes faster than the wash below.
    for i in range(count):
        turn = math.tau * i / count
        leaves[i] *= 1 + 0.16 * math.sin(3 * turn) + 0.10 * math.sin(8 * turn)
        air[i] *= 1 + 0.06 * math.sin(2 * turn)
    loop = [math.tanh(1.08 * (a + b + c)) for a, b, c in zip(air, leaves, earth)]
    # Let the encoder start and finish in a quiet patch between impacts.
    cut = min(range(8, RATE // 4), key=lambda i: sum(v * v for v in loop[i - 8:i + 8]))
    return loop[cut:] + loop[:cut]


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2] / 'game'
    paint(folder / 'pictures')
    samples = array.array('h', (round(value * 32767) for value in forest()))
    if sys.byteorder == 'big':
        samples.byteswap()
    subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '1', '-i', '-', '-c:a', 'libvorbis', '-q:a', '3',
                    '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:a', '+bitexact', str(folder / 'sounds/Sound_NovaRain.ogg')],
                   input=samples.tobytes(), check=True)


if __name__ == '__main__':
    main()
