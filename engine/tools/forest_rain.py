#!/usr/bin/env python3
"""The opening storm, hand-drawn drops and four loops of sound made from scratch."""
import argparse
import array
import math
import random
import subprocess
import sys
import wave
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


def filter_loop(sound, low, high):
    # Warm the filters with the previous lap, including the tail of any drop that crosses the join.
    warm = sound[-RATE // 20:] + sound
    return low_pass(low_pass(high_pass(warm, low), high), high * 1.2)[-len(sound):]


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
    # Water spreads after the first touch. Give the softer part longer to die away.
    # There is always fine rain behind it, even between two heavy drops.
    mean = sum(wet) / count
    trail = low_pass(wet[-RATE:] + wet, 1 / (math.tau * 2.4 * length))[-count:]
    air = noise(count / RATE, dice)
    touch = filter_loop([a * b for a, b in zip(wet, air)], low, high)
    # Give the lingering spray different noise from the initial contact.
    air = air[count // 2:] + air[:count // 2]
    spray = filter_loop([(0.70 * mean + 0.30 * a) * b for a, b in zip(trail, air)], low * 0.52, high * 0.72)
    return balance([a + b for a, b in zip(balance(touch, 1), balance(spray, 1.5))], rms)


def shed(count, dice):
    """Large drops gather on a leaf. It dips, scatters fine spray and sheds water onto the ground below."""
    leaves, grass, soil = ([0.0] * count for _ in range(3))

    def brush(on, start, strength, length, tone):
        # A soft splash with an early flick, a little body and a receding tail.
        bright, dark = 0, 0
        coefficient = 1 - math.exp(-math.tau * tone / RATE)
        attack = length * dice.uniform(0.10, 0.25)
        for i in range(round(6 * length * RATE)):
            t = i / RATE
            bright += coefficient * (dice.uniform(-1, 1) - bright)
            dark += coefficient * (bright - dark)
            shape = min(t / attack, 1) * math.exp(-t / length)
            on[(start + i) % count] += strength * shape * (dark + (bright - dark) * math.exp(-t * 800))

    for _ in range(56):
        start = dice.randrange(count)
        size = dice.uniform(0.7, 1.4)
        weight = dice.uniform(0.17, 1.0) ** 1.6
        brush(leaves, start, weight, 0.008 * size, dice.uniform(1570, 4060) / size)
        for _ in range(dice.randint(2, 6)):
            fall = round(dice.uniform(0.009, 0.085) * RATE)
            brush(grass, start + fall, weight * dice.uniform(0.16, 0.56), 0.005 * size, dice.uniform(1900, 5900))
        if dice.random() < 0.45:
            brush(soil, start + round(dice.uniform(0.13, 0.43) * RATE), weight, 0.022 * size, dice.uniform(820, 1700))

    return balance(leaves, 0.031), balance(grass, 0.018), balance(soil, 0.007)


def layers():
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
        grass = scatter(count, dice, 2100, 0.002, 0.012, 1900, 4950, 0.025)
        leaves = scatter(count, dice, 582, 0.003, 0.021, 630, 2420, 0.035)
        ground = scatter(count, dice, 230, 0.011, 0.035, 385, 1150, 0.018)
        fronds = scatter(count, dice, 52, 0.014, 0.073, 970, 3560, 0.019)
        through = scatter(count, dice, 142, 0.0017, 0.0084, 1050, 3270, 0.018)
        ahead = side * round(0.79 * RATE)
        sway = gust[ahead:] + gust[:ahead]
        far = [0.93 * woods[i] + deep[i] + distant[i] * (0.64 + 0.36 * g) + canopy[i] * flutter[i] * g for i, g in enumerate(sway)]
        foliage = [a + b * g for a, b, g in zip(leaves, fronds, sway)]
        blades = [a * g + b for a, b, g in zip(grass, through, sway)]
        close = shed(count, random.Random(317 + side))
        for layer, drops in zip((foliage, blades, ground), close):
            for i, drop in enumerate(drops):
                layer[i] += drop
        stereo.append([far, foliage, blades, ground])
    # Each ear hears both sides of the path. The far ear hears a softer drop a fraction of a millisecond later.
    for left, right in zip(stereo[0][1:], stereo[1][1:]):
        a, b = left[:], right[:]
        for i in range(count):
            left[i] = 0.90 * a[i] + 0.43 * b[i - 12]
            right[i] = 0.90 * b[i] + 0.43 * a[i - 12]
    return stereo


def balance_layers(stems):
    # With all four faders level, the layers add up to the forest as it sounded before they could move.
    # Share the soft limit between them, so even the transient of a large drop stays with its spray.
    stereo = []
    for side in stems:
        whole = [sum(frame) for frame in zip(*side)]
        gain = [0.85 * math.tanh(1.38 * value) / value if value else 0.85 * 1.38 for value in whole]
        for layer in side:
            for i, scale in enumerate(gain):
                layer[i] *= scale
        stereo.append(whole)
    # Choose one quiet cut for the encoder and keep the channels together.
    cut = min(range(8, RATE // 4), key=lambda i: sum(v * v for channel in stereo for v in channel[i - 8:i + 8]))
    return cut


def samples(stereo, cut):
    frames = list(zip(*stereo))
    pcm = array.array('h', (round(value * 32767) for pair in frames[cut:] + frames[:cut] for value in pair))
    if sys.byteorder == 'big':
        pcm.byteswap()
    return pcm.tobytes()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', nargs='?', type=Path, default=Path(__file__).resolve().parents[2] / 'game')
    parser.add_argument('--solos', type=Path, help='only write the four layers as WAV files to this folder')
    args = parser.parse_args()
    stems = layers()
    cut = balance_layers(stems)
    if args.solos:
        args.solos.mkdir(parents=True, exist_ok=True)
        for name, pair in zip(('trees', 'leaves', 'grass', 'ground'), zip(*stems)):
            with wave.open(str(args.solos / f'{name}.wav'), 'wb') as output:
                output.setparams((2, 2, RATE, 0, 'NONE', ''))
                output.writeframes(samples(pair, cut))
        return
    paint(args.game / 'pictures')
    for suffix, pair in zip(('', 'Leaves', 'Grass', 'Ground'), zip(*stems)):
        path = args.game / f'sounds/Sound_NovaRain{suffix}.ogg'
        subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '2', '-i', '-', '-c:a', 'libvorbis', '-q:a', '3',
                        '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:a', '+bitexact', str(path)],
                       input=samples(pair, cut), check=True)


if __name__ == '__main__':
    main()
