"""Transfer a catalogue state to binary glTF. The game reads the result back."""
import json
import math
import re
import sys
import tempfile
from pathlib import Path

import shared
from shared import BUILD, ROOT, Problem

sys.path.insert(0, str(ROOT / 'engine/tools/blender'))
import binary


def corner(line, pivot):
    x, z, y, colour, u, v = line.split()
    channels = int(colour).to_bytes(4, 'little')
    right, down = ((c - 128) / 127 for c in channels[:2])
    out = math.sqrt(max(0, 1 - right * right - down * down))
    normal = right, out, down
    # Retain exact corner colour bytes alongside the normal used in Blender.
    # A power of two preserves every bit of the drawing and wood coordinates.
    return (tuple(float(c) - d for c, d in zip((x, z, y), pivot)), tuple(a / math.hypot(*normal) for a in normal),
            (float(u) / 2048, float(v) / 2048), tuple(c / 255 for c in channels))


def capture(lines):
    paints = []
    palette = json.loads((ROOT / 'game/models/palette.json').read_text())
    scenes = {}
    total = 0
    for line in lines:
        kind, *args = line.split()
        if kind == 'paint':
            paint, matter, colour, swatch = line.split(maxsplit=1)[1].rsplit(maxsplit=3)
            paints.append(paint)
            palette.setdefault(paint, dict(matter=matter, colours=[colour], swatch=int(swatch), gloss=0))
            continue
        if kind != 'view':
            raise Problem('The catalogue returned an incomplete model.')
        part, seen, size, marks = args
        total += int(size)
        if total > 24000:
            raise Problem('This state exceeds 24,000 face pairs. Split it into smaller pieces.')
        pieces = scenes[part] = {}
        for _ in range(int(marks)):
            mark, *point = next(lines).split()
            pieces[mark] = (tuple(map(float, point)), [])
        for index in range(int(size)):
            row = next(lines).split()
            if row[0] != 'face':
                raise Problem('The catalogue returned an incomplete face.')
            pivot = tuple(map(float, row[3:]))
            _, faces = pieces.setdefault(row[2], (pivot, []))
            points = [corner(next(lines), pivot) for _ in range(4)]
            faces.append((paints[int(row[1])], points, (index, int(index >= int(seen)), 0, 0, 0, 0, 0, 0)))
    if not total:
        raise Problem('This state has no solid faces.')
    return palette, scenes


def command(given):
    if not re.fullmatch('[a-z0-9-]+/[a-z0-9-]+', given.thing) or given.state < 1:
        raise Problem('Use an area/name such as village/cabinet and a state starting at 1.')
    if given.action == 'proof':
        import model_proof
        return model_proof.proof(given.thing, given.base)
    area, name = given.thing.split('/')
    folder = BUILD / 'models' / area / name / str(given.state)
    target = folder / (name + '.glb')
    if given.action == 'check' and not target.is_file():
        raise Problem(f'Run model out first. There is no {target}.')
    shared.build(['model_tool'])
    call = [BUILD / 'model_tool', shared.original() / 'game.droid', BUILD / 'stage/beyond.pack', given.thing, given.state]
    if given.action == 'check':
        return shared.heavy([*call, target]).returncode
    folder.mkdir(parents=True, exist_ok=True)
    if given.thing == 'everywhere/pot' and given.state == 1:
        models = ROOT / 'game/models'
        with tempfile.TemporaryDirectory(dir=folder) as temp:
            path = Path(temp) / target.name
            path.write_bytes((models / area / target.name).read_bytes())
            if shared.heavy([*call, path]).returncode:
                raise Problem('The pot profile differs from its meshes. Your working file is unchanged.')
            shared.note_down(folder / 'palette.json', (models / 'palette.json').read_text())
            path.replace(target)
        print(target)
        return 0
    with tempfile.TemporaryDirectory(dir=folder) as temp:
        path = Path(temp) / target.name
        with tempfile.TemporaryFile(mode='w+') as stream:
            if shared.heavy(call, stdout=stream).returncode:
                raise Problem('The catalogue could not build that model.')
            stream.seek(0)
            palette, scenes = capture(stream)
        binary.write(path, palette, scenes)
        try:
            binary.read(path)
        except ValueError as error:
            raise Problem(str(error)) from error
        if shared.heavy([*call, path]).returncode:
            raise Problem('The export differs. Your working file is unchanged.')
        shared.note_down(folder / 'palette.json', json.dumps(palette, indent=2))
        path.replace(target)
    print(target)
    return 0
