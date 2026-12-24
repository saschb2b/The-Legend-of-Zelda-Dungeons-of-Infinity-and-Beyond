"""Looks at a film of beyond.py like somebody who sees movement: is every step in it, where does the picture jump, where does it flicker?"""
import re
import statistics
import subprocess

WIDE, HIGH = 160, 120  # in this size, in grey
SHOWN = 24             # pictures on a strip


class NoPiece(ValueError):
    """The piece of the picture is not written as it has to be."""


def piece(crop):
    """X:Y:WIDTH:HEIGHT[:FACTOR] as numbers."""
    if not re.fullmatch(r'\d+:\d+:\d+:\d+(:\d+)?', crop):
        raise NoPiece(f'A piece of the picture is X:Y:WIDTH:HEIGHT or X:Y:WIDTH:HEIGHT:FACTOR, not "{crop}".')
    return (list(map(int, crop.split(':'))) + [1])[:5]


def pictures(film, crop=None):
    """Every picture of a film, or of a piece of it, small and grey."""
    cut = 'crop={2}:{3}:{0}:{1},'.format(*piece(crop)) if crop else ''
    done = subprocess.run(['nice', 'ffmpeg', '-loglevel', 'error', '-i', str(film), '-vf', f'{cut}scale={WIDE}:{HIGH}:flags=area', '-pix_fmt', 'gray', '-f', 'rawvideo', '-'],
                          stdout=subprocess.PIPE, check=True).stdout
    return [done[at:at + WIDE * HIGH] for at in range(0, len(done), WIDE * HIGH)]


def difference(a, b):
    return sum(abs(x - y) for x, y in zip(a, b)) / len(a)


def judge(frames, first=0, every=1, whole=True):
    """What stands out in the pictures of consecutive steps, as lines. `first` is the step of the first one. In a piece of a picture the
    figures of the game always change suddenly, so jumps are only looked for in a whole one."""
    change = [difference(a, b) for a, b in zip(frames, frames[1:])]
    if len(change) < 3:
        return ['too short to say anything about its movement']
    still = sum(value == 0 for value in change)
    told = [f'{len(frames)} pictures, {still} of them the same as the one before. They change by {statistics.median(change):.2f} of 255 from one to the next']

    def steps(places):
        return ', '.join(str(first + place * every) for place in places[:8]) + (f' and {len(places) - 8} more' if len(places) > 8 else '')

    jumps, flickers = [], []
    for i, value in enumerate(change):
        around = change[max(0, i - 8):i] + change[i + 1:i + 9]
        if whole and value > 4 and value > 5 * statistics.median(around):
            jumps.append(i + 1)
        if i and min(value, change[i - 1]) > 0.5 and difference(frames[i - 1], frames[i + 1]) < 0.3 * min(value, change[i - 1]):
            flickers.append(i)
    if jumps:
        told.append(f'it changes suddenly at the steps {steps(jumps)}. Is that meant?')
    if flickers:
        told.append(f'one picture unlike those before and after it at the steps {steps(flickers)}. That is a flicker')
    return told


def strip(film, crop, out, count):
    """One piece of a film with `count` pictures, in 24 moments next to each other. Gives back how many pictures lie between two of them."""
    x, y, w, h, factor = piece(crop)
    each = max(1, count // SHOWN)
    subprocess.run(['nice', 'ffmpeg', '-loglevel', 'error', '-y', '-i', str(film), '-vf',
                    f"select='not(mod(n,{each}))',crop={w}:{h}:{x}:{y},scale={w * factor}:{h * factor}:flags=neighbor,tile=6x4:padding=4:color=0x5a005a",
                    '-frames:v', '1', str(out)], check=True)
    return each
