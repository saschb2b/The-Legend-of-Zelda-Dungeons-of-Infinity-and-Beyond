#!/usr/bin/env python3
"""
Makes what one hears at the pool table (game/scripts/NovaPool.gml), for game/sounds, from tones and noise alone: the tip of a cue on the white ball, two balls that meet, a cushion, a ball
that falls and rolls away below the table, the golden one, a ball or the foot of a cue that is put down, and a few notes for whoever has won.

pool_sounds.py [FOLDER]
"""
import array
import math
import random
import subprocess
import sys
from pathlib import Path

from firework_sounds import RATE, high_pass, level, low_pass, noise, smooth
from knock_sounds import add, as_loud, end, tones


def burst(seconds, dice, low, high, lasts):
    return level([value * math.exp(-i / RATE / lasts) for i, value in enumerate(high_pass(low_pass(noise(seconds, dice), high), low))], 1)


def in_the_pub(dry, seconds):
    """With what comes back from its boards and its walls"""
    whole, dull = [0.0] * int(seconds * RATE), low_pass(dry, 3200)
    add(whole, dry, 1)
    for late, much in ((0.0067, 0.42), (0.0113, 0.34), (0.0179, 0.27), (0.0263, 0.20), (0.0371, 0.14), (0.0523, 0.09)):
        add(whole, dull, much, late)
    return end(whole, seconds)


def pressed(sound, much):
    """Its highest points a little lower, so all of it can be louder"""
    most = max(abs(value) for value in sound)
    return [math.tanh(much * value / most) for value in sound]


def stroke(seconds=0.16):
    """Leather on stone, and the wood of the cue behind it."""
    dice = random.Random(4)
    whole = [0.0] * int(seconds * RATE)
    add(whole, burst(0.03, dice, 500, 3400, 0.0035), 0.5)
    add(whole, tones(0.12, [(420, 0.9, 0.012), (655, 0.8, 0.010), (1130, 0.6, 0.007), (1820, 0.35, 0.004)]), 1)
    return end(low_pass(whole, 5200), seconds)


def click(seconds=0.10):
    """Two balls of stone: over at once, high and dry, and the slate below them answers."""
    dice = random.Random(9)
    whole = [0.0] * int(seconds * RATE)
    add(whole, burst(0.006, dice, 2500, 9000, 0.0008), 0.45)
    add(whole, tones(0.06, [(2310, 1.0, 0.0050), (3460, 0.8, 0.0040), (5120, 0.55, 0.0028), (7300, 0.25, 0.0018), (1240, 0.35, 0.0070)]), 0.8)
    add(whole, tones(0.08, [(310, 0.22, 0.016)]), 1)
    return end(whole, seconds)


def cushion(seconds=0.20):
    """Rubber below cloth."""
    dice = random.Random(17)
    whole = [0.0] * int(seconds * RATE)
    add(whole, burst(0.09, dice, 160, 900, 0.018), 0.55)
    add(whole, tones(0.18, [(172, 1.0, 0.030), (263, 0.6, 0.022), (410, 0.25, 0.012)]), 0.9)
    return end([value * smooth(0, 0.002, i / RATE) for i, value in enumerate(whole)], seconds)


def rolling(seconds, dice, quick):
    """A ball on wood: it is never quite round, so it hums and gets slower."""
    grain, out, turn = low_pass(high_pass(noise(seconds, dice), 220), 1300), [], 0.0
    for i, value in enumerate(grain):
        part = i / len(grain)
        turn += 2 * math.pi * quick * (1 - 0.55 * part) / RATE
        out.append(value * (0.55 + 0.45 * math.sin(turn)) * smooth(0, 0.05, part) * (1 - smooth(0.55, 1, part)))
    return level(out, 1)


def pocket(seconds=0.72, gold=False):
    dice = random.Random(23)
    whole = [0.0] * int(seconds * RATE)
    add(whole, tones(0.2, [(196, 1.0, 0.030), (318, 0.8, 0.022), (540, 0.5, 0.012), (1180, 0.25, 0.005)]), 0.9)
    add(whole, burst(0.05, dice, 300, 2400, 0.007), 0.4)
    add(whole, tones(0.1, [(262, 1.0, 0.020), (505, 0.5, 0.010)]), 0.38, 0.085)
    add(whole, rolling(0.42, dice, 21), 0.30, 0.10)
    add(whole, tones(0.1, [(690, 1.0, 0.010), (1480, 0.7, 0.006), (2300, 0.4, 0.004)]), 0.42, 0.53)  # it comes to rest beside the others
    if not gold:
        return end(whole, seconds)
    longer = [0.0] * int(1.5 * RATE)
    add(longer, whole, 1)
    for late, hertz in ((0.10, 1318.5), (0.19, 1661.2), (0.28, 1975.5), (0.40, 2637.0)):
        add(longer, tones(1.0, [(hertz, 1.0, 0.24), (hertz * 2.76, 0.28, 0.09), (hertz * 5.4, 0.10, 0.03)]), 0.30, late)
    return end(longer, 1.5)


def put(seconds=0.12):
    dice = random.Random(31)
    whole = [0.0] * int(seconds * RATE)
    add(whole, burst(0.02, dice, 400, 2600, 0.003), 0.35)
    add(whole, tones(0.1, [(505, 1.0, 0.012), (830, 0.6, 0.008), (1510, 0.35, 0.004)]), 0.8)
    return end(whole, seconds)


def knock(seconds=0.22):
    """The foot of a cue on the boards of the pub."""
    dice = random.Random(47)
    whole = [0.0] * int(seconds * RATE)
    add(whole, burst(0.03, dice, 250, 1800, 0.005), 0.4)
    add(whole, tones(0.2, [(232, 1.0, 0.028), (371, 0.8, 0.020), (588, 0.45, 0.012), (960, 0.2, 0.006)]), 0.9)
    return end(whole, seconds)


def won(seconds=2.0):
    """Up to the high one, as on the strings of somebody who sits in the corner of the pub."""
    whole = [0.0] * int(seconds * RATE)
    for late, hertz, much in ((0.0, 392.0, 0.8), (0.11, 523.3, 0.8), (0.22, 659.3, 0.85), (0.33, 784.0, 0.9), (0.50, 659.3, 0.7), (0.61, 1046.5, 1.0), (0.61, 523.3, 0.5), (0.61, 784.0, 0.45)):
        add(whole, tones(1.3, [(hertz * k * (1 + 0.0004 * k * k), 1 / k ** 1.25, 0.42 / k ** 0.8) for k in range(1, 8)]), 0.4 * much, late)
    return end(low_pass(whole, 6500), seconds)


SOUNDS = {
    'Stroke': lambda: as_loud(pressed(in_the_pub(stroke(), 0.26), 1.6), 0.095), 'Click': lambda: as_loud(pressed(in_the_pub(click(), 0.22), 2.2), 0.090), 'Cushion': lambda: as_loud(cushion(), 0.038),
    'Pocket': lambda: as_loud(in_the_pub(pocket(), 0.80), 0.085),
    'Gold': lambda: as_loud(pocket(gold=True), 0.095), 'Put': lambda: as_loud(in_the_pub(put(), 0.20), 0.065), 'Knock': lambda: as_loud(in_the_pub(knock(), 0.28), 0.060),
    'Won': lambda: as_loud(won(), 0.095),
}


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2] / 'game/sounds'
    for name, make in SOUNDS.items():
        sound = array.array('h', (round(max(min(value, 1), -1) * 32767) for value in make()))
        path = folder / f'Sound_NovaPool_{name}.ogg'
        subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '1', '-i', '-', '-c:a', 'libvorbis', '-q:a', '3', '-map_metadata', '-1', '-fflags',
                        '+bitexact', '-flags:a', '+bitexact', str(path)], input=sound.tobytes(), check=True)
        print(path, f'{len(sound) / RATE:.2f} s')


if __name__ == '__main__':
    main()
