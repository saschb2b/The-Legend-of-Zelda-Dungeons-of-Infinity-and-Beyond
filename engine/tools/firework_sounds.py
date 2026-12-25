#!/usr/bin/env python3
"""
Makes what one hears of the fireworks at New Year: three far booms and a far crackle, for game/sounds. They are worked out here from noise and
nothing else, so whoever changes a number runs this again and listens.

firework_sounds.py [FOLDER]

They stand behind a forest, some hundred steps away. So no boom has a sharp beginning, all of it is dull, and it rolls on between the walls of the
castle. What makes it heard lies between 100 and 600 Hz, because the speakers of a handheld have nothing below that.
"""
import array
import math
import random
import subprocess
import sys
from pathlib import Path

RATE = 44100


def low_pass(sound, cut):
    """One pole. `cut` in Hz, or a function of the time."""
    out, last = [], 0.0
    for i, value in enumerate(sound):
        hertz = cut(i / RATE) if callable(cut) else cut
        last += (value - last) * (1 - math.exp(-2 * math.pi * hertz / RATE))
        out.append(last)
    return out


def high_pass(sound, cut):
    return [value - low for value, low in zip(sound, low_pass(sound, cut))]


def noise(seconds, dice):
    return [dice.uniform(-1, 1) for _ in range(int(seconds * RATE))]


def smooth(start, end, at):
    part = min(max((at - start) / (end - start), 0), 1)
    return part * part * (3 - 2 * part)


def level(sound, peak):
    most = max(abs(value) for value in sound)
    return [value * peak / most for value in sound]


def boom(seed, deep, dull, rolls, seconds=2.7):
    """`deep` is the tone of its body in Hz, `dull` up to where its noise goes, and `rolls` how long it goes on."""
    dice = random.Random(seed)
    body, turn = [], 0.0
    for i in range(int(seconds * RATE)):
        at = i / RATE
        turn += 2 * math.pi * deep * (1 + 1.3 * math.exp(-at / 0.045)) / RATE
        body.append(math.sin(turn) * smooth(0, 0.014, at) * math.exp(-at / 0.13))
    blow = low_pass(low_pass(noise(seconds, dice), lambda at: 90 + dull * math.exp(-at / 0.30)), lambda at: 160 + 1.4 * dull * math.exp(-at / 0.35))
    blow = level([value * smooth(0, 0.010, i / RATE) * math.exp(-i / RATE / 0.19) for i, value in enumerate(blow)], 1)
    first = [0.62 * a + 0.75 * b for a, b in zip(body, blow)]
    # It comes back from the walls, each time later, weaker and duller, and all of that runs into one roll.
    whole = first[:]
    for far, much in ((0.17, 0.40), (0.29, 0.30), (0.43, 0.26), (0.61, 0.20), (0.86, 0.15), (1.17, 0.10)):
        late = int((far + dice.uniform(-0.02, 0.02)) * RATE)
        for i, value in enumerate(low_pass(first, 420 - 220 * far)[:len(whole) - late]):
            whole[i + late] += value * much * 1.5
    roll = low_pass(low_pass(noise(seconds, dice), 260), 340)
    swell = low_pass([dice.random() for _ in range(len(roll))], 7)
    middle = sum(swell) / len(swell)
    roll = level([value * smooth(0.05, 0.35, i / RATE) * math.exp(-i / RATE / rolls) * max(1 + 9 * (swell[i] - middle), 0.1) for i, value in enumerate(roll)], 0.26)
    whole = high_pass([a + b for a, b in zip(whole, roll)], 45)
    return [value * (1 - smooth(seconds - 0.5, seconds, i / RATE)) for i, value in enumerate(whole)]


def crackle(seed, seconds=1.7):
    dice = random.Random(seed)
    whole = [0.0] * int(seconds * RATE)
    for _ in range(64):
        at = 0.05 + 0.95 * dice.betavariate(1.7, 2.3)
        loud, long, start = dice.uniform(0.25, 1) ** 1.5, dice.uniform(0.0012, 0.0035), int(at * RATE)
        for i in range(int(6 * long * RATE)):
            whole[start + i] += loud * dice.uniform(-1, 1) * math.exp(-i / RATE / long)
    dry = low_pass(high_pass(whole, 700), 2600)
    wet = dry[:]
    for far, much in ((0.031, 0.45), (0.053, 0.38), (0.087, 0.30), (0.139, 0.22), (0.211, 0.15), (0.317, 0.10)):
        late = int(far * RATE)
        for i, value in enumerate(low_pass(dry, 1500)[:len(wet) - late]):
            wet[i + late] += value * much
    return [value * (1 - smooth(seconds - 0.4, seconds, i / RATE)) for i, value in enumerate(wet)]


SOUNDS = {
    'Sound_NovaFirework1': lambda: level(boom(31, 92, 520, 0.95, 3.0), 0.92),
    'Sound_NovaFirework2': lambda: level(boom(47, 112, 430, 0.75), 0.80),
    'Sound_NovaFirework3': lambda: level(boom(83, 101, 330, 0.85), 0.72),
    'Sound_NovaFirework_Crackle': lambda: level(crackle(12), 0.60),
}


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2] / 'game/sounds'
    for name, make in SOUNDS.items():
        sound = array.array('h', (round(max(min(value, 1), -1) * 32767) for value in make()))
        subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '1', '-i', '-', '-c:a', 'libvorbis', '-q:a', '2',
                        '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:a', '+bitexact', str(folder / f'{name}.ogg')], input=sound.tobytes(), check=True)
        print(folder / f'{name}.ogg', f'{len(sound) / RATE:.1f} s')


if __name__ == '__main__':
    main()
