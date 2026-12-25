#!/usr/bin/env python3
"""How bright is what a display with HDR gets? Reads the pictures that the program writes with --hdr WHITE:BRIGHTEST --shots N (hdr_N.png).

candelas.py PICTURE.png ...        says of each how bright it is, in candelas for a square metre
  --white N                        that of white, 203 if left out: what the picture was drawn for
  --out DIR                        also a picture of false colours, beside the ordinary one if that lies there too (shot_N.png)
  --sheet FILE                     all of those on one sheet
  --across N                       so many beside each other on it, 3 if left out
  --strongest                      false colours for the brightest of red, green and blue as ordinary programs know them. What is above white there is
                                   more than their pictures can show, but a red or blue light has little luminance even then

For every picture:
  mean       of the whole picture, and how many times that of the ordinary one it is
  brightest  the luminance of the brightest pixel, and the brightest of red, green and blue there is
  above      how much of the picture is brighter than white, and twice as bright, in percent
False colours begin at white, below which everything is grey: green up to 300, yellow 450, orange 700, red 1000, and violet above that."""
import argparse
import array
import sys
import zlib
from pathlib import Path

from PIL import Image, ImageDraw

STEPS = ((1.0, (60, 170, 160)), (1.25, (40, 190, 90)), (1.5, (150, 205, 50)), (2.0, (240, 215, 50)), (2.6, (245, 160, 40)), (3.5, (235, 90, 40)), (4.4, (225, 40, 70)), (5.2, (190, 50, 200)))
ORDINARY = ((1.6605, -0.5876, -0.0728), (-0.1246, 1.1329, -0.0083), (-0.0182, -0.1006, 1.1187))  # red, green and blue of ITU-R BT.709 from those of BT.2020
FINE = 4            # entries of the table of colours for one candela
MOST = 3000         # candelas in it


def candelas(number):
    """What a number of the curve PQ stands for (ITU-R BT.2100)."""
    power = (number / 65535) ** (1 / 78.84375)
    return 10000 * (max(power - 0.8359375, 0) / (18.8515625 - 18.6875 * power)) ** (1 / 0.1593017578125)


def read(path):
    """Width, height and three lists of numbers. The program writes these files in one way only: 16 bits, red, green and blue, no filter."""
    data, at, packed, size = path.read_bytes(), 8, [], (0, 0)
    while at < len(data):
        length, kind = int.from_bytes(data[at:at + 4], 'big'), data[at + 4:at + 8]
        body = data[at + 8:at + 8 + length]
        if kind == b'IHDR':
            size = int.from_bytes(body[:4], 'big'), int.from_bytes(body[4:8], 'big')
            if body[8:10] != b'\x10\x02':
                raise SystemExit(f'{path} has no 16 bits for red, green and blue')
        elif kind == b'IDAT':
            packed.append(body)
        at += length + 12
    width, height = size
    raw, line = zlib.decompress(b''.join(packed)), width * 6 + 1
    if any(raw[row * line] for row in range(height)):
        raise SystemExit(f'{path} was not written by this program')
    numbers = array.array('H', b''.join(raw[row * line + 1:(row + 1) * line] for row in range(height)))
    if sys.byteorder == 'little':
        numbers.byteswap()
    return width, height, numbers


def ordinary(path):
    """The mean luminance of an ordinary picture, as a part of white."""
    image = Image.open(path).convert('RGB')
    light = [(value / 255) ** 2.2 for value in range(256)]
    counts, pixels = image.histogram(), image.width * image.height
    return sum(share * sum(count * one for count, one in zip(counts[256 * i:256 * i + 256], light)) for i, share in enumerate((0.2126, 0.7152, 0.0722))) / pixels


def colours(white):
    table = []
    for i in range(MOST * FINE + 1):
        times = i / FINE / white
        if times <= 1.02:
            grey = round(150 * times ** (1 / 2.2))
            table.append(bytes((grey, grey, grey)))
        else:
            table.append(bytes(next((colour for limit, colour in reversed(STEPS) if times >= limit))))
    return table


class Picture:
    def __init__(self, path, white, table, strongest=False):
        self.path = path
        width, height, numbers = read(path)
        light = CURVE
        reds, greens, blues = numbers[0::3], numbers[1::3], numbers[2::3]
        luminance = [0.2627 * light[r] + 0.6780 * light[g] + 0.0593 * light[b] for r, g, b in zip(reds, greens, blues)]
        pixels = len(luminance)
        self.mean, self.brightest = sum(luminance) / pixels, max(luminance)
        self.channel = max(light[max(one)] for one in (reds, greens, blues))
        self.above, self.twice = (100 * sum(one > limit for one in luminance) / pixels for limit in (1.02 * white, 2 * white))
        beside = path.with_name(path.name.replace('hdr_', 'shot_', 1))
        self.beside = beside if beside != path and beside.exists() else None
        self.times = self.mean / white / max(ordinary(self.beside), 1e-6) if self.beside else None
        self.false = None
        if table:
            most, shown = MOST * FINE, luminance
            if strongest:
                shown = [max(r * light[x] + g * light[y] + b * light[z] for r, g, b in ORDINARY) for x, y, z in zip(reds, greens, blues)]
            self.false = Image.frombytes('RGB', (width, height), b''.join([table[min(int(one * FINE), most)] for one in shown]))

    def line(self):
        times = f' ({self.times:.2f} times the ordinary one)' if self.times else ''
        return f'{self.path}: mean {self.mean:.1f}{times}, brightest {self.brightest:.0f} (one colour {self.channel:.0f}), above white {self.above:.2f} %, twice {self.twice:.2f} %'

    def pair(self):
        """The ordinary picture and the false colours side by side, with the numbers below."""
        width, height = self.false.size
        whole = Image.new('RGB', (2 * width + 8 if self.beside else width, height + 26), (24, 24, 28))
        if self.beside:
            whole.paste(Image.open(self.beside).convert('RGB'), (0, 0))
        whole.paste(self.false, (whole.width - width, 0))
        ImageDraw.Draw(whole).text((6, height + 6), self.line().replace(str(self.path.parent) + '/', ''), (220, 220, 220), font_size=16)
        return whole


CURVE = [candelas(number) for number in range(65536)]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('pictures', nargs='+', type=Path)
    parser.add_argument('--white', type=float, default=203)
    parser.add_argument('--out', type=Path)
    parser.add_argument('--sheet', type=Path)
    parser.add_argument('--across', type=int, default=3)
    parser.add_argument('--strongest', action='store_true')
    given = parser.parse_args()
    table = colours(given.white) if given.out or given.sheet else None
    pairs = []
    for path in given.pictures:
        picture = Picture(path, given.white, table, given.strongest)
        print(picture.line())
        if not table:
            continue
        pair = picture.pair()
        if given.out:
            given.out.mkdir(parents=True, exist_ok=True)
            pair.save(given.out / path.name.replace('hdr_', 'light_', 1))
        if given.sheet:
            wide = 1920 // min(given.across, len(given.pictures))
            pairs.append(pair.resize((wide, round(pair.height * wide / pair.width)), Image.LANCZOS))
    if pairs:
        across, high = min(given.across, len(pairs)), max(pair.height for pair in pairs)
        sheet = Image.new('RGB', (across * pairs[0].width, -(-len(pairs) // across) * (high + 6)), (24, 24, 28))
        for i, pair in enumerate(pairs):
            sheet.paste(pair, (i % across * pairs[0].width, i // across * (high + 6)))
        sheet.save(given.sheet)
        print(given.sheet)


if __name__ == '__main__':
    main()
