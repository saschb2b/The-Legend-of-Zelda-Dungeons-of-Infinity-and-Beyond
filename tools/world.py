"""beyond.py world: one room of every area on one sheet, in the order of play, to see whether they are one world and each a place of its own
(docs/DIRECTION.md, key `world`). Below each room lie the colours of all rooms of its area, wide where there is much of one, and above it six
numbers of the area, which HELP explains. And what sticks out of all rooms, as engine/tools/kinds.py finds it, and which rooms have changed."""
import cmath
import json
import math
import re
import shutil
from contextlib import nullcontext

import rooms
from shared import BUILD, ROOT, fingerprint, lock, note_down, slot

ROOMS = ((0, 0), (0, 1), (1, 1), (1, 7), (2, 3), (3, 10), (4, 4), (5, 7), (6, 0), (6, 2), (6, 9), (7, 6), (8, 5), (9, 5), (10, 0), (10, 5), (11, 4), (12, 1), (13, 0))
NAMES = ('The night before the castle', 'Hyrule Castle', 'Castle Basement', 'Castle Prison', 'Catacombs', 'Sewers', 'Rebel Village', "Lanmola's Lair", 'Ancient Ruins',
         'Water Temple', 'Dwarven Mining Town', "Moldorm's Lair", "Agahnim's Fortress", 'Agahnim')
WANTED = {'full': (30, 55), 'quiet': (0, 20), 'two': (0.85, 1)}  # by docs/DIRECTION.md, from here to there
WARM, WARM_QUIET = (7, 10), (0, 35)  # floors of sand and fire
STEP = {'full': 12, 'quiet': 7, 'two': 0.07}  # so much of a difference is one step away, as in engine/tools/kinds.py
# The hues that have a quarter of all colour in the flat view, for the floors 1 to 13. The game's drawings have them, so they stay.
GAME = ((78,), (290,), (99, 287), (61, 142), (289,), (77,), (83,), (132, 286), (289,), (54,), (50, 286), (31,), (39, 295))
MUCH_OF_IT, NEAR = 0.25, 25  # a quarter of the colour here too, and no more degrees away
FURTHER, NEW = '  <- further from where it belongs than before', '  <- not among the worst before'
FINE = ('one', 'two')  # numbers from 0 to 1
WORST = 10  # areas that stick out, and as many rooms
MEASURE = 5  # another number when something else is kept of an area
HELP = """  full   how full the strongest twentieth of its colours is (chroma). Above 55 it is loud, below 30 pale
  quiet  how full the middle one of its colours is. Above 20 (35 for sand and fire) the paint is loud, and nothing small can sing
  one    how much all of its colour leans to one hue, from 0 to 1. A place with one light, like a desert, has more than 0.9
  two    how much it leans to two, that of the lamps and that of the area. Below 0.85 nothing holds it together. Mixed evenly it would be 0.64
  hues   which two these are, in degrees, and how much belongs to each: 0 is crimson, 50 orange, 90 yellow, 140 green, 200 turquoise, 250 blue, 300 violet
         Behind them those that have a quarter of all colour in the flat view. Each has a quarter here too, at most 25 degrees away
  light  how light its lit parts are, from 0 to 100
  fine   how much of the detail is finer than a pixel of the game, in percent. Low means squares, blur or plain surfaces
  steps  how far walls, ground, things and so on are from where they belong, 0 is best. The village has two, outdoors and inside of its houses
A number with a ! is not what docs/DIRECTION.md wants (key `world`). Then comes what sticks out, areas and rooms, the worst first. More of that
says python3 engine/tools/kinds.py build/gallery after `gallery --kinds`."""
ACROSS, WIDE, HIGH, HEAD, STRIP = 5, 512, 384, 22, 34


def lean(ways, weights):
    """How much colours lean to one hue and to two, from 0 to 1, and these two, (degrees, share), the stronger one first. The colours are summed up
    in small steps around their circle, which is cut into two parts wherever that gives the most."""
    whole, sums = max(sum(weights), 1e-6), [(sum(ways[:at]), sum(weights[:at])) for at in range(len(ways) + 1)]

    def parts(first, last):
        inside = [now - before for before, now in zip(sums[first], sums[last])]
        return inside, [all_ - part for all_, part in zip(sums[-1], inside)]

    best = max((parts(first, last) for last in range(len(sums)) for first in range(last)), key=lambda both: sum(abs(way) for way, _ in both))
    hues = sorted(((round(math.degrees(cmath.phase(way))) % 360, weight / whole) for way, weight in best), key=lambda hue: -hue[1])
    return {'one': abs(sums[-1][0]) / whole, 'two': sum(abs(way) for way, _ in best) / whole, 'hues': hues}


def measure(pictures):
    """The colours of an area, (share, colour) from dark to light, and its numbers. What is nearly black says nothing about colour."""
    from PIL import Image, ImageChops, ImageCms, ImageFilter, ImageStat
    lab = ImageCms.buildTransformFromOpenProfiles(ImageCms.createProfile('sRGB'), ImageCms.createProfile('LAB'), 'RGB', 'LAB')
    small, finer, coarser = [], 0.0, 0.0
    for picture in pictures:
        whole = Image.open(picture).convert('RGB')
        grey = whole.convert('L')
        if ImageStat.Stat(grey).mean[0] < 4:
            continue
        middle = grey.crop((160, 120, 1120, 840))  # without the status display and what is around the room
        for radius in (1.6, 12):
            left = ImageStat.Stat(ImageChops.difference(middle, middle.filter(ImageFilter.GaussianBlur(radius)))).mean[0]
            finer, coarser = (finer + left, coarser) if radius < 2 else (finer, coarser + left)
        small.append(whole.resize((160, 120), Image.BOX))
    if not small:
        return None
    every = Image.new('RGB', (160, 120 * len(small)))
    for number, picture in enumerate(small):
        every.paste(picture, (0, 120 * number))
    colours, points = every.tobytes(), ImageCms.applyTransform(every, lab).tobytes()
    lit, seen, ways, weights = [], bytearray(), [0j] * 72, [0.0] * 72
    for at in range(0, len(points), 3):
        light = points[at] * 100 / 255
        if light > 8:
            seen += colours[at:at + 3]
        if light > 12:
            colour = complex((points[at + 1] ^ 128) - 128, (points[at + 2] ^ 128) - 128)  # both are bytes with a sign
            lit.append((abs(colour), light))
            step = int(math.degrees(cmath.phase(colour)) % 360 / 5) % 72
            ways[step] += colour
            weights[step] += abs(colour)
    few = Image.frombytes('RGB', (len(seen) // 3, 1), bytes(seen)).quantize(10, Image.Quantize.MEDIANCUT)
    table = few.getpalette()
    shares = sorted(((count, table[at * 3:at * 3 + 3]) for count, at in few.getcolors()), key=lambda one: sum(one[1]))
    lit.sort()
    return {'colours': shares, 'full': lit[int(len(lit) * 0.95)][0], 'quiet': lit[len(lit) // 2][0], **lean(ways, weights),
            'light': sum(light for _, light in lit) / len(lit), 'fine': 100 * finer / coarser}


def belongs(every):
    """What engine/tools/kinds.py says of these pictures if they were taken with their kinds: for every area how many steps all in it is from where
    it belongs, and what sticks out in words, the worst first."""
    if not any((every / 'kinds').glob('*.png')):
        return {}, []
    import kinds
    with slot():
        gallery = kinds.Gallery(every, None)
        entry = gallery.areas['0']
        out = [text for lines in kinds.outliers(gallery, entry) for _, text in lines[:WORST]]
        return {area: far for area, (far, _) in kinds.evenness(gallery, entry).items()}, out


def areas(folder, tree=ROOT, every=None):
    """Measures the pictures of all rooms of the game, takes them first with the program of this tree unless a folder has them already, and keeps
    those for the sheet, FLOOR-ROOM.png, small ones of all in rooms/, and areas.json. Nothing is done again as long as the game and its measure stay
    the same. Gives back what is in areas.json, and what went wrong."""
    notes, now = folder / 'areas.json', f'{MEASURE} {fingerprint(("engine/tools/kinds.py",))}'
    if tree == ROOT:
        now += fingerprint(('engine', 'game', ':!*.md', ':!engine/tests', ':!engine/tools'))
    with lock('before-world') if tree != ROOT else nullcontext():  # an older program is there for everybody
        if notes.exists():
            known = json.loads(notes.read_text())
            if known['game'] == now:
                return known, []
        shutil.rmtree(folder, ignore_errors=True)
        (folder / 'rooms').mkdir(parents=True)
        wrong, played = [], folder / 'played'
        if not every:
            wrong, every = rooms.unfinished(rooms.gallery((), played, kinds=(tree / 'engine/view/kinds.h').is_file(), tree=tree)), played
        known = {'game': now, 'areas': {str(floor): measure(sorted(every.glob(f'{floor}-*.png'))) for floor in range(len(NAMES))}}
        known['steps'], known['out'] = belongs(every)
        for floor, room in ROOMS:
            picture = every / f'{floor}-{room}.png'
            if picture.exists():
                shutil.copy(picture, folder)
        for picture in every.glob('[0-9]*-*.png'):
            rooms.small(picture).save(folder / f'rooms/{picture.stem}.jpg', quality=92)
        shutil.rmtree(played, ignore_errors=True)
        if not wrong:
            note_down(notes, json.dumps(known))
    return known, wrong


def away(area, floor, name):
    """How far a number of an area is from what docs/DIRECTION.md wants."""
    least, most = WARM_QUIET if name == 'quiet' and int(floor) in WARM else WANTED.get(name, (0, 100))
    return max(least - area[name], area[name] - most, 0)


def lost(area, floor):
    """How many degrees each of the game's own hues is further away than it may be, for those that are"""
    ours = [way for way, share in area['hues'] if share >= MUCH_OF_IT]
    far = {own: min((abs((own - way + 180) % 360 - 180) for way in ours), default=180) - NEAR for own in (GAME[int(floor) - 1] if int(floor) else ())}
    return {own: way for own, way in far.items() if way > 0}


def numbers(area, floor):
    told = []
    for name in ('full', 'quiet', 'one', 'two', 'light', 'fine'):
        digits = 2 if name in FINE else 0
        told.append(f'{name} {area[name]:.{digits}f}' + ('!' if round(away(area, floor, name), digits) else ''))
    return '  '.join(told)


def steps_of(known, floor):
    """One number for a floor, and two for the village."""
    return [far for area, far in known.get('steps', {}).items() if area.split()[0] == str(floor)]


def all_numbers(known, floor):
    area, steps = known['areas'][str(floor)], '/'.join(f'{far:.2f}' for far in steps_of(known, floor))
    hues, gone = ', '.join(f'{way} {100 * share:.0f} %' for way, share in area['hues']), lost(area, floor)
    game = ', '.join(f'{own}' + '!' * (own in gone) for own in (GAME[int(floor) - 1] if int(floor) else ()))
    return f'{numbers(area, floor):58}  hues {hues:17}' + (f'  in the game {game:9}' if game else '') + (f'  steps {steps}' if steps else '')


def further(known, was, floor):
    """Whether an area has moved away from where it belongs, by more than the random dust of a picture."""
    now, before = (sum(away(area, floor, name) / STEP[name] for name in WANTED) + sum(lost(area, floor).values()) / NEAR
                   for area in (one['areas'][str(floor)] for one in (known, was)))
    return now > before + 0.1 or any(far > old * 1.05 + 0.02 for far, old in zip(steps_of(known, floor), steps_of(was, floor)))


def sticks_out(known, was=None):
    """What sticks out, a line each. With what was known before, NEW stands behind each that was not in that list."""
    def about(line):
        return re.match(r'.*? (?:light|quiet|full|fine) ', line)[0]
    before = was and {about(line) for line in was['out']}
    return [line + NEW * bool(before and about(line) not in before) for line in known['out']]


def sheet(folder, known, title):
    from PIL import Image, ImageDraw, ImageFont
    font, small = ImageFont.load_default(14), ImageFont.load_default(12)
    there, tall = [(floor, room) for floor, room in ROOMS if (folder / f'{floor}-{room}.png').exists() and known['areas'][str(floor)]], HEAD + HIGH + STRIP
    whole = Image.new('RGB', (ACROSS * WIDE, -(-len(there) // ACROSS) * tall), (12, 12, 16))
    draw = ImageDraw.Draw(whole)
    for number, (floor, room) in enumerate(there):
        x, y, area = number % ACROSS * WIDE, number // ACROSS * tall, known['areas'][str(floor)]
        whole.paste(Image.open(folder / f'{floor}-{room}.png').convert('RGB').resize((WIDE, HIGH), Image.LANCZOS), (x, y + HEAD))
        draw.text((x + 6, y + 2), f'{floor}:{room} {NAMES[floor]}', fill=(235, 225, 200), font=font)
        draw.text((x + WIDE - 6, y + 2), numbers(area, floor), fill=(160, 160, 170), font=small, anchor='ra')
        left, every = x, sum(share for share, _ in area['colours'])
        for share, colour in area['colours']:
            draw.rectangle((left, y + HEAD + HIGH, left + WIDE * share / every, y + tall - 4), fill=tuple(colour))
            left += WIDE * share / every
    if len(there) % ACROSS:
        draw.text((whole.width - WIDE / 2, whole.height - tall / 2), title, fill=(235, 225, 200), font=ImageFont.load_default(48), anchor='mm')
    return whole


def pairs(new, old):
    """Sheets of the rooms that have changed, each beside itself as it was. Gives back which these are."""
    from PIL import Image, ImageChops, ImageStat
    far, there = {}, sorted((path.stem for path in new.glob('*.jpg') if (old / path.name).exists()), key=lambda name: [*map(int, name.split('-'))])
    for name in there:
        far[name] = sum(ImageStat.Stat(ImageChops.difference(*(Image.open(folder / f'{name}.jpg') for folder in (new, old)))).mean)
    for sheet_before in (BUILD / 'pairs').glob('rooms-*.jpg'):
        sheet_before.unlink()
    changed = [name for name in there if far[name]]
    for floor in range(len(NAMES)):
        own = [name for name in changed if name.split('-')[0] == str(floor)]
        for first in range(0, len(own), 12):
            rooms.sheet(own[first:first + 12], new, old, BUILD / f'pairs/rooms-{floor}-{first // 12}.jpg')
    if not changed:
        return f'None of {len(there)} rooms has changed.'
    most = sorted(changed, key=far.get, reverse=True)[:WORST]
    return (f'{len(changed)} of {len(there)} rooms have changed, most of all {", ".join(most)}. Each is beside itself as it was, a dozen on a sheet:\n  '
            f'{BUILD}/pairs/rooms-FLOOR-SHEET.jpg')


def make(older=None, every=None):
    """The sheet of today's game, and with the tree of an older one that above it. `every` is a folder with fresh pictures of all rooms, if there is
    one. Gives back lines to tell, the pictures, and what went wrong: what else is asked of the whole world belongs into these lists."""
    from PIL import Image
    folder = BUILD / 'world'
    known, wrong = areas(folder, every=every)
    picture, was, out = sheet(folder, known, 'now'), {}, folder / 'world.png'
    if older:
        was, more = areas(older / 'build/world', older)
        before, now = sheet(older / 'build/world', was, 'before'), picture
        picture, wrong = Image.new('RGB', (now.width, before.height + 12 + now.height), (120, 0, 120)), wrong + more
        picture.paste(before, (0, 0))
        picture.paste(now, (0, before.height + 12))
        out = BUILD / 'pairs/world.png'
        out.parent.mkdir(parents=True, exist_ok=True)
    picture.save(out)
    lines = []
    for floor, name in enumerate(NAMES):
        if known['areas'][str(floor)]:
            before = was and was['areas'][str(floor)]
            lines.append(f'{floor:3} {name:27} {all_numbers(known, floor)}'.rstrip() + FURTHER * bool(before and further(known, was, floor)))
            if before:
                lines.append(f'{"was":>31} {all_numbers(was, floor)}'.rstrip())
    if older:
        lines.append(pairs(folder / 'rooms', older / 'build/world/rooms'))
    if known['out']:
        lines += ['What sticks out, areas and then rooms, the worst first:', *(f'  {line}' for line in sticks_out(known, was))]
    return lines, [out], wrong
