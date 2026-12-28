#!/usr/bin/env python3
"""
Makes what one hears through a wall or at the threshold of a door (game/scripts/NovaListen.gml, NovaDraught.gml), for game/sounds: water that runs in the next
room, a few notes over it, drops that fall into a pond, somebody's party, the three great enemies while they sleep, whoever goes past behind a door, on boots, on
paws or on none, and gold that glitters. They are worked out here from tones and noise and nothing else, so whoever changes a number runs this again and listens.

draught_sounds.py [FOLDER [NAME…]]

All of it is meant to be missed. It lies far below the music and has its place where the songs of the floors leave some room: they are full up to 1500 Hz and
have little from there on. The speakers of a handheld have nothing below 250 Hz, so what is deep has some of its body above that. The first four go round: what
still rings at their end is in their beginning.
"""
import array
import math
import random
import subprocess
import sys
from pathlib import Path

from firework_sounds import RATE, high_pass, low_pass, noise, smooth

# G, A, C and D go with the songs of all floors, in major and in minor. Where one is half a tone lower, the script plays the notes lower, too.
C6, D6, G6, A6, C7, D7 = 1046.5, 1174.7, 1568.0, 1760.0, 2093.0, 2349.3


def empty(seconds):
    return [0.0] * int(seconds * RATE)


def add(whole, sound, much, at=0.0):
    """From this second on. What goes on beyond the end begins again at the start."""
    start, long = int(at * RATE), len(whole)
    for i, value in enumerate(sound):
        whole[(start + i) % long] += value * much


def around(sound, change):
    """The same for a filter: it has gone round once before."""
    return change(sound + sound)[len(sound):]


def echo(sound, ways, duller, goes_round=True):
    """What comes back from the walls of a room: each time later, weaker and duller. `ways` are the seconds and how much of it."""
    whole = sound[:]
    for far, much in ways:
        cut = duller / (1 + 4 * far)
        back = around(sound, lambda all_of_it: low_pass(all_of_it, cut)) if goes_round else low_pass(sound, cut)
        if goes_round:
            add(whole, back, much, far)
        else:
            late = int(far * RATE)
            for i, value in enumerate(back[:len(whole) - late]):
                whole[late + i] += value * much
    return whole


def as_loud(sound, loud, above=500):
    """So loud that what lies above so many Hz has this strength in the loudest tenth of a second. An ear hardly counts what is deeper."""
    heard, long = high_pass(sound, above), RATE // 10
    most = max(sum(value * value for value in heard[start:start + long]) for start in range(0, len(heard) - long, long // 2))
    much = loud / math.sqrt(most / long)
    if max(abs(value) for value in sound) * much > 1:
        sys.exit('It cannot be that loud')
    return [value * much for value in sound]


def wander(seconds, dice, hertz):
    """A number that goes slowly to and fro around 1, and goes round."""
    turns = [(round(hertz * seconds * dice.uniform(0.3, 1.6)) or 1, dice.uniform(0, 6.283), dice.uniform(0.4, 1)) for _ in range(5)]
    total = sum(much for _, _, much in turns)
    return [1 + sum(much * math.sin(2 * math.pi * times * i / (seconds * RATE) + turn) for times, turn, much in turns) / total for i in range(int(seconds * RATE))]


# --- Water -----------------------------------------------------------------------------------------------------------

def bubble(hertz, lasts, rises):
    """Water sounds because of the air in it. A bubble that comes up rings, and gets higher while it does."""
    out, turn = [], 0.0
    for i in range(int(6 * lasts * RATE)):
        at = i / RATE
        turn += 2 * math.pi * hertz * (1 + rises * at / lasts) / RATE
        out.append(math.sin(turn) * math.exp(-at / lasts) * smooth(0, 0.0015, at))
    return out


def running(seed, seconds=11.0):
    """A thin stream that falls into a basin. Behind stone its highest is gone."""
    dice = random.Random(seed)
    whole = empty(seconds)
    for _ in range(int(46 * seconds)):
        hertz = 620 * (3300 / 620) ** dice.random()
        add(whole, bubble(hertz, dice.uniform(7, 15) / hertz, dice.uniform(0.02, 0.10)), dice.random() ** 2.6 * (900 / hertz) ** 0.4, dice.uniform(0, seconds))
    for _ in range(int(2.6 * seconds)):  # and now and then a larger one
        hertz = dice.uniform(330, 560)
        add(whole, bubble(hertz, 0.024, 0.13), dice.uniform(0.35, 0.8), dice.uniform(0, seconds))
    spray = around(noise(seconds, dice), lambda sound: low_pass(low_pass(high_pass(high_pass(sound, 1300), 900), 2700), 3000))
    swells = wander(seconds, dice, 0.5)
    whole = [value + 0.34 * mist * (0.45 + 0.55 * swell) for value, mist, swell in zip(whole, spray, swells)]
    whole = echo(whole, ((0.023, 0.34), (0.041, 0.28), (0.067, 0.21), (0.103, 0.14)), 2600)
    return around(whole, lambda sound: high_pass(low_pass(sound, 3000), 260))


def drops(seed, seconds=19.0):
    """A pond that lies still. A drop falls into it now and then, and a high room answers."""
    dice = random.Random(seed)
    whole = empty(seconds)
    for at, hertz, much in ((0.9, 610, 1), (4.7, 540, 0.8), (6.1, 760, 0.5), (10.2, 585, 0.95), (13.0, 690, 0.6), (15.8, 520, 0.85)):
        tick = [value * math.exp(-i / RATE / 0.0012) for i, value in enumerate(high_pass(noise(0.01, dice), 1800))]
        add(whole, tick, 0.13 * much, at)
        add(whole, bubble(hertz, 0.036, 0.62), much, at + 0.022)
        add(whole, bubble(hertz * 1.92, 0.015, 0.35), 0.35 * much, at + 0.020)
    whole = echo(whole, ((0.071, 0.44), (0.133, 0.38), (0.197, 0.33), (0.289, 0.27), (0.419, 0.21), (0.571, 0.15), (0.797, 0.10), (1.09, 0.06)), 2500)
    return around(whole, lambda sound: high_pass(low_pass(sound, 3200), 280))


# --- Music in the next room ------------------------------------------------------------------------------------------

def party(seed, beats=16, pace=0.52):
    """Of loud music a wall lets through what is deep: a drum, a bass that jumps about, and hardly anything of who claps to it."""
    dice = random.Random(seed)
    whole = empty(beats * pace)
    for beat in range(beats):
        drum, turn = [], 0.0
        for i in range(int(0.22 * RATE)):
            at = i / RATE
            turn += 2 * math.pi * (62 + 150 * math.exp(-at / 0.018)) / RATE
            drum.append((math.sin(turn) + 0.5 * math.sin(2 * turn) + 0.33 * math.sin(4 * turn)) * math.exp(-at / 0.06) * smooth(0, 0.002, at))
        add(whole, drum, 1, beat * pace)
        if beat % 2:
            clap = [value * math.exp(-i / RATE / 0.035) for i, value in enumerate(low_pass(high_pass(noise(0.18, dice), 700), 1300))]
            add(whole, clap, 0.55, beat * pace + 0.004)
    for half, hertz in ((0, 98), (3, 98), (4, 117), (6, 98), (7, 87), (10, 98), (11, 131), (12, 117), (14, 98), (15, 73),
                        (16, 98), (19, 98), (20, 117), (22, 147), (23, 131), (26, 117), (27, 98), (28, 87), (30, 73), (31, 87)):
        string = [sum(much * math.sin(2 * math.pi * hertz * times * i / RATE) for times, much in ((1, 1), (2, 0.6), (3, 0.45), (4, 0.3))) * math.exp(-i / RATE / 0.13) * smooth(0, 0.006, i / RATE)
                  for i in range(int(0.40 * RATE))]
        add(whole, string, 0.5, half * pace / 2)
    whole = around(whole, lambda sound: low_pass(low_pass(sound, 420), 700))
    return around(echo(whole, ((0.031, 0.35), (0.057, 0.28), (0.089, 0.2)), 600), lambda sound: high_pass(sound, 70))


# --- Notes -----------------------------------------------------------------------------------------------------------

def glass(hertz, lasts):
    out = empty(5 * lasts)
    for times, much, part in ((1, 1, 1), (1.0021, 0.45, 0.9), (2.002, 0.20, 0.45), (3.93, 0.06, 0.18)):
        turn, less = 2 * math.pi * hertz * times / RATE, math.exp(-1 / (lasts * part * RATE))
        strength = much
        for i in range(len(out)):
            out[i] += strength * math.sin(turn * i)
            strength *= less
    return [value * smooth(0, 0.011, i / RATE) for i, value in enumerate(out)]


def notes(seconds=23.0):
    """No tune: two or three of them, and then for a long time none."""
    whole = empty(seconds)
    for at, hertz, much in ((1.1, D6, 0.8), (1.62, G6, 1), (2.31, A6, 0.6),
                            (7.9, C7, 0.5), (8.38, A6, 0.8),
                            (13.2, G6, 0.7), (13.74, D7, 0.55), (14.35, A6, 0.8), (15.2, D6, 0.6),
                            (19.8, C6, 0.6), (20.45, G6, 0.75)):
        add(whole, glass(hertz, 0.62), much, at)
    whole = echo(whole, ((0.113, 0.36), (0.191, 0.33), (0.307, 0.28), (0.463, 0.22), (0.691, 0.16), (0.977, 0.11), (1.37, 0.07)), 3400)
    return around(whole, lambda sound: high_pass(low_pass(sound, 3600), 400))


# --- Who sleeps behind the door --------------------------------------------------------------------------------------

def reson(sound, hertz, wide):
    """What a hollow of this tone lets through."""
    pull = math.exp(-math.pi * wide / RATE)
    a, b = 2 * pull * math.cos(2 * math.pi * hertz / RATE), -pull * pull
    out, last, before = [], 0.0, 0.0
    for value in sound:
        last, before = value * (1 - pull) + a * last + b * before, last
        out.append(last)
    return out


def end(sound, seconds):
    return [value * smooth(0, 0.02, i / RATE) * (1 - smooth(seconds - 0.35, seconds, i / RATE)) for i, value in enumerate(sound)]


def breath(seed, seconds=4.9):
    """The great worm: air goes in with a rattle, stays for a moment, and comes out deep and long."""
    dice = random.Random(seed)
    air, throat, turn = noise(seconds, dice), [], 0.0
    for i in range(len(air)):
        at = i / RATE
        turn += (31 - 7 * smooth(2.0, 4.6, at)) * (1 + 0.10 * math.sin(at * 9.1)) / RATE
        throat.append(1.0 if turn >= 1 else 0.0)
        turn %= 1
    goes_in = [value * smooth(0.05, 0.9, i / RATE) * (1 - smooth(1.25, 1.72, i / RATE)) for i, value in enumerate(air)]
    goes_out = [value * smooth(2.0, 2.5, i / RATE) * (1 - smooth(2.9, 4.7, i / RATE)) for i, value in enumerate(air)]
    snores = [value * smooth(2.02, 2.4, i / RATE) * (1 - smooth(2.7, 4.3, i / RATE)) for i, value in enumerate(throat)]
    whole = [0.55 * a + 0.32 * b for a, b in zip(reson(goes_in, 610, 150), reson(goes_in, 1080, 260))]
    whole = [value + 0.9 * a + 0.35 * b for value, a, b in zip(whole, reson(goes_out, 330, 120), reson(goes_out, 690, 220))]
    whole = [value + 9.0 * a + 4.5 * b for value, a, b in zip(whole, reson(snores, 290, 70), reson(snores, 560, 120))]
    return end(high_pass(echo(whole, ((0.057, 0.4), (0.109, 0.33), (0.181, 0.26), (0.307, 0.18), (0.467, 0.11)), 1500, False), 90), seconds)


def sand(seed, seconds=4.6):
    """Three worms under a floor of sand: something long turns over, and what lay on it runs down."""
    dice = random.Random(seed)
    swell = [(smooth(0.1, 0.9, at) * (1 - smooth(1.1, 1.9, at)) + 0.8 * smooth(1.6, 2.5, at) * (1 - smooth(2.7, 3.9, at))) for at in (i / RATE for i in range(int(seconds * RATE)))]
    shakes = low_pass([dice.random() for _ in range(len(swell))], 22)
    middle = sum(shakes) / len(shakes)
    rolls = [value * much * max(1 + 13 * (shake - middle), 0) for value, much, shake in zip(noise(seconds, dice), swell, shakes)]
    deep = low_pass(high_pass(low_pass(rolls, 210), 45), 330)
    grains = [0.0] * len(swell)
    for _ in range(1500):
        start = dice.randrange(len(swell) - 800)
        much = swell[max(start - RATE // 4, 0)] ** 1.5 * dice.random() ** 2
        if much > 0.01:
            for i in range(260):
                grains[start + i] += much * dice.uniform(-1, 1) * math.exp(-i / 55)
    run = low_pass(low_pass(high_pass(grains, 1300), 2400), 3000)
    whole = [9 * a + 1.5 * b for a, b in zip(deep, run)]
    return end(echo(whole, ((0.049, 0.4), (0.093, 0.32), (0.163, 0.24), (0.281, 0.16)), 1700, False), seconds)


def stone(seed, seconds=3.3):
    """Six knights of stone. One of them stands on the other foot."""
    dice = random.Random(seed)
    scrapes, at = empty(seconds), 0.06
    while at < 1.45:
        scrapes[int(at * RATE)] += dice.uniform(0.3, 1) * smooth(0.05, 0.35, at) * (1 - smooth(1.15, 1.47, at))
        at += dice.uniform(0.012, 0.034)
    rubs = [value * 0.02 * smooth(0.05, 0.5, i / RATE) * (1 - smooth(1.0, 1.45, i / RATE)) for i, value in enumerate(noise(seconds, dice))]
    whole = empty(seconds)
    for hertz, wide, much in ((263, 38, 1.0), (401, 50, 0.8), (655, 80, 0.55), (1130, 150, 0.32)):
        for i, value in enumerate(reson([a + b for a, b in zip(scrapes, rubs)], hertz, wide)):
            whole[i] += value * much * 22
    for hertz, much, lasts in ((88, 1.0, 0.13), (171, 0.7, 0.09), (287, 0.55, 0.055), (468, 0.28, 0.03)):  # and there it stands
        start = int(1.62 * RATE)
        for i in range(int(6 * lasts * RATE)):
            whole[start + i] += much * 0.8 * math.sin(2 * math.pi * hertz * i / RATE) * math.exp(-i / RATE / lasts) * smooth(0, 0.004, i / RATE)
    return end(high_pass(echo(whole, ((0.061, 0.42), (0.107, 0.35), (0.173, 0.28), (0.271, 0.2), (0.421, 0.13), (0.613, 0.08)), 1400, False), 60), seconds)


# --- Behind a shut door ----------------------------------------------------------------------------------------------

def through_wood(sound):
    """A door is thinner than a wall, but what is high stays behind it as well."""
    for _ in range(3):
        sound = low_pass(sound, 2600)
    return sound


def step(seed, seconds=0.42):
    """A boot comes down on stone, heel first, and drags a little."""
    dice = random.Random(seed)
    whole = empty(seconds)
    for at, much in ((0.0, 0.7), (0.055, 1)):
        for hertz, part, lasts in ((96, 1, 0.045), (187, 0.75, 0.032), (322, 0.6, 0.022), (540, 0.3, 0.012)):
            add(whole, [math.sin(2 * math.pi * hertz * i / RATE) * math.exp(-i / RATE / lasts) * smooth(0, 0.003, i / RATE) for i in range(int(6 * lasts * RATE))], much * part, at)
    drag = [value * smooth(0.05, 0.08, i / RATE) * (1 - smooth(0.10, 0.17, i / RATE)) for i, value in enumerate(low_pass(high_pass(noise(seconds, dice), 420), 900))]
    whole = [a + 0.5 * b for a, b in zip(whole, drag)]
    return end(high_pass(low_pass(echo(whole, ((0.037, 0.3), (0.071, 0.2), (0.113, 0.12)), 900, False), 1500), 70), seconds)


def patter(seed, seconds=0.75):
    """Claws on stone, in a hurry."""
    dice = random.Random(seed)
    whole = empty(seconds)
    for i in range(9):
        at, much = 0.02 + 0.047 * i + dice.uniform(0, 0.012), dice.uniform(0.5, 1) * (1 - 0.05 * i)
        add(whole, [value * math.exp(-k / RATE / 0.0045) for k, value in enumerate(high_pass(noise(0.03, dice), 1400))], much, at)
        add(whole, [math.sin(2 * math.pi * 470 * k / RATE) * math.exp(-k / RATE / 0.007) * smooth(0, 0.001, k / RATE) for k in range(int(0.05 * RATE))], 0.32 * much, at)
    return end(high_pass(through_wood(echo(whole, ((0.031, 0.3), (0.067, 0.2), (0.109, 0.12)), 1700, False)), 200), seconds)


def plop(seed, seconds=0.6):
    """Something soft comes down, and all of it at once."""
    dice, body, turn = random.Random(seed), [], 0.0
    whole = empty(seconds)
    for i in range(int(0.36 * RATE)):
        at = i / RATE
        turn += 2 * math.pi * (135 + 230 * math.exp(-at / 0.028)) / RATE
        body.append((math.sin(turn) + 0.45 * math.sin(2 * turn)) * math.exp(-at / 0.055) * smooth(0, 0.004, at))
    add(whole, body, 1, 0.01)
    add(whole, [value * math.exp(-i / RATE / 0.02) for i, value in enumerate(low_pass(high_pass(noise(0.15, dice), 480), 1300))], 0.9, 0.012)
    add(whole, bubble(410, 0.022, 0.5), 0.3, 0.05)
    return end(high_pass(low_pass(echo(whole, ((0.037, 0.3), (0.071, 0.2), (0.113, 0.12)), 1000, False), 1700), 80), seconds)


def slither(seed, seconds=2.6):
    """Scales over stone, as long as it takes until all of it has gone past."""
    dice = random.Random(seed)
    rub = low_pass(low_pass(high_pass(high_pass(noise(seconds, dice), 900), 700), 2300), 2800)
    ticks = [0.0] * len(rub)
    for _ in range(330):
        start = dice.randrange(len(rub) - 300)
        much = dice.random() ** 2
        for i in range(120):
            ticks[start + i] += much * dice.uniform(-1, 1) * math.exp(-i / 26)
    ticks = low_pass(high_pass(ticks, 1100), 2600)
    whole = []
    for i, (value, tick) in enumerate(zip(rub, ticks)):
        at = i / RATE
        whole.append((value + 0.8 * tick) * smooth(0, 0.5, at) * (1 - smooth(1.3, 2.3, at)) * (0.25 + 0.75 * (0.5 + 0.5 * math.sin(2 * math.pi * 2.3 * at + 0.6 * math.sin(3.1 * at))) ** 2))
    return end(through_wood(echo(whole, ((0.043, 0.3), (0.083, 0.22), (0.137, 0.14)), 1900, False)), seconds)


def flutter(seed, seconds=1.9):
    """Wings of skin come near, turn, and go away again."""
    dice = random.Random(seed)
    whole, at = empty(seconds), 0.03
    while at < 1.45:
        near = 0.25 + 0.75 * math.sin(math.pi * min(at / 1.45, 1)) ** 1.5
        cut = dice.uniform(700, 1000)
        flap = low_pass(high_pass(noise(0.09, dice), 260), cut)
        add(whole, [value * math.exp(-i / RATE / 0.017) * smooth(0, 0.006, i / RATE) for i, value in enumerate(flap)], near * dice.uniform(0.75, 1), at)
        add(whole, [value * math.exp(-i / RATE / 0.006) for i, value in enumerate(high_pass(noise(0.03, dice), 1500))], 0.16 * near, at + 0.004)
        at += 0.074 + 0.018 * math.sin(4.4 * at) + dice.uniform(-0.004, 0.004)
    return end(high_pass(through_wood(echo(whole, ((0.029, 0.3), (0.061, 0.24), (0.103, 0.17), (0.171, 0.11)), 1500, False)), 200), seconds)


def glint(seconds=1.3):
    """Three high notes at once, and a wall before them."""
    whole = empty(seconds)
    for at, hertz, much in ((0.0, 2 * G6, 0.55), (0.045, 2 * A6, 0.45), (0.085, 2 * D7, 0.35)):
        add(whole, glass(hertz, 0.10), much, at)
    return end(high_pass(low_pass(echo(whole, ((0.053, 0.35), (0.097, 0.27), (0.163, 0.2), (0.271, 0.12)), 3600, False), 3800), 900), seconds)


SOUNDS = {  # With 0.6 of it (NovaListen_Over) water is 14 dB below the songs at a door and 21 dB through a wall
    'Sound_NovaWater': lambda: as_loud(running(4), 0.056),
    'Sound_NovaWater_Notes': lambda: as_loud(notes(), 0.060),
    'Sound_NovaWater_Drops': lambda: as_loud(drops(9), 0.085),
    'Sound_NovaParty': lambda: as_loud(party(5), 0.080, 250),
    'Sound_NovaSleep_Stone': lambda: as_loud(stone(12), 0.110, 250),
    'Sound_NovaSleep_Sand': lambda: as_loud(sand(7), 0.095, 250),
    'Sound_NovaSleep_Breath': lambda: as_loud(breath(3), 0.095, 250),
    'Sound_NovaStep': lambda: as_loud(step(2), 0.080, 250),
    'Sound_NovaPatter': lambda: as_loud(patter(3), 0.050),
    'Sound_NovaPlop': lambda: as_loud(plop(6), 0.080, 250),
    'Sound_NovaSlither': lambda: as_loud(slither(8), 0.060),
    'Sound_NovaFlutter': lambda: as_loud(flutter(2), 0.080, 250),
    'Sound_NovaGlint': lambda: as_loud(glint(), 0.040),
}


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2] / 'game/sounds'
    for name, make in SOUNDS.items():
        if len(sys.argv) > 2 and name not in sys.argv[2:]:
            continue
        sound = array.array('h', (round(max(min(value, 1), -1) * 32767) for value in make()))
        subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-f', 's16le', '-ar', str(RATE), '-ac', '1', '-i', '-', '-ar', '32000', '-c:a', 'libvorbis', '-q:a', '2',
                        '-map_metadata', '-1', '-fflags', '+bitexact', '-flags:a', '+bitexact', str(folder / f'{name}.ogg')], input=sound.tobytes(), check=True)
        print(folder / f'{name}.ogg', f'{len(sound) / RATE:.2f} s')


if __name__ == '__main__':
    main()
