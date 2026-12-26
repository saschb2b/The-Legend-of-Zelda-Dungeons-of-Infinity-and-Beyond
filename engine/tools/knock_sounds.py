#!/usr/bin/env python3
"""
Makes what one hears when the sword taps a wall (game/scripts/NovaKnock.gml), for game/sounds: three times on solid stone, and three times on a
wall with a room behind it. They are worked out here from tones and noise and nothing else, so whoever changes a number runs this again and
listens.

knock_sounds.py [FOLDER]

It is the same blade on both. Stone throws it back at once, so the steel rings, bright and short. A thin wall gives way a little: the blow is
softer, the steel hardly rings, the wall itself sounds, and the air behind it answers for a moment. By that one knows it, so it lies between
250 and 800 Hz: the speakers of a handheld have nothing below, and the music has most there.
"""
import array
import math
import random
import subprocess
import sys
from pathlib import Path

from firework_sounds import RATE, high_pass, level, low_pass, noise, smooth

BLADE = 12.4  # Hz. The tones of a bar that is held at one end lie like the squares of the odd numbers


def tones(seconds, all_of_them):
    """Each is (Hz, how strong, after how many seconds two thirds of it are gone), and all of them begin with the same blow."""
    out = [0.0] * int(seconds * RATE)
    for hertz, strength, lasts in all_of_them:
        turn, less = 2 * math.pi * hertz / RATE, math.exp(-1 / (lasts * RATE))
        for i in range(min(int(8 * lasts * RATE), len(out))):
            out[i] += strength * math.sin(turn * i)
            strength *= less
    return out


def softness(hertz, touches):
    """How much of a tone a blow wakes that touches for so many seconds: the shorter, the more of the high ones."""
    way = hertz * touches
    return abs(math.cos(math.pi * way) / (1 - 4 * way * way)) if abs(way - 0.5) > 0.001 else math.pi / 4


def blade(seconds, dice, pitch, touches, lasts):
    """The hand that holds it takes the deepest of its tones away."""
    return tones(seconds, [(BLADE * pitch * odd * odd * dice.uniform(0.985, 1.015), softness(BLADE * odd * odd, touches) * dice.uniform(0.6, 1) * min(BLADE * odd * odd / 1800, 1),
                            lasts * math.sqrt(2000 / (BLADE * odd * odd))) for odd in range(9, 27, 2)])


def add(whole, sound, much, late=0.0):
    start = int(late * RATE)
    for i, value in enumerate(sound[:len(whole) - start]):
        whole[start + i] += value * much


def as_loud(sound, loud):
    """So loud that the loudest twentieth of a second of it has this strength on average. An ear hardly counts what lies below 500 Hz."""
    heard, long = high_pass(sound, 500), RATE // 20
    most = max(sum(value * value for value in heard[start:start + long]) for start in range(0, len(heard) - long, long // 4))
    much = loud / math.sqrt(most / long)
    if max(abs(value) for value in sound) * much > 1:
        sys.exit('It cannot be that loud')
    return [value * much for value in sound]


def end(sound, seconds):
    return [value * (1 - smooth(seconds * 0.6, seconds, i / RATE)) for i, value in enumerate(sound)]


def solid(seed, pitch, seconds=0.24):
    dice = random.Random(seed)
    grit = [value * math.exp(-i / RATE / 0.0016) for i, value in enumerate(high_pass(noise(0.02, dice), 1400))]
    blow = blade(0.16, dice, pitch, 0.00016, 0.018)
    add(blow, level(grit, 1), 0.9)
    add(blow, tones(0.05, [(690 * pitch, 1, 0.005)]), 0.5)
    whole = [0.0] * int(seconds * RATE)
    add(whole, blow, 1)
    add(whole, blow, 0.30, dice.uniform(0.013, 0.017))  # it jumps back once
    for far, much in ((0.024, 0.12), (0.037, 0.09), (0.058, 0.06), (0.083, 0.035)):  # the other walls of the room he stands in
        add(whole, low_pass(blow, 3600), much, far * dice.uniform(0.94, 1.06))
    return end(low_pass(whole, 9000), seconds)


def hollow(seed, pitch, seconds=0.62):
    dice = random.Random(seed)
    steel = low_pass(blade(0.1, dice, 0.74 * pitch, 0.00034, 0.006), 2600)
    wall = tones(0.4, [(288 * pitch, 1.0, 0.052), (437 * pitch, 0.85, 0.040), (631 * pitch, 0.55, 0.026), (902 * pitch, 0.30, 0.014)])
    blow = [0.0] * int(0.4 * RATE)
    add(blow, level(steel, 1), 0.42)
    add(blow, wall, 0.60)
    whole = [0.0] * int(seconds * RATE)
    add(whole, blow, 1)
    # The room behind it is small and empty. What comes back from its walls is lower each time, and soon it is one hum.
    for far, much in ((0.019, 0.42), (0.034, 0.36), (0.051, 0.30), (0.076, 0.24), (0.108, 0.17), (0.149, 0.11)):
        add(whole, low_pass(blow, 900 - 3000 * far), much, far * dice.uniform(0.95, 1.05))
    air = low_pass(high_pass(low_pass(noise(seconds, dice), 620 * pitch), 260), 700)
    add(whole, level([value * smooth(0.006, 0.040, i / RATE) * math.exp(-i / RATE / 0.115) for i, value in enumerate(air)], 1), 0.20)
    return end(high_pass(whole, 160), seconds)


STONE, THIN = 0.058, 0.066  # The music has more where the thin wall sounds
SOUNDS = {
    'Sound_NovaKnock1': lambda: as_loud(solid(3, 1.0), STONE),
    'Sound_NovaKnock2': lambda: as_loud(solid(8, 1.055), STONE),
    'Sound_NovaKnock3': lambda: as_loud(solid(21, 0.955), STONE),
    'Sound_NovaKnock_Hollow1': lambda: as_loud(hollow(5, 1.0), THIN),
    'Sound_NovaKnock_Hollow2': lambda: as_loud(hollow(13, 1.06), THIN),
    'Sound_NovaKnock_Hollow3': lambda: as_loud(hollow(34, 0.94), THIN),
}


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2] / 'game/sounds'
    for name, make in SOUNDS.items():
        sound = array.array('h', (round(max(min(value, 1), -1) * 32767) for value in make()))
        subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '1', '-i', '-', '-c:a', 'libvorbis', '-q:a', '3',
                        '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:a', '+bitexact', str(folder / f'{name}.ogg')], input=sound.tobytes(), check=True)
        print(folder / f'{name}.ogg', f'{len(sound) / RATE:.2f} s')


if __name__ == '__main__':
    main()
