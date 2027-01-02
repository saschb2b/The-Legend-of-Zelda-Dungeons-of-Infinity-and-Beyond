"""beyond.py tell: does this view tell a player as much as the flat one, and no more (docs/DIRECTION.md, key `picture`)? Everything that lies or
stands in a room is measured in the flat picture and in this view at the same step, and so is every door in its walls and every tile of what is dark
there. HELP says how, and what comes of it."""
import functools
import gzip
import json
import math
import re
import shutil
import time
from concurrent.futures import ProcessPoolExecutor

import rooms
import world
from shared import BUILD, ROOT, Problem, fingerprint, lock, shared, slot

COSINE, SINE, AWAY, WALL, LOWER = 0.82903757255504162, 0.55919290347074683, 460, 34, -22  # of engine/view/camera.h and cells.h
WIDE, HIGH, TILE = 256, 224, 8  # the flat picture and a tile, in pixels of the game
FINE = 2                        # pixels for one of these in the pictures that are measured
RING, LEAST = 10, 30            # what a thing is compared with: the floor so far around it, if it is at least so many pixels
STANDS = 1.2                    # what stands is so much taller when this view is laid back onto the floor
OUTWARD = {'Top': (0, -1), 'Bottom': (0, 1), 'Left': (-1, 0), 'Right': (1, 0)}  # the walls in which a door can be, and its way out of the room
LONG, DEEP = 32, 24             # a door, along its wall and into it
BESIDE, SOME = 8, 8             # so much of its wall on each side is what it is compared with, and so many rows of it have to be in the picture
HIDDEN = (8, 9, 10)             # the states of those that nobody sees: still secret, only an illusion of a wall, and behind a curtain of roots
# Where this view has the frame and the opening of a door, as one looks along its wall: so far out of the room from the foot of that, and so high. In the south
# it lies on the steps of a low wall, in the north it stands, and at the sides it leans back with the wall, around the lower floor a little less.
LYING, STANDING = ((-2, 0), (28, 0), (28, 12), (-1, 3)), ((-4, 0), (0, 0), (1, 35), (-4, 35))
LEANING, LEANING_BELOW = (((-4, 0), (0, 0), (top, 35), (top - 5, 35)) for top in (13, 9))
DUSK = 4                        # what differs less than this is hardly seen
MUCH, WORSE = 1, 0.5            # so far from the flat view is told, and with an older picture only if it was so much less there. 1 is twice or half of it
GLOW = 1.3                      # and so much brighter than everything near it there. The light of a lamp reaches less far, and flames are bright there, too
ALIKE = 0.7                     # drawings of the same thing have more than that in common
SHOWN = 10                      # lines for each of the WAYS
COVERS = ('Ceiling', 'Highest', 'Higher')  # maps over the player
MAPS = {**dict.fromkeys(COVERS, 'wall'), 'Walls_Upper': 'wall', 'StairMonuments': 'wall', 'Floor_Upper': 'floor', 'Walls_Lower': 'lower wall',
        'Floor_Lower': 'lower floor'}  # from above. Where none of them has a tile there is a hole
PAINTED = ('Water_Lower', 'Decor_Lower', 'Water_Upper', 'Decor_Upper')  # what lies on a floor: liquids, blood, bones, carpets
SPIKES = {f'{column},{row}' for row in (0, 1) for column in range(20, 24)}  # their tiles, which are part of a floor
SIGNS = ('oMovingFloor', 'oFloorSwitch', 'oWarp')  # lie flat on it, and their drawing says what they do
NOBODY = re.compile('oWall|oDoor|oHouseDoor|oLink|oGame|oNova|oShop$|oShopWall|oSoldierWeapon|oEnemyTrap|oDepth|oDialogue')  # not drawn, part of a wall, or a message
WAYS = {'bright': 'Bright here, although everything near it is dark in the flat view (how light it is, from 0 to 100):',
        'plainer': 'Plainer here than in the flat view, so it may give away what the dark hides there:', 'harder': 'Harder to see here than there:',
        'another': 'Its drawing says what it does, and here it is another one:'}
HELP = """  A number says how far the colours of a thing are from those around it: 0 cannot be told from them, 4 hardly, 20 is plain, 50 shines. Of a hole it
  says how much darker than its floor it is, 100 is black.
  A door is compared with its wall on both sides, and the side that is more like it counts. One that the flat view hides, too, is left out.
  Whoever plays has to find a door, a chest, a pit, blood or a floor that moves as easily as in the flat view, and not what the dark hides there.
  It says where to look and no more: a thing may be covered by another, or quiet because its whole area is."""


def read(text):
    """Out of the log of a floor, for every room: where in it the picture begins, the things in the picture, (name, left, top, right, bottom), the
    tiles of its maps, by their name, and its doors, (wall, whether around the lower floor, status, left, top), if the stage was asked for them."""
    found, doors = {}, dict(re.findall(rf'^\[stage\] (\d+) ((?:{"|".join(OUTWARD)})(?: below)? status .*)', text, re.M))
    for part in re.split(r'^\[stage\] (?=\d+ seen from )', text, flags=re.M)[1:]:
        step, left, top, things = re.match(r'(\d+) seen from (-?\d+),(-?\d+):(.*)', part).groups()
        maps, rows = {}, []
        for line in part.split('\n')[2:]:
            if line.startswith('   '):
                rows.append(line.split())
            elif re.match(r' \w+$', line):
                rows = maps[line.strip()] = []
            else:
                break
        boxes = [(name, *map(int, box)) for name, *box in re.findall(r'(\w+) (-?\d+),(-?\d+),(-?\d+),(-?\d+);', things)]
        boxes = [box for box in boxes if box[1] < box[3] and box[2] < box[4]]  # the others are nothing, or have not grown yet
        ways = [(wall, bool(below), int(status), int(x) - int(left), int(y) - int(top))
                for wall, below, status, x, y in re.findall(r'(\w+)( below)? status (\d+) light \d+ at (-?\d+),(-?\d+)', doors.get(step, ''))]
        found[(int(step) - rooms.FIRST - rooms.SHOT) // rooms.EACH] = (int(left), int(top)), boxes, maps, ways
    return found


def way_back(size, rim, height):
    """From where in a picture of this view of that size every pixel comes if all of it is laid onto a floor at a height, in the shape of the flat
    one: the eight numbers of Pillow's PERSPECTIVE. It is TiltedCamera::aim() and project() the other way round."""
    half, high = HIGH / 2, WALL * rim
    top, bottom, far, near = -half * COSINE - high * SINE, half * COSINE, AWAY + half * SINE - high * COSINE, AWAY - half * SINE
    down = (far + near) / (bottom - top)
    shift, across = top + far / down + height * SINE, (far + (near - far) * 0.3) / (WIDE / 2)
    wide, tall, away = size[0] / 2, size[1] / 2, AWAY - height * COSINE + half * SINE
    return (wide * across / (FINE * away), -wide * SINE / (FINE * away), wide * (1 - across * WIDE / 2 / away),
            0, tall * (COSINE * down - SINE) / (FINE * away), tall * (1 - (half * COSINE + shift) * down / away), 0, -SINE / (FINE * away))


def place(size, rim, x, y, height):
    """Where a picture of this view of that size has a place of the flat one, so high over the upper floor"""
    a, b, c, d, e, f, g, h = way_back(size, rim, height)
    x, y = x * FINE, y * FINE
    return (a * x + b * y + c) / (g * x + h * y + 1), (d * x + e * y + f) / (g * x + h * y + 1)


def laid(picture, rim, is_lower):
    from PIL import Image
    return picture.transform((WIDE * FINE, HIGH * FINE), Image.Transform.PERSPECTIVE, way_back(picture.size, rim, LOWER * is_lower), Image.Resampling.BICUBIC)


def way_between(ones, others):
    """How far one has to go, on the mean, from the values of one histogram to make the other out of it"""
    count, all_, left, way = max(sum(ones), 1), max(sum(others), 1), 0, 0
    for one, other in zip(ones, others):
        left += one / count - other / all_
        way += abs(left)
    return way


def groups(places):
    """Those that touch each other, of (column, row)"""
    left, found = set(places), []
    while left:
        group = [left.pop()]
        for column, row in group:
            for beside in ((column + 1, row), (column - 1, row), (column, row + 1), (column, row - 1)):
                if beside in left:
                    left.remove(beside)
                    group.append(beside)
        found.append(sorted(group))
    return found


def meet(one, other):
    return one[0] < other[2] and one[1] < other[3] and other[0] < one[2] and other[1] < one[3]


def standing(box):
    return box[0], box[3] - (box[3] - box[1]) * STANDS, box[2], box[3]


class Room:
    """What there is to know in the flat picture of a room: its things, its holes, and what lies on its floors, each with its name, its box, and the
    tiles if it is made of these."""

    def __init__(self, begin, boxes, maps, ways=()):
        self.edge = begin[0] % TILE, begin[1] % TILE  # so much of the first tiles is not in the picture
        places = [(column, row) for row in range(HIGH // TILE + 1) for column in range(WIDE // TILE + 1)]

        def tile(name, place):
            return maps[name][place[1]][place[0]] if name in maps and maps[name][place[1]][place[0]] != '.' else None

        self.kinds = {place: next((kind for name, kind in MAPS.items() if tile(name, place)), 'hole') for place in places}
        closed = sum('wall' in self.kinds[column, 0] for column in range(WIDE // TILE)) * TILE / WIDE
        self.rim = min(max(closed * 2 - 0.5, 0), 1) * min(max(1 - (begin[1] - 16) / 48, 0), 1)  # as HdView::begin_view() has it
        self.things, lower_walls = [], self.boxes(place for place, kind in self.kinds.items() if kind == 'lower wall')
        for name, *box in dict.fromkeys(map(tuple, boxes)):
            middle, foot = (tuple(min(max(at + self.edge[way], 0), (WIDE, HIGH)[way]) // TILE for way, at in enumerate(((box[0] + box[2]) // 2, down)))
                            for down in ((box[1] + box[3]) // 2, box[3] - 1))
            # This view has it at another place: what is over a wall, and what hangs on the walls of a tall room.
            is_away = any(meet(box, wall) for wall in lower_walls) if name == 'oCurtain' else 'wall' in self.kinds[foot]
            if not NOBODY.match(name) and not is_away and not any(tile(cover, middle) for cover in COVERS):
                self.things.append((name, tuple(box), None))
        self.covers = [standing(box) for name, *box in boxes if name == 'oLink' or not NOBODY.match(name) and name not in SIGNS]
        self.doors = []  # (wall, whether around the lower floor, box)
        for wall, is_lower, status, left, top in ways:
            wide, high = (DEEP, LONG) if OUTWARD[wall][0] else (LONG, DEEP)
            inside = [min(at + size, end) - max(at, 0) for at, size, end in ((left, wide, WIDE), (top, high, HIGH))]
            if status not in HIDDEN and max(inside) == LONG and min(inside) >= SOME:
                self.doors.append((wall, is_lower, (left, top, left + wide, top + high)))
        doors = [box for name, *box in boxes if name == 'oDoor']
        painted = {place: tile(name, place) for name in PAINTED for place in places if 'floor' in self.kinds[place] and tile(name, place)}
        def is_spike(place):
            return any((tile(name, place) or '').rstrip('mfr') in SPIKES for name, kind in MAPS.items() if 'floor' in kind)

        spikes = [place for place in places if 'floor' in self.kinds[place] and is_spike(place)]
        for some in ([place for place in places if self.kinds[place] == 'hole'], painted, spikes):
            for group in groups(some):
                lefts, tops, rights, bottoms = zip(*self.boxes(group))
                box = min(lefts), min(tops), max(rights), max(bottoms)
                # The foot of a pillar belongs to its wall.
                at_wall = some is painted and any('wall' in self.kinds.get((column + x, row + y), '') for column, row in group for x, y in ((1, 0), (-1, 0), (0, 1), (0, -1)))
                if not at_wall and not any(meet(box, door) for door in doors):
                    self.things.append((f'tile {painted[group[0]].rstrip("mfr")}' if some is painted else 'spikes' if some is spikes else 'hole', box, group))

    def boxes(self, places):
        return [(column * TILE - self.edge[0], row * TILE - self.edge[1], (column + 1) * TILE - self.edge[0], (row + 1) * TILE - self.edge[1]) for column, row in places]


def mask(boxes):
    """White in these boxes, black everywhere else"""
    from PIL import Image, ImageDraw
    whole = Image.new('L', (WIDE * FINE, HIGH * FINE))
    for left, top, right, bottom in boxes:
        ImageDraw.Draw(whole).rectangle((left * FINE, top * FINE, right * FINE - 1, bottom * FINE - 1), fill=255)
    return whole


def in_wall(size, rim, wall, is_lower, box):
    """White where a picture of this view of that size has a door, or as large a piece of a wall, and black everywhere else"""
    from PIL import Image, ImageDraw
    (across, down), whole, ends = OUTWARD[wall], Image.new('L', size), []
    form, foot = LYING if down > 0 else STANDING if down else LEANING_BELOW if is_lower else LEANING, box[0 if across > 0 else 2 if across else 1 if down > 0 else 3]
    for along in (box[1] - 1, box[3] + 1) if across else (box[0] - 1, box[2] + 1):
        places = [(foot + out * (across + down), along, high + LOWER * is_lower) for out, high in form]
        ends.append([place(size, rim, *((at, other) if across else (other, at)), high) for at, other, high in places])
    for face in *ends, *([*ends[0][i - 1:i + 1], *ends[1][i - 1:i + 1][::-1]] for i in range(1, len(form))), [ends[0][-1], ends[0][0], ends[1][0], ends[1][-1]]:
        ImageDraw.Draw(whole).polygon(face, fill=255, outline=255)
    return whole


def from_walls(channels, doors, shape):
    """How far the colours of each door are from those of the wall beside it, on the side where they are nearer. `shape` says where in the picture a piece of a wall is."""
    from PIL import ImageChops
    shapes, far = [shape(*door) for door in doors], []
    every = functools.reduce(ImageChops.lighter, shapes)
    for own, (wall, is_lower, (left, top, right, bottom)) in zip(shapes, doors):
        beside = ((left, top - BESIDE, right, top), (left, bottom, right, bottom + BESIDE)) if OUTWARD[wall][0] else ((left - BESIDE, top, left, bottom), (right, top, right + BESIDE, bottom))
        sides = [ImageChops.subtract(shape(wall, is_lower, piece), every) for piece in beside]
        far.append(min((apart(channels, own, side) for side in sides if side.getbbox()), default=0))
    return far


def apart(channels, there, around):
    """How far the colours of one part of a picture are from those of another. Lightness goes up to 255 and is worth 100. Both ways of colour count as they are."""
    return math.hypot(*(way_between(channel.histogram(there), channel.histogram(around)) * worth for channel, worth in zip(channels, (100 / 255, 1, 1))))


def alike(one, other, box, covers):
    """How much of the drawing in a box is the same in two pictures, whatever light lies on them: 1 is all, 0 nothing. Tiles that something covers, or
    on which nobody sees anything in the first picture, do not count. None if there are no others."""
    from PIL import Image
    grey = [picture.resize((WIDE, HIGH), Image.BOX).convert('L').tobytes() for picture in (one, other)]
    both = first = second = 0
    for top in range(box[1], box[3] - TILE + 1, TILE):
        for left in range(box[0], box[2] - TILE + 1, TILE):
            parts = [b''.join(rows[(top + y) * WIDE + left:(top + y) * WIDE + left + TILE] for y in range(TILE)) for rows in grey]
            a, b = ([value - sum(part) / len(part) for value in part] for part in parts)
            clear = sum(value * value for value in a)
            if clear < DUSK * DUSK * len(a) or any(meet((left, top, left + TILE, top + TILE), cover) for cover in covers):
                continue
            both, first, second = both + sum(x * y for x, y in zip(a, b)), first + clear, second + sum(value * value for value in b)
    return both / math.sqrt(first * second) if first and second else None


def glow(flat, here):
    """The tiles that are brighter in this picture than all that is near them in the flat one, what stands is a little taller here: (column, row): how
    light there and here, from 0 to 100"""
    from PIL import Image, ImageFilter
    there, here = (light.resize((WIDE // TILE, HIGH // TILE), Image.BOX) for light in (flat, here))
    near = there.filter(ImageFilter.MaxFilter(5)).tobytes()
    both = {(at % (WIDE // TILE), at // (WIDE // TILE)): (one / 2.55, other / 2.55) for at, (one, other) in enumerate(zip(near, here.tobytes()))}
    return {place: lights for place, lights in both.items() if further(*lights) > 0}


def further(there, here):
    """How far something is from the flat view: 1 is twice as plain or as bright, -1 half of it. In the dusk a little makes no difference."""
    return math.log2((here + DUSK) / (there + DUSK))


def measure(flat, here, seen):
    """For everything in a room its name, its box, how plain it is in the flat picture and in this one, how much its drawing is alike, or None, and
    whether it lies on the lower floor. And what glows in it."""
    from PIL import Image, ImageChops, ImageCms, ImageStat
    lab = ImageCms.buildTransformFromOpenProfiles(ImageCms.createProfile('sRGB'), ImageCms.createProfile('LAB'), 'RGB', 'LAB')
    room, found = Room(*seen), []
    flat, here = (Image.open(path).convert('RGB') for path in (flat, here))
    flat = flat.resize((WIDE * FINE, HIGH * FINE), Image.BOX)
    colours = ImageCms.applyTransform(flat, lab).split()

    @functools.cache
    def seen_here(is_lower):
        view = laid(here, room.rim, is_lower)
        return view, ImageCms.applyTransform(view, lab).split()

    storeys = [mask(room.boxes(place for place, kind in room.kinds.items() if kind == storey)) for storey in ('floor', 'lower floor')]
    free = ImageChops.invert(mask(box if tiles or name in SIGNS else standing(box) for name, box, tiles in room.things))

    def lights(channels, *places):
        return [ImageStat.Stat(channels[0], place).mean[0] / 2.55 for place in places]

    for name, box, tiles in room.things:
        inside = max(box[0], 0), max(box[1], 0), min(box[2], WIDE), min(box[3], HIGH)
        size, left = ((part[2] - part[0]) * (part[3] - part[1]) for part in (box, inside))
        if min(inside[2] - inside[0], inside[3] - inside[1]) < 4 or left < 0.7 * size or size > WIDE * HIGH / 2:
            continue
        ring = ImageChops.multiply(mask([(inside[0] - RING, inside[1] - RING, inside[2] + RING, inside[3] + RING)]), free)
        rings = [ImageChops.multiply(ring, storey) for storey in storeys]
        pixels = [one.histogram()[255] for one in rings]
        is_lower = pixels[1] > pixels[0]
        if pixels[is_lower] < LEAST * FINE * FINE:
            continue
        view, view_colours = seen_here(is_lower)
        own = mask(room.boxes(tiles) if tiles else [inside])
        if name == 'hole':
            both = [lights(channels, own, rings[is_lower]) for channels in (colours, view_colours)]
            if both[0][1] - both[0][0] > DUSK:  # or nobody sees it in the flat view either
                found.append((name, box, *(100 * max(1 - (hole + DUSK) / (floor + DUSK), 0) for hole, floor in both), None, is_lower))
            continue
        found.append((name, box, apart(colours, own, rings[is_lower]), apart(view_colours, own if tiles or name in SIGNS else mask([standing(inside)]), rings[is_lower]),
                      alike(flat, view, inside, room.covers) if name in SIGNS else None, is_lower))
    if room.doors:
        # A wall cannot be laid onto the floor, so they are measured where they stand in this view, at the size of a handheld.
        small = here.resize((640, 480), Image.LANCZOS)
        both = (from_walls(colours, room.doors, lambda wall, is_lower, box: mask([box])),
                from_walls(ImageCms.applyTransform(small, lab).split(), room.doors, functools.partial(in_wall, small.size, room.rim)))
        found += [('oDoor', box, there, now, None, is_lower) for (_, is_lower, box), there, now in zip(room.doors, *both)]
    has_floor = any('floor' in kind for kind in room.kinds.values())  # over nothing but a pit there is only haze
    return found, glow(colours[0], seen_here(False)[1][0]) if has_floor else {}


def judged(thing):
    """In which of the WAYS a thing goes wrong, if it does, and how far it is from the flat view"""
    _, _, there, here, same, _ = thing
    if same is not None and same < ALIKE:
        return 'another', MUCH + ALIKE - same
    far = further(there, here)
    return 'plainer' if far > 0 else 'harder', abs(far)


@functools.cache
def flat_rooms():
    """The folder with the flat picture of every room, FLOOR-ROOM.jpg, and what is seen in it. They stay the same as long as the game does, so all
    checkouts share them."""
    from PIL import Image
    christmas = '-christmas' * (time.strftime('%d.%m.') == '25.12.')  # on that day the game builds other rooms
    folder = shared() / f'flat/{rooms.FIRST}-{rooms.EACH}-{rooms.SHOT}-{fingerprint(("game", "engine/tools/stage"))[:12]}{christmas}-doors'
    notes = folder / 'seen.json.gz'
    with lock('flat'):
        if not notes.exists():
            played, seen = BUILD / 'tell/flat', {}
            wrong = rooms.unfinished(rooms.gallery((), played, quality=0, ask=('seen', 'doors')))
            if wrong:
                raise Problem('\n'.join(['Not every room could be taken in the flat view:', *wrong]))
            folder.mkdir(parents=True, exist_ok=True)
            for floor in rooms.FLOORS:
                for room, what in read((played / f'run-{floor}/log.txt').read_text(errors='replace')).items():
                    name = f'{floor}-{room}'
                    if not (played / f'{name}.png').exists():
                        continue  # it was never built
                    seen[name] = what
                    Image.open(played / f'{name}.png').convert('RGB').resize((WIDE * FINE, HIGH * FINE), Image.BOX).save(folder / f'{name}.jpg', quality=95, subsampling=0)
            with gzip.open(notes, 'wt') as file:
                json.dump(seen, file)
            shutil.rmtree(played)
    with gzip.open(notes, 'rt') as file:
        return folder, json.load(file)


def one_room(job):
    name, *pictures_and_seen = job
    return name, measure(*pictures_and_seen)


def everything(here, floors=()):
    """What `measure` says of all rooms whose pictures are in a folder"""
    flat, seen = flat_rooms()
    jobs = [(path.stem, flat / f'{path.stem}.jpg', path, seen[path.stem]) for path in sorted(here.glob('[0-9]*-*.*')) if path.stem in seen]
    with slot(), ProcessPoolExecutor(3) as pool:
        return dict(pool.map(one_room, [job for job in jobs if not floors or int(job[0].split('-')[0]) in floors], chunksize=4))


def sheet(found, folders, file):
    """Each thing with what is around it in the flat view, and then in these folders, laid back into the same shape"""
    from PIL import Image, ImageDraw, ImageFont
    (flat, seen), side, font = flat_rooms(), 200, ImageFont.load_default(12)
    wide, across = (1 + len(folders)) * side + 8, 6 if len(folders) == 1 else 4
    whole = Image.new('RGB', (across * wide, -(-len(found) // across) * (side + 20)), (60, 0, 60))
    draw = ImageDraw.Draw(whole)
    for number, (name, (thing, box, there, now, same, is_lower)) in enumerate(found):
        x, y, half = number % across * wide, number // across * (side + 20), max(box[2] - box[0], box[3] - box[1], 40) // 2 + 12
        draw.text((x + 4, y + 3), f'{name.replace("-", ":")} {thing} ' + (f'{there:.0f} > {now:.0f}' if same is None else f'{same:.2f} alike'), fill=(255, 255, 255), font=font)
        part = [FINE * ((box[way % 2] + box[way % 2 + 2]) // 2 + (half if way > 1 else -half)) for way in range(4)]
        for place, folder in enumerate((flat, *folders)):
            picture = Image.open(next(folder.glob(f'{name}.*'))).convert('RGB')
            if folder != flat:
                picture = laid(picture, Room(*seen[name]).rim, is_lower)
            whole.paste(picture.crop(part).resize((side - 2, side - 2), Image.NEAREST), (x + place * side, y + 20))
    whole.save(file, quality=92)


def bright(now, before, told):
    """What glows in a room: (how far, thing) for each group of tiles. With what glowed there `before` only what is new. What is told already
    with a name is left out."""
    far = {place: further(*lights) for place, lights in now.items()}
    if before is not None:
        far = {place: way for place, way in far.items() if way - further(*before.get(place, (0, 0))) >= WORSE}
    found = []
    for group in groups(place for place, way in far.items() if way >= GLOW):
        columns, rows = zip(*group)
        left, top, right, bottom = min(columns) * TILE, min(rows) * TILE, max(columns) * TILE + TILE, max(rows) * TILE + TILE
        if not any(meet((left - TILE, top - TILE, right + TILE, bottom + TILE), thing[1]) for thing in told):
            most = max(group, key=far.get)
            found.append((far[most], ('something', (left, top, right, bottom), *now[most], None, False)))
    return found


def make(here, was=None, floors=()):
    """Compares the pictures of rooms in a folder with the flat ones. With a folder of older ones it tells only what has become worse. Gives back lines
    to tell, and the sheet that shows these places."""
    now, before = everything(here, floors), everything(was, floors) if was else {}
    found = {way: {} for way in WAYS}
    for name, (things, glows) in now.items():
        old, glowed = before.get(name, (things, glows)) if was else ((), None)
        old, plain = {thing[:2]: judged(thing) for thing in old}, []
        for thing in things:
            way, far = judged(thing)
            way_before, far_before = old.get(thing[:2], (way, far) if was else ('', 0))
            if far >= MUCH and far - far_before * (way_before == way) >= WORSE:
                found[way].setdefault((name, thing[0]), []).append((far, thing))
                plain += [thing] * (way == 'plainer')
        some = bright(glows, glowed, plain)
        if some:
            found['bright'][name, ''] = some
    lines, shown = [f'{sum(len(things) for things, _ in now.values())} things in {len(now)} rooms beside the flat view' + ', and what this change has made worse' * bool(was)], []
    for way, text in WAYS.items():
        worst = sorted(((name, sorted(some, key=lambda one: -one[0])) for (name, _), some in found[way].items()), key=lambda one: -one[1][0][0])
        lines += [text] * bool(worst)
        for name, some in worst[:SHOWN]:
            what, box, there, much, same, _ = thing = some[0][1]
            shown.append((name, thing))
            lines.append(f'  {name.replace("-", ":"):6} {what} at {box[0]},{box[1]} of the picture: ' + (f'{same:.2f} of it is alike' if way == 'another' else f'{there:.0f} there, {much:.0f} here')
                         + f', and {len(some) - 1} more of them in this room' * (len(some) > 1))
        lines += [f'  and in {len(worst) - SHOWN} more places'] * (len(worst) > SHOWN)
    if not shown:
        return [f'{lines[0]}: nothing'], []
    file = BUILD / ('pairs/tell.jpg' if was else 'tell/tell.jpg')
    file.parent.mkdir(parents=True, exist_ok=True)
    sheet(shown, [folder for folder in (was, here) if folder], file)
    return lines, [file]


def main(floors, older=None):
    """The same for the game of today, and with the tree of an older one. Of all rooms the pictures of `world` are taken, which stay as long as nothing
    changes, and of some floors new ones. Gives back lines to tell, the sheet, and what went wrong."""
    folders, wrong = [], []
    for name, tree in (('rooms', ROOT), ('before', older)):
        if tree and floors:
            folders.append(BUILD / 'tell' / name)
            wrong += rooms.unfinished(rooms.gallery(floors, folders[-1], tree=tree))
        elif tree:
            folders.append(tree / 'build/world/rooms')
            wrong += world.areas(tree / 'build/world', tree)[1]
    return *make(*folders, floors=floors), wrong
