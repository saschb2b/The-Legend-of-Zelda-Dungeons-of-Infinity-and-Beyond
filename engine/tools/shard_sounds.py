#!/usr/bin/env python3
"""
Makes what one hears when the pieces of a pot land (game/scripts/NovaShards.gml), for game/sounds: four times a small piece of fired clay on stone, and a whole pot that
rocks on its foot. They are worked out here from tones and noise and nothing else, so whoever changes a number runs this again and listens.

shard_sounds.py [FOLDER]

Such a piece is a small bent plate. Clay is no steel: it rings high, and after three hundredths of a second nearly all of that is gone, so it is a dry clink. Then it
rocks on its bend, and touches the floor once or twice more, softer each time and a little elsewhere.
"""
import array
import math
import random
import subprocess
import sys
from pathlib import Path

from firework_sounds import RATE, high_pass, level, low_pass, noise
from knock_sounds import add, as_loud, end, softness, tones

POT = ((1, 1.0), (1.71, 0.62), (2.54, 0.36), (3.62, 0.16))  # Its tones: how much higher than the deepest one, and how strong. The next ones are those of a piece.
PLATE = ((1, 1.0), (1.59, 0.85), (2.33, 0.70), (3.12, 0.45), (4.05, 0.30))  # its tones: how much higher than the deepest one, and how strong


def touch(dice, hertz, stone):
    """It touches the floor once, and each time in another place, so another one of its tones is the strongest."""
    blow = tones(0.09, [(hertz * far, much * dice.uniform(0.45, 1) * softness(hertz * far, 0.00009), 0.0145 * (2400 / (hertz * far)) ** 0.8) for far, much in PLATE])
    grit = [value * math.exp(-i / RATE / 0.0009) for i, value in enumerate(high_pass(noise(0.012, dice), 2200))]
    add(blow, level(grit, 1), 0.34)
    add(blow, tones(0.04, [(410 * dice.uniform(0.9, 1.1), 1, 0.0045), (760 * dice.uniform(0.9, 1.1), 0.7, 0.0035)]), stone)
    return blow


def clink(seed, hertz, stone, seconds=0.17):
    """`hertz` is the deepest tone of the piece, and `stone` how much of the floor one hears below it."""
    dice = random.Random(seed)
    whole = [0.0] * int(seconds * RATE)
    late = 0.0
    for much in (1, 0.34, 0.13):
        add(whole, touch(dice, hertz * dice.uniform(0.985, 1.015), stone), much, late)
        late += dice.uniform(0.026, 0.044) * (0.6 + 0.4 * much)
    room = low_pass(whole, 3000)
    for far, much in ((0.017, 0.10), (0.031, 0.07), (0.052, 0.04)):
        add(whole, room, much, far * dice.uniform(0.94, 1.06))
    return end(low_pass(whole, 9500), seconds)


def foot(seed, hertz, seconds=0.17):
    """A whole pot comes down on its foot. Its wall is closed all around, so it rings deeper than a piece of it, and it is no bell."""
    dice = random.Random(seed)
    blow = tones(0.15, [(hertz * far, much * dice.uniform(0.8, 1) * softness(hertz * far, 0.0002), 0.019 * (1100 / (hertz * far)) ** 0.7) for far, much in POT])
    grit = [value * math.exp(-i / RATE / 0.0011) for i, value in enumerate(high_pass(noise(0.012, dice), 1500))]
    add(blow, level(grit, 1), 0.20)
    add(blow, tones(0.05, [(330, 1, 0.006)]), 0.45)
    whole = [0.0] * int(seconds * RATE)
    add(whole, blow, 1)
    add(whole, blow, 0.26, dice.uniform(0.019, 0.023))
    room = low_pass(whole, 2600)
    for far, much in ((0.017, 0.10), (0.031, 0.07), (0.052, 0.04)):
        add(whole, room, much, far * dice.uniform(0.94, 1.06))
    return end(low_pass(whole, 7000), seconds)


LOUD = 0.030
SOUNDS = {
    'Sound_NovaShard1': lambda: as_loud(clink(4, 2150, 0.42), LOUD),
    'Sound_NovaShard2': lambda: as_loud(clink(9, 2480, 0.34), LOUD),
    'Sound_NovaShard3': lambda: as_loud(clink(17, 2890, 0.26), LOUD),
    'Sound_NovaShard4': lambda: as_loud(clink(26, 3400, 0.18), LOUD),
    'Sound_NovaPot': lambda: as_loud(foot(5, 1080), 0.8 * LOUD),
}


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2] / 'game/sounds'
    for name, make in SOUNDS.items():
        sound = array.array('h', (round(max(min(value, 1), -1) * 32767) for value in make()))
        subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '1', '-i', '-', '-c:a', 'libvorbis', '-q:a', '3',
                        '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:a', '+bitexact', str(folder / f'{name}.ogg')], input=sound.tobytes(), check=True)
        print(folder / f'{name}.ogg', f'{len(sound) / RATE:.2f} s, highest {max(abs(v) for v in sound) / 32767:.2f}')


if __name__ == '__main__':
    main()
