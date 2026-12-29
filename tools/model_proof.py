"""Check that replacing a model left its faces and the pictures of its room unchanged."""
import math
import re
import tempfile

import before
import bodies
import body_places
from shared import BUILD, ROOT, Problem, build, everywhere, heavy, original, played


def states(tree, name):
    """Compare the paints used by a face, independent of palette order and unused entries."""
    found = []
    while True:
        call = [tree / 'build/model_tool', original() / 'game.droid', tree / 'build/stage/beyond.pack', name, len(found) + 1]
        with tempfile.TemporaryFile(mode='w+') as output, tempfile.TemporaryFile(mode='w+') as notes:
            result = heavy(call, stdout=output, stderr=notes)
            notes.seek(0)
            text = notes.read()
            labels = re.findall(r'^\d+ .+$', text, re.M)
            if result.returncode or len(labels) <= len(found):
                raise Problem(f'Cannot read {name}: {text[-400:]}')
            output.seek(0)
            paints, rows, views = [], [], set()
            for line in output:
                if line.startswith('paint '):
                    paints.append(line.rsplit(None, 3)[1:])
                elif line.startswith('face '):
                    _, paint, rest = line.split(' ', 2)
                    rows.append((paints[int(paint)], rest))
                else:
                    if line.startswith('view '):
                        views.add(line.split()[1])
                    rows.append(' '.join('0' if word == '-0' else word for word in line.split()))
            if views != {'above', 'above.light', 'body', 'body.light'}:
                raise Problem(f'Incomplete model for {name}.')
            found.append((labels[len(found)], rows))
            if len(found) == len(labels):
                return found


def picture(tree, folder, name, models, route, quality, turn=None):
    seed, floor, room, x, y, day = route
    commands = [*body_places.begin(floor, day), f'3 set global NovaCamera {int(turn is not None)}', f'200 room {room}',
                f'200 set global Level.Rooms.{room}.Lighting 0', '201 clear', f'204 near {x} {y + 48} 0', '208 face up', '250 keep', '250 things']
    if turn is not None:
        commands += [f'210 set global NovaThirdTurn {turn}', '210 set global NovaThirdDown 21']
    done = played(folder, commands, 254, quality, seed, '640x480' if quality < 3 else '1280x960', shots=[252], more=['--strict'], tree=tree)
    position = re.search(r'\[stage\] 204 at ([-.\d]+),([-.\d]+)', done.stdout)
    present = body_places.standing(models, body_places.read(done.stdout), floor)
    shot = folder / 'shot_252.png'
    if done.returncode or not shot.exists() or not position or (name, x, y) not in present.get(room, ()):
        raise Problem(f'Could not verify {name} in room {room}. See {folder}/log.txt')
    return shot, round(math.degrees(math.atan2(x - float(position[1]), float(position[2]) - y))) % 360


def proof(name, base):
    from PIL import Image, ImageChops
    old = before.files(base)
    for tree in (old, ROOT):
        build(['beyond', 'model_tool'], tree=tree)
    models = bodies.listed()['bodies']
    route = body_places.places(models)[1].get(name)
    if not route:
        raise Problem(f'No known room for {name}.')
    older, now = states(old, name), states(ROOT, name)
    print(f'{name}, states: {len(now)}, draws {"match" if older == now else "differ"}')

    def check(quality):
        images = []
        for side, tree in (('before', old), ('now', ROOT)):
            folder = BUILD / 'model-proof' / name / str(quality) / side
            above, turn = picture(tree, folder / 'above', name, models, route, quality)
            behind, _ = picture(tree, folder / 'behind', name, models, route, quality, turn)
            images.append((above, behind))
        changed = []
        for a, b in zip(*images):
            with Image.open(a) as first, Image.open(b) as second:
                if first.size != second.size or ImageChops.difference(first.convert('RGB'), second.convert('RGB')).getbbox():
                    changed.append(str(b))
        return changed

    differences = [path for group in everywhere(check, range(1, 5)) for path in group]
    print(f'{len(differences)} of 8 room pictures differ', *differences, sep='\n')
    return bool(differences or older != now)
