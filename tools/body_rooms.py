"""Pictures of every body of the catalogue where it stands in the game (beyond.py bodies --rooms): as the flat view has it, which is the original's, as it
is today, and in the smallest quality, and with --films also two seconds of its motion. A dark room is lit for that, or one would see a lamp and nothing
else. They lie in build/bodies/rooms until somebody takes them again."""
import collections
import json
import math
import re
import shutil
import threading

import rooms
import tell
from body_places import begin
from shared import BUILD, build, everywhere, git, note_down, played

OUT = BUILD / 'bodies/rooms'
LOOKS = {'original': 0, 'today': 3, 'smallest': 1, 'film': 3}  # and their qualities
PICTURES = ('original', 'today', 'smallest')
FRAMES, EVERY = 40, 3                               # pictures of a film, and the steps from one to the next
AT_ONCE = {'film': 6}                               # as many bodies in one game: it ends after five minutes
SIZE, SIDE = (1280, 960), 288                       # of a picture of the game, and of the piece that is cut out of it
AROUND, LARGEST = 44, 100                           # so many pixels of the game to all sides of the middle, or more for a large body, but not for more of it than that
GONE = 12                                           # pixels of the game that something must have moved before the picture follows it
# What a picture shows at once, and how many of them a room has at most: chests that only come when somebody has solved it, and the switches, which are below pots
SHOWN = {'chest ': (6, ['oItem_Treasure:visible=0 visible 1']), 'thing oFloorSwitch': (40, ['oPot:visible=1 x -999', 'oPot:visible=1 visible 0'])}

NOTING = threading.Lock()


def name_of(kind):
    return kind['name'].replace('/', '-')


def size_of(kind):
    """The longer side of its drawing. A picture has no room for all of a wall."""
    return min(max(kind['states'][0]['drawing'][:2]), LARGEST)


def is_alive(kind):
    """What belongs to an enemy goes with it if one clears the room."""
    return any(str(state.get('object', state.get('sprite', ''))).startswith(('oEnemy', 'sEnemy')) for state in kind['states'])


def shown_at_once(kind):
    return [what for key, what in SHOWN.items() if kind['states'][0]['key'].startswith(key)]


def visit(job):
    """Takes a picture of each of these kinds on a floor of an adventure, in one quality, with the program of that commit"""
    seed, floor, day, look, kinds, commit = job
    folder, commands, shots, here = OUT / f'game-{seed}-{floor}-{look}-{name_of(kinds[0])}', begin(floor, day), [], None
    frames = FRAMES if look == 'film' else 1
    for at, kind in enumerate(kinds):
        _, _, room, x, y, _ = kind['at']
        step = rooms.FIRST + at * (rooms.EACH + (frames - 1) * EVERY)
        if room != here:
            commands += [f'{step} room {room}', f'{step} set global Level.Rooms.{room}.Lighting 0']
            here, calm = room, False
        if not is_alive(kind) and not calm:
            commands.append(f'{step + 1} clear')
            calm = True
        for many, what in shown_at_once(kind):
            commands += [f'{step + 2} set {one}' for one in what] * many
        commands += [f'{step + 2} near {x} {y} {20 + size_of(kind) // 2}', f'{step + rooms.SHOT} seen']
        shots.append([step + rooms.SHOT + frame * EVERY for frame in range(frames)])
    every = [step for steps in shots for step in steps]
    seen, made = read(played(folder, commands, every[-1] + 2, LOOKS[look], seed, f'{SIZE[0]}x{SIZE[1]}', every).stdout), []
    for steps, kind in zip(shots, kinds):
        files = [folder / f'shot_{step}.png' for step in steps]
        if steps[0] in seen and all(file.exists() for file in files):
            first, *others = [cut(file, kind, seen[steps[0]], look) for file in files]
            if others:
                first.save(OUT / f'{name_of(kind)}-{look}.webp', save_all=True, append_images=others, duration=EVERY * 1000 // 60, loop=0, quality=80)
            else:
                first.save(OUT / f'{name_of(kind)}-{look}.jpg', quality=88)
            made.append(kind)
    if len(made) == len(kinds):
        shutil.rmtree(folder)  # else its log says why
    with NOTING:
        notes = known()
        for kind in made:
            notes[kind['name']] = notes.get(kind['name'], {}) | {'at': kind['at'], look: commit}
        note_down(OUT / 'rooms.json', json.dumps(notes))
    return {(kind['name'], look) for kind in made}


def read(text):
    """What `seen` says, by its step: where in the room the picture begins, how much of a rim the camera shows, and which things are where"""
    found = {}
    for part in re.split(r'^\[stage\] (?=\d+ seen from )', text, flags=re.M)[1:]:
        step, left, top = map(int, re.match(r'(\d+) seen from (-?\d+),(-?\d+):', part).groups())
        begin, boxes, maps, _ = next(iter(tell.read(f'[stage] {part}').values()))
        found[step] = left, top, tell.Room(begin, [], maps).rim, boxes
    return found


def place_of(kind, seen):
    """The middle of a body in the flat picture. What runs has gone on since its room was counted."""
    left, top, _, boxes = seen
    here, names = (kind['at'][3] - left, kind['at'][4] - top), {state.get('object') for state in kind['states'] if is_alive(kind)}
    now = min((((a + c) / 2, (b + d) / 2) for name, a, b, c, d in boxes if name in names), key=lambda there: math.dist(there, here), default=here)
    return now if math.dist(now, here) > GONE else here


def cut(path, kind, seen, look):
    """The piece of a picture with the body in its middle, as large in every quality"""
    from PIL import Image
    rim, (x, y) = seen[2], place_of(kind, seen)
    around = max(AROUND, size_of(kind) * 1.1)
    picture = Image.open(path).convert('RGB')
    if look == 'original':
        across, down = SIZE[0] / tell.WIDE, SIZE[1] / tell.HIGH
        box = (x - around) * across, (y - around) * down, (x + around) * across, (y + around) * down
    else:  # what stands there reaches further up
        a, b, c, d, e, f, g, h = tell.way_back(SIZE, rim, 0)
        middle, foot = x * tell.FINE, (y - 4) * tell.FINE
        far = g * middle + h * foot + 1
        at, on, half = (a * middle + b * foot + c) / far, (d * middle + e * foot + f) / far, around * SIZE[1] / tell.HIGH / far
        box = at - half, on - half, at + half, on + half
    return picture.crop(tuple(map(round, box))).resize((SIDE, SIDE), Image.LANCZOS)


def take(kinds, looks=PICTURES):
    """Takes them again for these kinds. Gives back the names of those that have not come out."""
    build()
    OUT.mkdir(parents=True, exist_ok=True)
    places, jobs, commit = collections.defaultdict(list), [], git('log', '-1', '--format=%h of %cs')
    for kind in kinds:
        if kind['at']:
            seed, floor, *_, day = kind['at']
            places[seed, floor, day].append(kind)
    for where, there in places.items():
        there.sort(key=lambda kind: (kind['at'][2], not is_alive(kind), bool(shown_at_once(kind))))  # in every room last who needs something else to be gone
        for look in looks:
            most = AT_ONCE.get(look, len(there))
            jobs += [(*where, look, there[first:first + most], commit) for first in range(0, len(there), most)]
    made = set().union(*everywhere(visit, jobs))
    return sorted({kind['name'] for kind in kinds if kind['at'] and any((kind['name'], look) not in made for look in looks)})


def known():
    """The kinds that have pictures: {name: {"at": where, "today": of which commit, …}}"""
    notes = OUT / 'rooms.json'
    return json.loads(notes.read_text()) if notes.exists() else {}


def of(kind, notes):
    """What the page shows of that: where it was, and its pictures"""
    note = notes.get(kind['name'])
    return {'at': note['at'], 'rooms': {look: f'rooms/{name_of(kind)}-{look}.{"webp" if look == "film" else "jpg"}' for look in LOOKS if look in note}} if note else {}
