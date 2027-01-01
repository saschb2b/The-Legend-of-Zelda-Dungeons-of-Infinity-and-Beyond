#!/usr/bin/env python3
"""The opening storm, hand-drawn drops and a loop of sound made from scratch. Run forest_rain.py [GAME_FOLDER] to remake the four sheets and the loop."""
import array
import math
import random
import subprocess
import sys
from pathlib import Path

from PIL import Image

from firework_sounds import RATE, high_pass, low_pass, noise, smooth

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


def balance(sound, rms):
    scale = rms / math.sqrt(sum(x * x for x in sound) / len(sound))
    return [x * scale for x in sound]


def drift(count, dice, spans, amount):
    """Slowly changing envelopes stitched into a ring."""
    points = [1 + dice.uniform(-amount, amount) for _ in range(spans)]
    level = []
    for i in range(count):
        j, part = divmod(i * spans, count)
        level.append(points[j] + smooth(0, 1, part / count) * (points[(j + 1) % spans] - points[j]))
    return level


def wash(count, dice, low, high, rms):
    """A whole layer of leaves, heard across the clearing."""
    overlap = RATE // 2
    air = noise((count + overlap) / RATE, dice)
    sound = low_pass(low_pass(high_pass(air, low), high), high * 1.15)
    for i in range(overlap):
        angle = math.pi * 0.5 * i / overlap
        sound[i] = math.cos(angle) * sound[count + i] + math.sin(angle) * sound[i]
    return balance(sound[:count], rms)


def scatter(count, dice, drops, rise, length, low, high, rms):
    """Water spreads on contact. Its noise is loudest after it has landed, with no ringing note."""
    wet = [0.0] * count
    for _ in range(drops):
        start = dice.randrange(count)
        size = dice.uniform(0.65, 1.5)
        strength = dice.uniform(0.15, 1) ** 1.6
        attack, decay = round(size * rise * RATE), round(size * length * RATE)
        for i in range(attack + decay):
            phase = i / attack if i < attack else 1 - (i - attack) / decay
            wet[(start + i) % count] += strength * phase ** 2 * (3 - 2 * phase)
    wet = [a * dice.uniform(-1, 1) for a in wet]
    # Warm the filters with the previous lap so the join is quiet even in the middle of a drop.
    wet = wet[-RATE // 20:] + wet
    soft = low_pass(low_pass(high_pass(wet, low), high), high * 1.2)
    return balance(soft[-count:], rms)


def forest():
    dice = random.Random(994)
    count = 6 * RATE
    # The distant trees are common to both ears. The nearer leaves and grass move from right to left.
    woods = wash(count, dice, 72, 326, 0.074)
    deep = wash(count, dice, 285, 1140, 0.043)
    gust = drift(count, random.Random(72), 5, 0.28)
    stereo = []
    for side in range(2):
        distant = wash(count, dice, 160, 640, 0.050)
        canopy = wash(count, dice, 840, 3300, 0.043)
        flutter = drift(count, dice, 30, 0.21)
        grass = scatter(count, dice, 2100, 0.002, 0.008, 1900, 5350, 0.025)
        leaves = scatter(count, dice, 582, 0.0025, 0.013, 650, 2520, 0.035)
        ground = scatter(count, dice, 230, 0.007, 0.023, 290, 880, 0.018)
        fronds = scatter(count, dice, 52, 0.014, 0.073, 970, 3560, 0.019)
        through = scatter(count, dice, 142, 0.0017, 0.0084, 1050, 3270, 0.018)
        ahead = side * round(0.79 * RATE)
        loop = []
        for i in range(count):
            sway = gust[(i + ahead) % count]
            far = 0.93 * woods[i] + deep[i] + distant[i] * (0.64 + 0.36 * sway)
            sweep = (canopy[i] * flutter[i] + grass[i] + fronds[i]) * sway
            near = leaves[i] + ground[i] + through[i]
            loop.append(0.83 * math.tanh(1.49 * (far + sweep + near)))
        stereo.append(loop)
    # Choose one quiet cut for the encoder and keep the channels together.
    cut = min(range(8, RATE // 4), key=lambda i: sum(v * v for channel in stereo for v in channel[i - 8:i + 8]))
    frames = list(zip(*stereo))
    return [value for pair in frames[cut:] + frames[:cut] for value in pair]


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2] / 'game'
    paint(folder / 'pictures')
    samples = array.array('h', (round(value * 32767) for value in forest()))
    if sys.byteorder == 'big':
        samples.byteswap()
    subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '2', '-i', '-', '-c:a', 'libvorbis', '-q:a', '3',
                    '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:a', '+bitexact', str(folder / 'sounds/Sound_NovaRain.ogg')],
                   input=samples.tobytes(), check=True)


if __name__ == '__main__':
    main()
