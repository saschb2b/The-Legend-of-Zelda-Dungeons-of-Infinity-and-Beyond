#!/usr/bin/env python3
"""What does not belong? Compares the pictures of many rooms with those that say what every pixel of them is (view/kinds.h).

kinds.py GALLERY [FLOOR ...]       the rooms of a gallery that was made with --kinds: FLOOR-ROOM.png, and kinds/FLOOR-ROOM.png
  --flat GALLERY                   the same rooms in the flat view, also with --kinds, to see whether figures stand out as well there
  --against GALLERY                an older one, to see what became more even
  --worst N                        so many lines of what sticks out, 25 if left out

For every area and kind:
  much   how much of the picture it is, in percent
  light  how light it is where it is lit, from 0 to 100
  quiet  how full the middle one of its colours is
  full   how full the strongest twentieth of its colours is
  fine   how much of its detail is finer than a pixel of the game, in percent
A sign marks what is far (<, >) or very far (<<, >>) from where it belongs, which holds for all areas:
  light  no lighter than everything together in the same area
  quiet  up to 20, over sand and fire up to 35
  full   30 to 55, but lava as it likes
  fine   as before the castle, which is floor 0
The village is two areas: outdoors, and what is inside of its houses and caves.

Then what sticks out, the worst first: areas, rooms that are also different from the others of their area, and figures, enemies, items and
shots that stand out less from what is around them than in the flat view."""
import argparse
import math
import re
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from PIL import Image, ImageChops, ImageCms, ImageFilter, ImageMath, ImageStat

HEADER = Path(__file__).resolve().parents[1] / 'view/kinds.h'
COLOURS = {name: tuple(map(int, colour)) for name, *colour in re.findall(r'\{"(\w+)", (\d+), (\d+), (\d+)\}', HEADER.read_text(encoding='utf-8'))}
SEEN = ('figure', 'enemy', 'item', 'shot')     # has to stand out
WORLD = [kind for kind in COLOURS if kind not in SEEN]
FREE = (*SEEN, 'flame', 'around')              # may be as light and as full as it likes, or is only what is left over
HOT = ('7', '10')                              # floors of sand and of fire
FAR = {'light': 9, 'quiet': 7, 'full': 12, 'fine': 9}  # so much of a difference is one step away
LEAST = 0.4                                    # percent of a picture. What is less says nothing about its kind
MOST = 97                                      # percent of a picture. If one kind has more, there is no room to be seen
CENTRE = (160, 120, 1120, 840)                 # of a picture, where the lens is sharp


def area_of(floor, room):
    return f'{floor} houses' if floor == 6 and room > 5 else str(floor)


def spread(values, part):
    """The value below which this part of a histogram lies."""
    count = part * sum(values)
    for value, number in enumerate(values):
        count -= number
        if count <= 0:
            return value
    return 0


class Numbers:
    """What was counted of a kind, in one room or in many."""

    def __init__(self):
        self.pixels = self.lit = self.lightness = self.soft = self.wide = 0
        self.with_dark = 0  # how light it is on average with what is not lit
        self.chroma = [0] * 256

    def add(self, other):
        self.with_dark = (self.with_dark * self.pixels + other.with_dark * other.pixels) / max(self.pixels + other.pixels, 1)
        for name in ('pixels', 'lit', 'lightness', 'soft', 'wide'):
            setattr(self, name, getattr(self, name) + getattr(other, name))
        self.chroma = [a + b for a, b in zip(self.chroma, other.chroma)]

    def __getitem__(self, name):
        if name == 'light':
            return self.lightness / max(self.lit, 1)
        if name == 'fine':
            return 100 * self.soft / max(self.wide, 1e-6)
        return spread(self.chroma, 0.5 if name == 'quiet' else 0.95)


def masks_of(kinds):
    """Where each kind is. What is left over is the status display."""
    channels, found = kinds.split(), {}
    for name, colour in COLOURS.items():
        parts = [channel.point([255 if abs(value - wanted) < 2 else 0 for value in range(256)]) for channel, wanted in zip(channels, colour)]
        found[name] = ImageChops.multiply(ImageChops.multiply(parts[0], parts[1]), parts[2])
    return found


def inside(mask, steps):
    """The mask in so many times fewer pixels, without those that only partly belong to it."""
    return mask.reduce(steps).point([255 if value > 200 else 0 for value in range(256)])


def total(image, mask):
    return ImageStat.Stat(image, mask).sum[0]


def lab_of(picture):
    """Lightness from 0 to 255, and how full the colours are."""
    lightness, a, b = ImageCms.applyTransform(picture, lab_of.change).split()
    if hasattr(ImageMath, 'lambda_eval'):
        chroma = ImageMath.lambda_eval(lambda at: at['convert'](((at['float'](at['a']) - 128) ** 2 + (at['float'](at['b']) - 128) ** 2) ** 0.5, 'L'), a=a, b=b)
    else:  # the Pillow of Ubuntu 24.04 is older
        chroma = ImageMath.eval("convert(((float(a) - 128) ** 2 + (float(b) - 128) ** 2) ** 0.5, 'L')", a=a, b=b)
    return lightness, chroma


lab_of.change = ImageCms.buildTransformFromOpenProfiles(ImageCms.createProfile('sRGB'), ImageCms.createProfile('LAB'), 'RGB', 'LAB')


def stands_out(lightness, masks):
    """For each kind that lives or can be taken: how far its pixels are from the lightness around them, and how many of them there are."""
    steps, reach = (5, 4), 6  # pixels for one of the game, and pixels of the game
    around = Image.new('L', lightness.size)
    for name in WORLD:
        around = ImageChops.lighter(around, masks[name])
    around = inside(around, steps)
    small = lightness.reduce(steps)
    soft = ImageFilter.GaussianBlur(reach)
    light, there = ImageChops.multiply(small, around).filter(soft).tobytes(), around.filter(soft).tobytes()
    own, found = small.tobytes(), {}
    for name in SEEN:
        places = [at for at, value in enumerate(inside(masks[name], steps).tobytes()) if value and there[at] > 25]
        if len(places) >= 40:
            found[name] = (sum(abs(own[at] - 255 * light[at] / there[at]) for at in places) / 2.55, len(places))
    return found


def measure(paths):
    """The numbers of every kind in one room, and how well its figures stand out. Nothing for a picture that shows no room."""
    picture, kinds = (Image.open(path).convert('RGB') for path in paths)
    grey, masks, found = picture.convert('L'), masks_of(kinds), {}
    if ImageStat.Stat(grey).mean[0] < 4 or max(ImageStat.Stat(mask).mean[0] for mask in masks.values()) > 2.55 * MOST:
        return None
    lightness, chroma = lab_of(picture)
    small_light, small_chroma = lightness.reduce(4), chroma.reduce(4)
    lit = small_light.point([255 if value > 30 else 0 for value in range(256)])
    centre = grey.crop(CENTRE)
    lit_centre = centre.filter(ImageFilter.BoxBlur(12)).point([255 if value > 16 else 0 for value in range(256)])
    for name, mask in masks.items():
        numbers = found[name] = Numbers()
        numbers.pixels = mask.histogram()[255]
        if not numbers.pixels:
            continue
        numbers.with_dark = ImageStat.Stat(lightness, mask).mean[0] / 2.55
        small = ImageChops.multiply(inside(mask, 4), lit)
        numbers.lit, numbers.lightness = small.histogram()[255], total(small_light, small) / 2.55
        numbers.chroma = small_chroma.histogram(small)
        # What lies around it must not count as its detail, so that gets its mean, and its edge is left out.
        part = mask.crop(CENTRE)
        sharp = ImageChops.multiply(part.filter(ImageFilter.BoxBlur(3)).point([255 if value > 250 else 0 for value in range(256)]), lit_centre)
        if sharp.histogram()[255] < 3000:
            continue
        own = Image.composite(centre, Image.new('L', centre.size, round(ImageStat.Stat(centre, part).mean[0])), part)
        numbers.soft, numbers.wide = (total(ImageChops.difference(own, own.filter(ImageFilter.GaussianBlur(wide))), sharp) for wide in (1.6, 12))
    return found, stands_out(lightness, masks)


class Gallery:
    def __init__(self, folder, floors):
        rooms = sorted((tuple(map(int, path.stem.split('-'))), path) for path in folder.glob('*.png') if re.fullmatch(r'\d+-\d+', path.stem))
        self.paths = {room: (path, folder / 'kinds' / path.name) for room, path in rooms if (not floors or room[0] in floors) and (folder / 'kinds' / path.name).exists()}
        if not self.paths:
            raise SystemExit(f'{folder} has no pictures with their kinds: make it with --kinds')
        with ProcessPoolExecutor(3) as pool:
            measured = dict(zip(self.paths, pool.map(measure, self.paths.values(), chunksize=4)))
        self.rooms = {room: found[0] for room, found in measured.items() if found}
        self.seen = {room: found[1] for room, found in measured.items() if found}
        self.areas = {}
        for room, found in self.rooms.items():
            self.join(self.areas.setdefault(area_of(*room), {kind: Numbers() for kind in COLOURS}), found)

    @staticmethod
    def join(to, found):
        for kind, numbers in found.items():
            to[kind].add(numbers)

    def share(self, kind, found):
        return 100 * found[kind].pixels / max(sum(numbers.pixels for numbers in found.values()), 1)


def light_of(found):
    """Of everything together, without what may be lighter."""
    lit = sum(found[kind].lit for kind in WORLD if kind != 'around')
    return sum(found[kind].lightness for kind in WORLD if kind != 'around') / max(lit, 1)


def goal(found, entry, area, kind, name):
    """Between which numbers it belongs. For the detail that is what the same kind has before the castle, or the ground if there is none of it."""
    if name == 'light':
        return 0, light_of(found)
    if name == 'fine':
        return (entry[kind if entry[kind].wide else 'ground']['fine'],) * 2
    return (0, 35 if area in HOT else 20) if name == 'quiet' else (30, 55)


def steps(found, entry, area, kind, name):
    """How many steps a number is away from where it belongs."""
    low, high = goal(found, entry, area, kind, name)
    return (max(found[kind][name] - high, 0) + min(found[kind][name] - low, 0)) / FAR[name]


def steps_from_area(found, all_rooms, entry, area, kind, name):
    """The same for a room beside all rooms of its area, and nothing if it is nearer to where it belongs than they are. There may be more
    light in one than in another."""
    other = light_of(found) - light_of(all_rooms) if name == 'light' else 0
    beside, far = (found[kind][name] - other - all_rooms[kind][name]) / FAR[name], steps(found, entry, area, kind, name)
    return min(beside, far, key=abs) if beside * far > 0 else 0


def counts(found, area, kind, name, share):
    numbers = found[kind]
    if share < LEAST or numbers.lit < 200 or kind in FREE or (kind == 'liquid' and area in HOT and name in ('quiet', 'full')):
        return False
    return name != 'fine' or numbers.wide > 0


def weight(share):
    """Much of something is worse than little of it."""
    return min(1, math.sqrt(share / 8))


def table(gallery, entry):
    for area, found in gallery.areas.items():
        print(f'\nfloor {area} (light {light_of(found):.0f})')
        print('             much   light   quiet    full    fine')
        for kind in COLOURS:
            share = gallery.share(kind, found)
            if share < LEAST / 4:
                continue
            line = f'  {kind:8}{share:7.1f}'
            for name in FAR:
                far = steps(found, entry, area, kind, name) if counts(found, area, kind, name, share) else 0
                sign = ('<' if far < 0 else '>') * min(int(abs(far)), 2)
                line += f'{found[kind][name]:6.0f}{sign:2}' if name != 'fine' or found[kind].wide > 0 else '     -  '
            print(line)


def in_words(found, entry, area, kind, name, share):
    low, high = goal(found, entry, area, kind, name)
    should = f'below {high:.0f}' if not low else f'about {low:.0f}' if low == high else f'{low} to {high}'
    return f'{kind:7}{name:6}{found[kind][name]:4.0f}, should be {should}, on {share:.0f} % of the picture'


def outliers(gallery, entry):
    """What sticks out: how much, and in words. Areas, and rooms beside their area."""
    areas, rooms = [], []
    for area, found in gallery.areas.items():
        for kind in COLOURS:
            share = gallery.share(kind, found)
            for name in FAR:
                if counts(found, area, kind, name, share):
                    areas.append((abs(steps(found, entry, area, kind, name)) * weight(share), f'floor {area:9} ' + in_words(found, entry, area, kind, name, share)))
    for room, found in gallery.rooms.items():
        area, place = area_of(*room), f'{room[0]}-{room[1]}'
        all_rooms = gallery.areas[area]
        for kind in COLOURS:
            share = gallery.share(kind, found)
            for name in FAR:
                if counts(found, area, kind, name, share) and all_rooms[kind].lit > 2 * found[kind].lit:
                    far = steps_from_area(found, all_rooms, entry, area, kind, name)
                    rooms.append((abs(far) * weight(share), f'{place:7}' + in_words(found, entry, area, kind, name, share) + f', {all_rooms[kind][name]:.0f} in its area'))
    return (sorted((line for line in lines if line[0] >= 0.1), reverse=True) for lines in (areas, rooms))


def light_tops(gallery):
    """Rooms in which the tops of walls are the lightest thing, and by how much."""
    found = []
    for room, kinds in gallery.rooms.items():
        light = {kind: kinds[kind].with_dark for kind in ('top', 'wall', 'ground') if gallery.share(kind, kinds) > 2}
        found.append((light.pop('top', 0) - max(light.values(), default=100), f'{room[0]}-{room[1]}'))
    return sorted((line for line in found if line[0] > 2), reverse=True)


def lost(gallery, flat):
    found = []
    for room, seen in gallery.seen.items():
        for kind, (far, count) in seen.items():
            if room in flat.seen and kind in flat.seen[room]:
                now, then = far / count, flat.seen[room][kind][0] / flat.seen[room][kind][1]
                found.append((now / max(then, 1), f'{f"{room[0]}-{room[1]}":6}{kind:7}{now:5.1f} from what is around it, in the flat view {then:.1f}'))
    return sorted(found)


def evenness(gallery, entry):
    """How many steps everything in an area is away from where it belongs, and its rooms from each other: the mean over all pixels."""
    found = {}

    def mean(rooms, far_of):
        parts = [(share, abs(far_of(room, kind, name))) for room in rooms for kind in COLOURS for share in [gallery.share(kind, room)] for name in FAR
                 if counts(room, area, kind, name, share)]
        return sum(share * far for share, far in parts) / max(sum(share for share, _ in parts), 1e-6)

    for area, all_rooms in gallery.areas.items():
        rooms = [room for place, room in gallery.rooms.items() if area_of(*place) == area]
        found[area] = (mean([all_rooms], lambda room, kind, name: steps(room, entry, area, kind, name)),
                       mean(rooms, lambda room, kind, name: steps_from_area(room, all_rooms, entry, area, kind, name)))
    return found


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('gallery', type=Path)
    parser.add_argument('floors', nargs='*', type=int)
    parser.add_argument('--flat', type=Path)
    parser.add_argument('--against', type=Path)
    parser.add_argument('--worst', type=int, default=25)
    given = parser.parse_args()
    floors = given.floors and {0, *given.floors}
    gallery = Gallery(given.gallery, floors)
    if '0' not in gallery.areas:
        raise SystemExit('floor 0, the entry scene, has to be in the gallery')
    entry = gallery.areas['0']
    table(gallery, entry)
    areas, rooms = outliers(gallery, entry)
    print('\nAreas that stick out')
    print('\n'.join(f'{score:5.1f}  {text}' for score, text in areas[:given.worst]))
    print('\nRooms that stick out of their area')
    print('\n'.join(f'{score:5.1f}  {text}' for score, text in rooms[:given.worst]))
    tops = light_tops(gallery)
    print(f'\nRooms with tops of walls that are lighter than floor and walls, and by how much: {len(tops)} of {len(gallery.rooms)}')
    print(', '.join(f'{room} {over:.0f}' for over, room in tops[:3 * given.worst]))
    if given.flat:
        found = lost(gallery, Gallery(given.flat, floors))
        print(f'\nWho stands out less than in the flat view: {sum(part < 0.9 for part, _ in found)} of {len(found)}, on average {sum(part for part, _ in found) / max(len(found), 1):.2f} times as well')
        print('\n'.join(f'{part:5.2f}  {text}' for part, text in found[:given.worst] if part < 1))
    print('\nHow many steps everything in an area is away from where it belongs, and its rooms from each other')
    before = {}
    if given.against:
        older = Gallery(given.against, floors)
        before = evenness(older, older.areas.get('0', entry))
    for area, (far, near) in evenness(gallery, entry).items():
        was = f'   was {before[area][0]:4.2f} {before[area][1]:6.2f}' if area in before else ''
        print(f'  floor {area:9}{far:6.2f} {near:6.2f}{was}')


if __name__ == '__main__':
    main()
