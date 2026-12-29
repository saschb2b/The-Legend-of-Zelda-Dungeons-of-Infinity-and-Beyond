"""Tools of beyond.py that go through whole floors: pictures of every room, where a thing stands, what a picture costs, and whether the
view leaves the game alone."""
import random
import re
import shutil

from shared import BUILD, ROOT, Problem, build, everywhere, heavy, lock, original, played, slot, start_of

FLOORS = range(14)
FIRST, EACH, SHOT = 200, 60, 52  # the step in which the first room is entered, steps in each, and when its picture is taken
ROOMS_TWICE = 5  # of a floor
# The village looks different in some weeks of the year, and on 25 December the same seed makes other rooms. So nothing here is of today, or a check that
# runs past midnight finds mistakes that are none.
ORDINARY, FESTIVE = '1 day 5 10', '1 day 12 31 20'
VIEWS = {1: 'smallest', 2: 'light', 3: 'full'}
LIMITS = {'smallest': 17, 'light': 26, 'full': 85}  # reads of textures for a pixel of 640x480, on the mean of a floor (engine/docs/VIEW.md)
MORE = {'smallest': 0.5, 'light': 1.5, 'full': 6}  # that one change should add at most (docs/GUIDE.md, cost)


def errors(text):
    return [line for line in text.splitlines() if 'error' in line.lower()]


def small(path):
    from PIL import Image
    return Image.open(path).convert('RGB').resize((640, 480), Image.LANCZOS)


def sheet(names, new, old, file):
    """These pictures of rooms, FLOOR-ROOM, on one sheet, and with a folder of older ones that to the left of each."""
    from PIL import Image, ImageDraw
    wide, across = (1280, 2) if old else (640, 4)
    picture = Image.new('RGB', (across * wide, -(-len(names) // across) * 480), (90, 0, 90))
    draw = ImageDraw.Draw(picture)
    for i, name in enumerate(names):
        x, y = i % across * wide, i // across * 480
        for folder in filter(None, (old, new)):
            for path in folder.glob(f'{name}.*'):
                picture.paste(small(path), (x, y))
            x += 640
        draw.rectangle((x - 640, y, x - 588, y + 13), fill=(0, 0, 0))
        draw.text((x - 637, y + 1), name, fill=(255, 255, 0))
    picture.save(file, quality=92)


def gallery(floors, out=None, quality=3, seed=6, size='1280x960', clear=False, hud=False, kinds=False, against=None, tree=ROOT, ask=()):
    """A picture of every room of these floors, FLOOR-ROOM.png, and sheets of twelve. With `kinds` also kinds/FLOOR-ROOM.png, which says what
    everything on it is, for engine/tools/kinds.py. With each picture the game is asked these staging commands, and run-FLOOR/log.txt has its
    answers. Gives back lines that say how it went."""
    out = out or BUILD / 'gallery'
    (out / 'kinds').mkdir(parents=True, exist_ok=True)

    def floor(number):
        start = [ORDINARY, '1 safe', *([] if hud else ['1 bare']), *start_of(number)]
        folder = out / f'run-{number}'
        count = re.search(r'room \d+ of (\d+)', played(folder, [*start, f'{FIRST - 2} state'], FIRST, seed=seed, tree=tree).stdout)
        if not count:
            return [f'floor {number} did not begin, see {folder}/log.txt']
        rooms = range(int(count[1]))
        commands = [f'{FIRST + room * EACH} room {room}' for room in rooms]
        if clear:
            commands += [f'{FIRST + room * EACH + 1} clear' for room in rooms]
        shots = [FIRST + room * EACH + SHOT for room in rooms]
        commands += [f'{step} {words}' for step in shots for words in ask]
        done = played(folder, start + commands, shots[-1] + 2, quality, seed, size, shots, ['--kinds'] if kinds else (), tree)
        for old in [*out.glob(f'{number}-*.png'), *out.glob(f'kinds/{number}-*.png'), *out.glob(f'sheet-{number}-*.png')]:
            old.unlink()
        # Some floors have a room that was never built. The stage does not enter it, so its picture shows the one before.
        never = {int(room) for room in re.findall(r'no free floor in room (\d+)', done.stdout)}
        there = [room for room in rooms if room not in never and (folder / f'shot_{shots[room]}.png').exists()]
        for room in there:
            (folder / f'shot_{shots[room]}.png').replace(out / f'{number}-{room}.png')
            if kinds:
                (folder / f'kinds_{shots[room]}.png').replace(out / f'kinds/{number}-{room}.png')
        for first in range(0, len(there), 12):
            sheet([f'{number}-{room}' for room in there[first:first + 12]], out, against, out / f'sheet-{number}-{first // 12}.png')
        wrong = [line for line in errors(done.stdout) if 'no free floor in room' not in line]
        return [f'floor {number}: {len(there)} of {len(rooms) - len(never)} rooms' + (f', exit {done.returncode}' if done.returncode else ''), *wrong[:3]]

    return [line for told in everywhere(floor, floors or FLOORS) for line in told]


def unfinished(told):
    """What `gallery` says of floors of which a picture is missing. Nobody keeps such a gallery for later."""
    return [line for line in told if not re.fullmatch(r'floor \d+: (\d+) of \1 rooms', line)]


def find(word, floors, seed=6):
    """Which rooms of the floors have an object, or are of a kind like dark or shop, as scene.py's --at counts them."""
    is_object = re.match('o[A-Z]', word)

    def floor(number):
        text = played(BUILD / f'find/{number}', [ORDINARY, *start_of(number), *(f'{step} rooms {word if is_object else ""}' for step in (FIRST, FIRST + 2))], FIRST + 4, seed=seed).stdout
        wrong = re.search(r'error: .*', text)
        told = re.findall(rf'\] {FIRST + 2} rooms(.*)', text)
        if wrong or not told:
            raise Problem(wrong[0] if wrong else f'floor {number} did not begin, see build/find/{number}/log.txt')
        if not is_object:
            return number, [f'{room} ({words.strip()})' if words.strip() != word else room for room, words in kinds_of(told[0]) if word in words.split()]
        numbers = [int(room) for room in told[0].split(' have')[0].split()]
        return number, [f'{room}' + (f' ({numbers.count(room)})' if numbers.count(room) > 1 else '') for room in sorted(set(numbers)) if room >= 0]

    return [f'floor {number}: rooms {", ".join(rooms)}' for number, rooms in everywhere(floor, floors or FLOORS) if rooms] or [f'no {word} on these floors']


def kinds_of(told):
    """(room, its kinds) out of what the stage says about a floor: ", 3 dark exit north, 5 shop"."""
    return re.findall(r', (\d+)((?: [^\s,]+)+)', told)


def random_buttons(floor, steps, delay=0):
    dice, found, at = random.Random(floor), [], 230 + delay
    while at < steps:
        button, longest = dice.choice([(12, 40), (13, 40), (14, 40), (15, 40), (0, 6), (0, 6), (1, 6), (2, 6)])
        end = at + dice.randint(4, longest)
        found.append(f'{at}:{button}:{end}')
        at = end + dice.randint(0, 8)
    return ','.join(found)


def random_fingers(floor, steps):
    """Two thumbs on the buttons of a phone held across, and now and then a finger somewhere else."""
    dice, found = random.Random(floor), []
    for left, right in ((0, 620), (1780, 2399)):
        at = 230
        while at < steps:
            end = at + dice.randint(4, 40)
            x, y = (dice.randint(0, 2399), dice.randint(0, 1079)) if dice.random() < 0.1 else (dice.randint(left, right), dice.randint(480, 1079))
            # Nobody presses BAG in the upper corner, nor its button in the other games: from cell to cell one goes another way in each view
            if x < 2080 or y > 200:
                found.append(f'{at}:{x}:{y}:{end}')
            at = end + dice.randint(1, 12)
    return ','.join(found)


PHONE, EVENING = ' on a phone', ' on the last evening of the year'


def crossings(floor, doors):
    if not floor or not doors:
        return [], 0
    commands = ['220 safe', f'220 room {floor % 13}']
    for at in range(220, 220 + doors * 110, 110):
        commands += [f'{at + 1} clear', f'{at + 2} doors 0', f'{at + 3} leave 12']
    return [*commands, f'{220 + doors * 110} safe 0'], doors * 110


def same(floors, steps=1200, qualities=(1, 2, 3), doors=4, day=None):
    """Plays the floors with random buttons, in the flat view and in each quality of the other one, and compares what the game says about
    itself every 20 steps. On the first floor and in the village random fingers play on a phone as well, and the forest and the village are
    also played on the last evening of the year. Gives back the number of games, and what is wrong."""
    def play(job):
        floor, how, quality = job
        phone = how == PHONE
        gifts = [f'205 give {gift}' for gift in ('oItem_Bombs 0 10', 'oItem_Bow 0', 'oItem_Arrows 0 20')]
        route, delay = crossings(floor, 0 if phone else doors)
        date = f'1 day {day}' if day else FESTIVE if how == EVENING else ORDINARY
        commands = [date, *start_of(floor), *gifts, *route, *(f'{step} state' for step in range(220, steps + delay, 20))]
        hands = ['--touch', '3', '--fingers', random_fingers(floor, steps)] if phone else ['--input', random_buttons(floor, steps + delay, delay)]
        if quality in (1, 2):
            hands += ['--every', '3']
        done = played(BUILD / f'same/{floor}_{quality}{how.replace(" ", "_")}', commands, steps + delay, quality, floor + 1, '2400x1080' if phone else '640x480', more=['--strict', *hands])
        return job, done.returncode, [line for line in done.stdout.splitlines() if not line.startswith('Input:')]

    if doors < 0 or steps <= 230:
        raise Problem('Use at least 231 steps and a non-negative number of doors.')
    if day and not re.fullmatch(r'\d+ \d+( \d+)?', day):
        raise Problem('Use a month, day and optional hour, like "12 31 20".')
    floors, wrong = list(dict.fromkeys(floors or FLOORS)), []
    jobs = [(floor, '', quality) for floor in floors for quality in dict.fromkeys((0, *qualities))]  # each in a folder of its own
    jobs += [(floor, how, quality) for how, some in ((PHONE, (1, 6)), (EVENING, (0, 6))) for floor in floors if floor in some and not (day and how == EVENING) for quality in (0, max(qualities))]
    got = {job: (code, told) for job, code, told in everywhere(play, jobs)}
    for (floor, how, quality), (code, told) in got.items():
        name, flat = f'floor {floor}{how}', got[floor, how, 0][1]
        if code:
            wrong.append('\n  '.join([f'{name}, quality {quality}: exit {code}', *told[-3:]]))
        if told != flat:
            first = next((pair for pair in zip(flat, told) if pair[0] != pair[1]), ('', 'one says more'))
            wrong.append(f'{name}, quality {quality} differs:\n  flat {first[0][:200]}\n  view {first[1][:200]}')
    return len(got), wrong


def twice(floors=(), quality=3):
    """Plays the first rooms of these floors two times and compares the pictures. Nothing in a scene is left to chance, so they are the same to
    the last pixel, unless a shader or the program reads a value that nobody has set. Gives back how many pictures there are, and what differs."""
    from PIL import Image, ImageChops
    steps = [FIRST + room * EACH + SHOT for room in range(ROOMS_TWICE)]

    def play(job):
        floor, turn = job
        folder = BUILD / f'twice/{floor}-{turn}'
        commands = [ORDINARY, *start_of(floor), *(f'{step - SHOT} room {room}' for room, step in enumerate(steps))]
        played(folder, commands, steps[-1] + 2, quality, shots=steps)
        return floor, folder

    floors, folders, wrong, count = list(floors or (0, 1, 3, 6, 7, 10)), {}, [], 0
    for floor, folder in everywhere(play, [(floor, turn) for floor in floors for turn in (1, 2)]):
        folders.setdefault(floor, []).append(folder)
    for floor, (one, other) in folders.items():
        for room, step in enumerate(steps):
            pictures = [folder / f'shot_{step}.png' for folder in (one, other)]
            if not all(picture.exists() for picture in pictures):
                wrong.append(f'floor {floor}, room {room}: there is no picture, see {one}/log.txt')
                continue
            count += 1
            first, second = (Image.open(picture).convert('RGB') for picture in pictures)
            red, green, blue = ImageChops.difference(first, second).split()
            other_ones = ImageChops.lighter(ImageChops.lighter(red, green), blue).point(lambda value: 255 if value else 0)
            pixels = other_ones.histogram()[255]
            if pixels:
                marked = BUILD / f'twice/{floor}-{room}.png'
                second.paste((255, 0, 255), mask=other_ones)
                second.save(marked)
                wrong.append(f'floor {floor}, room {room}: {pixels} pixels differ from one time to the next, marked in {marked}')
    return count, wrong


def rules():
    """What the interface over the picture has to keep to and a program can tell (engine/tools/stage/scripts/NovaUICheck.gml), on the first
    floor and among the people of the village. Gives back how many rules there are, and what breaks them."""
    def floor(number):
        folder = BUILD / f'rules/{number}'
        text = played(folder, [ORDINARY, *start_of(number), '215 call NovaUI_Check'], 217, seed=6).stdout
        count = re.search(r'\[check\] (\d+) rules', text)
        wrong = [f'floor {number}: {line[8:]}' for line in text.splitlines() if line.startswith('[check] ') and ' instead of ' in line] + errors(text)
        return int(count[1]) if count else 0, wrong if count or wrong else [f'floor {number} did not say anything, see {folder}/log.txt']

    told = everywhere(floor, (1, 6))
    return sum(count for count, _ in told), [line for _, wrong in told for line in wrong]


def frame(floor, tree, *words):
    """What the test of a picture says about a floor, and its exit code."""
    folder = tree / f'build/cost/{floor}'
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    call = [tree / 'build/test_view_frame', original(), folder, floor, 640, 480, tree / 'build/stage/beyond.pack', *words]
    done = heavy(call, capture=True, environment={'SDL_VIDEODRIVER': 'offscreen'})
    return done.stdout, done.returncode


def frame_before(floor, tree):
    """The same of an older program, which never changes, so it is measured once for everybody, unless something has ended it early."""
    kept = tree / f'build/cost/{floor}.txt'
    with slot(), lock('before-cost'):  # who has the lock never waits for a place
        if kept.exists():
            return kept.read_text()
        text, _ = frame(floor, tree)
        if len(reads_of(text)) == len(LIMITS):
            kept.write_text(text)
    return text


def reads_of(text):
    """Quality: reads, out of the lines of that test."""
    return {name: float(reads) for name, reads in re.findall(r'^(\w+) .*?([\d.]+) reads', text, re.M) if name in LIMITS}


def rooms_of(text):
    """Quality: milliseconds of the processor that a room takes in the mean when it is built at once, out of the same lines."""
    return {name: float(time) for name, time in re.findall(r'^(\w+) .*? A new room: ([\d.]+) ms', text, re.M) if name in LIMITS}


def cost(floors, shaders=False, older=None):
    """What a picture asks of the graphics chip at 640x480, and with the tree of an older program how much of that is new. Gives back the lines
    of the test, what is above the limits, and what is more than one change should add."""
    for tree in filter(None, (older, ROOT)):
        build(['test_view_frame'], tree=tree)
    told, above, more = [], [], []
    for floor in floors or ('title', 0, 1, 6, 10):
        old = frame_before(floor, older) if older else ''
        text, code = frame(floor, ROOT, *(['shaders'] if shaders else []))
        lines, was, now = [line for line in text.splitlines() if not re.match(r'\[|Input|\s*$', line)], reads_of(old), reads_of(text)
        place = floor if floor == 'title' else f'floor {floor}'
        told += [place, *('  ' + line for line in lines if 'checks' not in line or code)]
        if code:
            above += [f'{place}: {line}' for line in lines if line.startswith('WRONG')] or [f'{place}: the test ended with {code}: ' + ' '.join(lines[-1:])]
        above += [f'{place}: {reads} reads in the quality "{name}", the limit is {LIMITS[name]}' for name, reads in now.items() if reads > LIMITS[name]]
        if was:
            for unit, one, other in (('reads', was, now), ('ms for a new room', rooms_of(old), rooms_of(text))):
                both = [f'{name} {one[name]} ({other[name] - one[name]:+.1f})' for name in other if name in one]
                if both:
                    told.append(f'  {unit} before the change: ' + ', '.join(both))
            more += [f'{place}: {now[name] - was[name]:+.1f} reads in the quality "{name}", one change should add at most {MORE[name]}'
                     for name in now if name in was and now[name] - was[name] > MORE[name] + 0.05]
    return told, above, more
