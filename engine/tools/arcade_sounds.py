#!/usr/bin/env python3
"""
Makes what one hears of the two attractions in the arcade's hall (game/scripts/NovaArcadeFair.gml), for game/sounds: the bell of the high striker,
the blow on its plate, the bars that its puck strikes on the way up, its landing and somebody who claps, and the tin box below the cucco that one
rides, with the spring that carries it. They are worked out here from tones and noise and nothing else, so whoever changes a number runs this again
and listens.

arcade_sounds.py [FOLDER]

The speakers of a handheld have nothing below 250 Hz. So the blow has its wood there, and the bell the tone that one remembers it by.
"""
import array
import math
import random
import subprocess
import sys
from pathlib import Path

from firework_sounds import RATE, high_pass, level, low_pass, noise, smooth
from knock_sounds import add, end, tones


def room(sound, much, longer=0.0):
    """What the walls of the hall and all that stands in it give back: soft, and soon one murmur."""
    whole = sound + [0.0] * int(longer * RATE)
    for far, part in ((0.023, 0.50), (0.037, 0.42), (0.053, 0.36), (0.071, 0.30), (0.097, 0.24), (0.131, 0.18), (0.173, 0.12)):
        add(whole, low_pass(sound, 3400 - 9000 * far), much * part, far)
    return whole


def bell(seconds=3.2):
    """A bowl of brass as wide as a hand is long. The tones of a bell are no multiples of each other. Each of them is two that lie close together, since no
    bowl is quite round, and that is why it swells and sinks."""
    strike = 1046.5
    all_of_them = []
    for times, strength, lasts in ((0.5, 0.20, 0.95), (1, 1.0, 0.72), (1.19, 0.42, 0.50), (1.51, 0.30, 0.42), (2.0, 0.62, 0.38), (2.74, 0.34, 0.22), (3.0, 0.22, 0.17), (3.76, 0.24, 0.12),
                                   (4.07, 0.16, 0.10), (5.33, 0.16, 0.055), (6.9, 0.12, 0.032), (8.2, 0.08, 0.02)):
        for beat, part in ((1.0, 0.62), (1.0 + 1.7 / (strike * times), 0.38)):
            all_of_them.append((strike * times * beat, strength * part, lasts))
    dice = random.Random(5)
    whole = tones(seconds, all_of_them)
    clapper = [value * math.exp(-i / RATE / 0.0011) for i, value in enumerate(high_pass(noise(0.02, dice), 2200))]
    add(whole, level(clapper, 1), 0.55)
    return end(room(whole, 0.30), seconds)


def blow(seconds=0.55):
    """A blade on leather over wood, below which a lever throws up the puck: first the wood, then the iron of the lever."""
    dice = random.Random(9)
    wood = tones(0.4, [(196, 0.8, 0.050), (294, 1.0, 0.042), (418, 0.70, 0.030), (655, 0.42, 0.017), (980, 0.20, 0.008)])
    skin = [value * math.exp(-i / RATE / 0.012) for i, value in enumerate(low_pass(high_pass(noise(0.09, dice), 260), 1900))]
    iron = tones(0.4, [(1290, 0.30, 0.060), (2140, 0.24, 0.045), (3470, 0.14, 0.026)])
    whole = [0.0] * int(seconds * RATE)
    add(whole, wood, 0.75)
    add(whole, level(skin, 1), 0.85)
    add(whole, iron, 0.45, 0.018)
    return end(room(whole, 0.22), seconds)


def tick(seconds=0.09):
    """The light goes one bulb further. One hears it often, so it is short and soft."""
    dice = random.Random(2)
    whole = tones(seconds, [(1180, 1.0, 0.011), (2790, 0.35, 0.006), (4650, 0.14, 0.003)])
    add(whole, level([value * math.exp(-i / RATE / 0.0012) for i, value in enumerate(high_pass(noise(0.01, dice), 1800))], 1), 0.22)
    return end(whole, seconds)


def note(seconds=0.8):
    """A small bar of brass beside each of the four pictures, which the puck strikes as it passes. This is the C below the tone of the bell, and the game
    plays it as G, C, E and G, so everybody hears what has to come next. The tones of a bar that lies free are 2.76 and 5.4 times as high as its first."""
    lowest, dice = 523.25, random.Random(4)
    bar = tones(seconds, [(lowest, 1.0, 0.17), (lowest * 1.0035, 0.32, 0.17), (lowest * 2.0, 0.16, 0.10), (lowest * 2.76, 0.34, 0.055), (lowest * 5.4, 0.16, 0.018)])
    add(bar, level([value * math.exp(-i / RATE / 0.0009) for i, value in enumerate(high_pass(noise(0.01, dice), 2000))], 1), 0.16)
    return end(room(bar, 0.24), seconds)


def landing(seconds=0.34):
    """It is back on its spring, and jumps once more."""
    dice = random.Random(6)
    once = tones(0.2, [(262, 0.8, 0.030), (523, 1.0, 0.022), (811, 0.55, 0.014), (1730, 0.22, 0.018)])
    add(once, level([value * math.exp(-i / RATE / 0.004) for i, value in enumerate(low_pass(noise(0.03, dice), 2400))], 1), 0.5)
    whole = [0.0] * int(seconds * RATE)
    add(whole, once, 1)
    add(whole, once, 0.38, 0.105)
    add(whole, once, 0.14, 0.165)
    return end(room(whole, 0.18), seconds)


def clap(seconds=0.16):
    """Two hollow hands. The air between them has the tone."""
    dice = random.Random(17)
    air = low_pass(high_pass(noise(0.08, dice), 700), 3000)
    whole = [value * smooth(0, 0.0006, i / RATE) * math.exp(-i / RATE / 0.0075) for i, value in enumerate(air)] + [0.0] * int((seconds - 0.08) * RATE)
    whole = level(whole, 1)
    add(whole, tones(0.06, [(1080, 1, 0.006), (1690, 0.6, 0.004)]), 0.5)
    return end(room(whole, 0.45, 0.12), seconds + 0.12)


def creak(seconds=0.42):
    """The spring in the foot of brass gives way under a rider: a dry squeak that goes up and down again, and the works that turn below it."""
    dice = random.Random(11)
    out, turn = [], 0.0
    for i in range(int(seconds * RATE)):
        at = i / RATE
        part = at / seconds
        turn += 2 * math.pi * (610 + 190 * math.sin(math.pi * part) + 26 * math.sin(2 * math.pi * 31 * at)) / RATE
        stick = 0.5 + 0.5 * math.copysign(abs(math.sin(2 * math.pi * 29 * at)) ** 0.4, math.sin(2 * math.pi * 29 * at))
        out.append((math.sin(turn) + 0.45 * math.sin(2 * turn) + 0.25 * math.sin(3.02 * turn)) * stick * math.sin(math.pi * part) ** 1.4)
    works = level([value * (0.55 + 0.45 * math.sin(2 * math.pi * 24 * i / RATE)) * math.sin(math.pi * i / RATE / seconds) for i, value in enumerate(low_pass(high_pass(noise(seconds, dice), 300), 900))], 1)
    whole = low_pass(level(out, 1), 2600)
    add(whole, works, 0.50)
    return end(whole, seconds)


# --- The tin box -----------------------------------------------------------------------------------------------------

# "Cucco Hop", which the stage of the hall plays (NovaArcadeSound.gml), here as a dance in six eighths: ten bars of a second each, for as long as the ride
# goes on. The numbers are half tones over the lowest C of its comb, '-' lets the last one ring, and 'x' is where the cucco clucks
SONG = ['0 - 0 4 - 7', '9 - 7 4 - 2', '0 - 0 4 - 7', '12 - 7 x x -', '5 - 5 9 - 12', '7 - 4 2 - 4', '5 4 2 0 - 2', '4 - 7 12 - -', '7 - 9 11 - 7', '12 - - x x 12']
# What the left hand would play: a deep one for the first half of the bar and a higher one for the second
BELOW = [(0, 7), (5, 7), (0, 7), (0, -5), (5, 9), (0, 7), (-3, -5), (0, 7), (-5, -1), (0, 0)]
EIGHTH = 1 / 6
LOWEST = 523.25


def tooth(half_tone, loud, dice):
    """One tooth of its comb: a bar that is held at one end, plucked by a pin. Its second tone is more than six times as high as the first, and gone at once."""
    hertz = LOWEST * 2 ** (half_tone / 12) * dice.uniform(0.9985, 1.0015)
    lasts = 0.30 * (LOWEST / hertz) ** 0.5
    sound = tones(1.1, [(hertz, loud, lasts), (hertz * 1.004, 0.25 * loud, lasts), (hertz * 2.0, 0.10 * loud, 0.4 * lasts), (hertz * 6.27, 0.16 * loud, 0.030)])
    pin = [value * math.exp(-i / RATE / 0.0009) for i, value in enumerate(high_pass(noise(0.008, dice), 2500))]
    add(sound, level(pin, 1), 0.10 * loud)
    return sound


def cluck(dice, pitch=1.0):
    """What the works can do of it: a reed that begins high and falls."""
    out, turn, seconds = [], 0.0, 0.085
    for i in range(int(seconds * RATE)):
        part = i / RATE / seconds
        turn += 2 * math.pi * pitch * (1150 - 520 * part ** 0.6) / RATE
        out.append((math.sin(turn) + 0.6 * math.sin(2 * turn) + 0.4 * math.sin(3 * turn)) * math.sin(math.pi * min(part * 1.6, 1)) ** 0.7 * (1 - part) ** 0.6 + 0.04 * dice.uniform(-1, 1))
    return level(out, 1)


def song():
    dice = random.Random(23)
    whole = [0.0] * int((len(SONG) * 6 * EIGHTH + 1.2) * RATE)
    for bar, notes in enumerate(SONG):
        for eighth, note in enumerate(notes.split()):
            late = (bar * 6 + eighth + (0.06 if eighth % 3 == 2 else 0)) * EIGHTH + dice.uniform(0, 0.004)
            if note == 'x':
                add(whole, cluck(dice, 1.0 if eighth % 2 else 1.12), 0.42, late)
            elif note != '-':
                add(whole, tooth(int(note) + 12, 0.80 if eighth % 3 == 0 else 0.62, dice), 1, late)
        for half, note in enumerate(BELOW[bar]):
            add(whole, tooth(note, 0.42, dice), 1, (bar * 6 + 3 * half) * EIGHTH + 0.003)
    # The box is of thin tin and as large as two fists. It rings along and lets nothing deep out
    tin = low_pass(high_pass(whole, 420), 5200)
    boxed = tin[:]
    for hertz, much in ((870, 0.20), (1480, 0.14), (2360, 0.10)):
        less, turn = math.exp(-math.pi * 60 / RATE), 2 * math.cos(2 * math.pi * hertz / RATE)
        one = two = 0.0
        for i, value in enumerate(tin):
            one, two = value * 0.02 + less * turn * one - less * less * two, one
            boxed[i] += much * one
    long = len(boxed) / RATE
    return [value * (1 - smooth(long - 0.6, long, i / RATE)) for i, value in enumerate(boxed)]


SOUNDS = {
    'Sound_NovaFair_Bell': lambda: level(bell(), 0.80),
    'Sound_NovaFair_Blow': lambda: level(blow(), 0.85),
    'Sound_NovaFair_Tick': lambda: level(tick(), 0.55),
    'Sound_NovaFair_Note': lambda: level(note(), 0.62),
    'Sound_NovaFair_Landing': lambda: level(landing(), 0.60),
    'Sound_NovaFair_Clap': lambda: level(clap(), 0.60),
    'Sound_NovaFair_Creak': lambda: level(creak(), 0.40),
    'Sound_NovaFair_Song': lambda: level(song(), 0.62),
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
