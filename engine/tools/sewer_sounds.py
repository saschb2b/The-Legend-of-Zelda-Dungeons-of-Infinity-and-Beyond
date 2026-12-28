#!/usr/bin/env python3
"""
Makes what one hears when the storm's water comes down into the sewers, for game/sounds. It is worked out here from noise and nothing else, so whoever changes a
number runs this again and listens.

sewer_sounds.py [FOLDER]

It is one sound for all of a surge, as long as that is (engine/view/storm_drain.h): first something growls in the pipes, and its tone rises while they fill up. Then it
comes out of all of them at once under the vault, and in the end the last of it gurgles away. The speakers of a handheld have nothing below 100 Hz, so what makes it large lies over that.
"""
import array
import math
import random
import subprocess
import sys
from pathlib import Path

from firework_sounds import RATE, high_pass, level, low_pass, noise, smooth

GROWLS, SWELLS, STAYS, CALMS, ENDS = 0.5, 0.83, 4.17, 2.83, 1.2  # seconds. After the first the water comes, and then it is as in StormDrain


def resonant(sound, tone, width):
    """What a pipe of that tone makes of it. `tone` in Hz, a function of the time, and `width` of its band."""
    out, one, two = [], 0.0, 0.0
    damp = math.exp(-math.pi * width / RATE)
    turn = 0.0
    for i, value in enumerate(sound):
        if i % 32 == 0:
            turn = 2 * damp * math.cos(2 * math.pi * tone(i / RATE) / RATE)
        now = value + turn * one - damp * damp * two
        one, two = now, one
        out.append(now)
    return out


def wander(count, hertz, dice, least, most):
    """A number that wanders between these two, so many times in a second."""
    points = [dice.random() for _ in range(int(count / RATE * hertz) + 3)]
    out = []
    for i in range(count):
        at = i * hertz / RATE
        whole = int(at)
        part = smooth(0, 1, at - whole)
        out.append(least + (most - least) * (points[whole] * (1 - part) + points[whole + 1] * part))
    return out


def under_a_vault(sound, dice):
    """It comes back from the stones, each time duller, and the later the closer together."""
    whole = sound[:]
    for late, much, dull in ((0.031, 0.42, 1500), (0.052, 0.38, 1200), (0.083, 0.33, 950), (0.127, 0.29, 760), (0.186, 0.24, 600), (0.271, 0.19, 480), (0.393, 0.14, 380), (0.557, 0.10, 300)):
        steps = int(late * (1 + dice.uniform(-0.04, 0.04)) * RATE)
        for i, value in enumerate(low_pass(sound, dull)[:len(whole) - steps]):
            whole[i + steps] += value * much
    return whole


def surge(seed):
    dice = random.Random(seed)
    seconds = GROWLS + SWELLS + STAYS + CALMS + ENDS
    count = int(seconds * RATE)
    comes, goes = GROWLS + SWELLS, GROWLS + SWELLS + STAYS

    def much(at):
        return smooth(GROWLS, comes, at) * (1 - smooth(goes, goes + CALMS, at))

    # The pipes, while they fill up and while they empty
    fills = [value * smooth(0, 0.45, i / RATE) * (1 - 0.75 * smooth(comes - 0.2, comes + 0.6, i / RATE)) * (1 - smooth(goes, goes + CALMS, i / RATE)) for i, value in enumerate(low_pass(noise(seconds, dice), 900))]
    growl = [0.0] * count
    for tone, rises, width, loud in ((118, 1.75, 16, 1.0), (171, 1.62, 22, 0.8), (263, 1.5, 34, 0.55)):
        sung = resonant(fills, lambda at, tone=tone, rises=rises: tone * (1 + (rises - 1) * smooth(0.0, comes + 0.2, at) - 0.25 * smooth(goes, goes + CALMS, at)), width)
        for i, value in enumerate(level(sung, loud)):
            growl[i] += value
    # What comes out of them: a broad rush that is never quite even
    rush = low_pass(low_pass(noise(seconds, dice), lambda at: 260 + 1150 * much(at)), lambda at: 420 + 1500 * much(at))
    slow, quick = wander(count, 2.3, dice, 0.72, 1.12), wander(count, 9.0, dice, 0.74, 1.16)
    rush = level([value * much(i / RATE) ** 1.2 * slow[i] * quick[i] for i, value in enumerate(rush)], 1)
    # and the foam where it lands, bright and thin
    foam = high_pass(low_pass(noise(seconds, dice), 4300), 1500)
    spray = wander(count, 17.0, dice, 0.55, 1.2)
    foam = level([value * much(i / RATE) ** 1.6 * spray[i] for i, value in enumerate(foam)], 1)
    whole = [0.34 * a + 0.92 * b + 0.15 * c for a, b, c in zip(level(growl, 1), rush, foam)]
    # The last of it: a few bubbles in a pipe
    for at, tone, loud in ((goes + 1.9, 205, 0.14), (goes + 2.25, 262, 0.10), (goes + 2.52, 228, 0.12), (goes + 3.05, 290, 0.08), (goes + 3.31, 247, 0.07)):
        start, turn = int(at * RATE), 0.0
        for i in range(int(0.16 * RATE)):
            now = i / RATE
            turn += 2 * math.pi * tone * (1 + 0.9 * now / 0.16) / RATE
            whole[start + i] += loud * math.sin(turn) * smooth(0, 0.012, now) * math.exp(-now / 0.040)
    whole = high_pass(under_a_vault(whole, dice), 55)
    return [math.tanh(1.1 * value) * smooth(0, 0.05, i / RATE) * (1 - smooth(seconds - 0.7, seconds, i / RATE)) for i, value in enumerate(level(whole, 1))]


SOUNDS = {'Sound_NovaStormDrain': lambda: level(surge(59), 0.80)}


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2] / 'game/sounds'
    for name, make in SOUNDS.items():
        sound = array.array('h', (round(max(min(value, 1), -1) * 32767) for value in make()))
        subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '1', '-i', '-', '-c:a', 'libvorbis', '-q:a', '2',
                        '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:a', '+bitexact', str(folder / f'{name}.ogg')], input=sound.tobytes(), check=True)
        print(folder / f'{name}.ogg', f'{len(sound) / RATE:.1f} s')


if __name__ == '__main__':
    main()
