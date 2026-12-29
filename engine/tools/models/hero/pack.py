"""Writes the light model with its skeleton and all movements as one file that Blender and the game open: python pack.py HERO
game/models/heroes/HERO.glb (glTF 2.0: body, bones, movements), and beside it HERO-colour.png and HERO-shape.png, the pictures on its surface. Everything in it is ours."""
import importlib
import json
import multiprocessing
import pathlib
import shutil
import struct
import sys

import numpy as np

from bones import NAMES, PARENTS, weights
from faces import FACES
from light_show import OUT, Light
from moves import Moves
from ways import quaternion

TO = pathlib.Path(__file__).parents[4] / 'game/models/heroes'
FLOAT, SHORT, BYTE = 5126, 5123, 5121
MOVING = []  # whose movements the processes sample
Y_UP = np.array(((1, 0, 0), (0, 0, 1), (0, -1, 0)), float)  # glTF: y up, looking to z


class File:
    def __init__(self):
        self.data, self.doc = bytearray(), dict(asset=dict(version='2.0', generator='engine/tools/models/hero/pack.py'), accessors=[], bufferViews=[])

    def put(self, numbers, kind, of, target=None, normalized=False, bounds=False):
        numbers = np.ascontiguousarray(numbers, {FLOAT: '<f4', SHORT: '<u2', BYTE: 'u1'}[of])
        self.data += b'\0' * (-len(self.data) % 4)
        view = dict(buffer=0, byteOffset=len(self.data), byteLength=numbers.nbytes, **({'target': target} if target else {}))
        self.data += numbers.tobytes()
        self.doc['bufferViews'].append(view)
        flat = numbers.reshape(len(numbers), -1)
        self.doc['accessors'].append(dict(bufferView=len(self.doc['bufferViews']) - 1, componentType=of, count=len(numbers), type=kind, **({'normalized': True} if normalized else {}),
                                          **({'min': [float(v) for v in flat.min(axis=0)], 'max': [float(v) for v in flat.max(axis=0)]} if bounds else {})))
        return len(self.doc['accessors']) - 1

    def write(self, path):
        self.doc['buffers'] = [dict(byteLength=len(self.data))]
        text = json.dumps(self.doc, separators=(',', ':')).encode()
        text += b' ' * (-len(text) % 4)
        self.data += b'\0' * (-len(self.data) % 4)
        path.write_bytes(struct.pack('<4sII', b'glTF', 2, 28 + len(text) + len(self.data)) + struct.pack('<I4s', len(text), b'JSON') + text + struct.pack('<I4s', len(self.data), b'BIN\0') + self.data)


def split(light):
    """One corner for each place on the picture that it has there."""
    keys = np.column_stack([light.triangles.reshape(-1), np.round(light.on.reshape(-1, 2) * 65535).astype(np.int64), np.repeat(light.group, 3)])
    _, first, which = np.unique(keys, axis=0, return_index=True, return_inverse=True)
    return light.triangles.reshape(-1)[first], light.on.reshape(-1, 2)[first], which.reshape(-1, 3)


def mixed(rows, at):
    """Rows of numbers between those that there are."""
    first = np.clip(np.floor(at).astype(int), 0, len(rows) - 2)
    much = (at - first).reshape(-1, *[1] * (rows.ndim - 1))
    out = rows[first] * (1 - much) + rows[first + 1] * much
    return out / np.linalg.norm(out, axis=-1, keepdims=True) if rows.shape[-1] == 4 else out


def joints_of(q, t):
    """Where all joints are, from how each bone lies on the one before it."""
    x, y, z, w = np.moveaxis(q, -1, 0)
    turns = np.moveaxis(np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                                  [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]), (0, 1), (-2, -1))
    places = t.copy()
    for i, parent in enumerate(PARENTS):
        if parent >= 0:
            places[:, i] = places[:, parent] + (turns[:, parent] @ t[:, i, :, None])[..., 0]
            turns[:, i] = turns[:, parent] @ turns[:, i]
    return places


def fewer(q, t, sizes, close=.05):
    """Only the moments that the game needs to go from one to the next in a straight line with every joint less than `close` pixels from where it was: many where she is quick, few where she is slow."""
    count, there = len(q), joints_of(q, t)
    kept = np.zeros(count, bool)
    kept[[0, -1]] = True
    while True:
        at = np.flatnonzero(kept)
        parts = np.interp(np.arange(count), at, np.arange(len(at)))
        q_, t_, sizes_ = (mixed(v[at], parts) for v in (q, t, sizes))
        far = np.maximum(np.linalg.norm(joints_of(q_, t_) - there, axis=-1).max(axis=1) / close, np.abs(sizes_ - sizes).max(axis=1) / .01)
        far[at], far[np.isnan(far)] = 0, 99  # halfway round there is no way from one to the other
        if far.max() <= 1:
            return q[at], t[at], sizes[at], at / (count - 1)
        for first, last in zip(at[:-1], at[1:]):  # the worst one between each two of them
            worst = first + far[first:last].argmax()
            kept[worst] |= far[worst] > 1


def numbers_of(name):
    moves = MOVING[0]
    turns, places, large = moves.of(name)[:3]
    if moves.all[name].get('loop'):  # its first moment once more at the end
        turns, places, large = (np.concatenate([q, q[:1]]) for q in (turns, places, large))
    local = [moves.skeleton.local(r, t) for r, t in zip(turns, places)]
    r, t = np.array([q[0] for q in local]), np.array([q[1] for q in local])
    q = quaternion(Y_UP @ r @ Y_UP.T)
    for i in range(1, len(q)):
        q[i] *= np.where((q[i] * q[i - 1]).sum(axis=1) < 0, -1, 1)[:, None]
    return len(turns), *fewer(q, t @ Y_UP.T, np.asarray(large, float))


def main(hero):
    light, small, moves = Light(hero), Light(hero, True), Moves(hero)
    skeleton = moves.skeleton
    much = np.vstack([weights(skeleton, one) for one in (light, small)])
    # Small pictures take the parts whose names begin so.
    light.triangles, light.group = np.vstack([light.triangles, small.triangles + len(light.places)]), np.concatenate([light.group, small.group + len(light.names)])
    light.places, light.on, light.names = np.vstack([light.places, small.places]), np.vstack([light.on, small.on]), light.names + ['small ' + n for n in light.names]
    corner, on, triangles = split(light)
    file = File()
    doc = file.doc
    # The bones that a corner hangs on, the strongest first, in 255 parts. The game takes three of them.
    order = np.argsort(-much, axis=1)[:, :4]
    parts = np.take_along_axis(much, order, axis=1)
    parts[:, 3] = 0
    parts /= np.maximum(parts.sum(axis=1, keepdims=True), 1e-12)  # Blender can leave unused places outside every face.
    whole = np.floor(parts * 255 + .5).astype(int)
    whole[:, 0] += 255 - whole.sum(axis=1)
    shared = dict(POSITION=file.put(light.places[corner] @ Y_UP.T, 'VEC3', FLOAT, 34962, bounds=True), TEXCOORD_0=file.put(on, 'VEC2', FLOAT, 34962),
                  JOINTS_0=file.put(np.where(whole > 0, order, 0)[corner], 'VEC4', BYTE, 34962), WEIGHTS_0=file.put(whole[corner], 'VEC4', BYTE, 34962, normalized=True))
    # Each group a mesh of its own, so that one can take it off
    doc['meshes'], doc['nodes'], bones = [], [], len(NAMES)
    rest = skeleton.at_rest
    for i, name in enumerate(NAMES):
        at = rest[i] - (rest[PARENTS[i]] if PARENTS[i] >= 0 else 0)
        children = [j for j, p in enumerate(PARENTS) if p == i]
        doc['nodes'].append(dict(name=name, translation=[round(float(v), 5) for v in Y_UP @ at], **({'children': children} if children else {})))
    for i, name in enumerate(light.names):
        doc['meshes'].append(dict(name=name, primitives=[dict(attributes=shared, indices=file.put(triangles[light.group == i].reshape(-1), 'SCALAR', SHORT, 34963), material=0)]))
        doc['nodes'].append(dict(name=name, mesh=i, skin=0))
    back = np.tile(np.eye(4), (bones, 1, 1))
    back[:, :3, 3] = -rest @ Y_UP.T
    doc['skins'] = [dict(joints=list(range(bones)), skeleton=0, inverseBindMatrices=file.put(back.transpose(0, 2, 1).reshape(bones, 16), 'MAT4', FLOAT))]
    doc['scenes'], doc['scene'] = [dict(name=hero, nodes=[0, *range(bones, bones + len(small.names))])], 0
    doc['images'] = [dict(uri=f'{hero}-colour.png'), dict(uri=f'{hero}-shape.png')]
    doc['textures'], doc['samplers'] = [dict(source=0, sampler=0)], [dict(magFilter=9729, minFilter=9987)]
    doc['materials'] = [dict(name=hero, pbrMetallicRoughness=dict(baseColorTexture=dict(index=0), metallicFactor=0, roughnessFactor=1), doubleSided=True)]
    dyes, inks = getattr(importlib.import_module(f'{hero}_light'), 'DYES', []), skeleton.hero.MATTERS
    doc['extras'] = dict(dyes=[[list(inks[d['base']][:3]), *map(list, d['to'])] for d in dyes])
    if hasattr(skeleton.hero, 'SHARES'):
        doc['extras'].update(shares=skeleton.hero.SHARES)
    if hasattr(skeleton.hero, 'BOWS'):
        doc['extras'].update(bows=skeleton.hero.BOWS)
    if hero in FACES:
        doc['extras'].update(eyes=[[round(float(v), 4) for v in (*(Y_UP @ at), *(Y_UP @ way))] for at, way in skeleton.eyes(FACES[hero])])
    doc['animations'] = []
    MOVING.append(moves)
    with multiprocessing.get_context('fork').Pool(4) as pool:
        sampled = pool.map(numbers_of, moves.all, chunksize=1)
    for name, (count, q, t, large, moments) in zip(moves.all, sampled):
        times = file.put(moments * moves.all[name]['seconds'], 'SCALAR', FLOAT, bounds=True)
        channels, samplers = [], []

        def track(bone, path, numbers, kind):
            samplers.append(dict(input=times, output=file.put(numbers, kind, FLOAT)))
            channels.append(dict(sampler=len(samplers) - 1, target=dict(node=bone, path=path)))
        for i in range(bones):
            still = np.array(doc['nodes'][i]['translation'])
            if np.abs(q[:, i] - (0, 0, 0, 1)).max() > 1e-4:
                track(i, 'rotation', q[:, i], 'VEC4')
            if np.abs(t[:, i] - still).max() > .01:
                track(i, 'translation', t[:, i], 'VEC3')
        for bone, sizes in (('knife', large[:, 0]), ('root', large[:, 1]), ('crown', large[:, 2])):
            if np.abs(sizes - 1).max() > 1e-3:
                track(NAMES.index(bone), 'scale', np.repeat(sizes[:, None], 3, axis=1), 'VEC3')
        move = moves.all[name]
        doc['animations'].append(dict(name=name, channels=channels, samplers=samplers, extras=dict(loop=bool(move.get('loop')), ahead=round(move.get('ahead', 0) * move['seconds'], 3), look=move.get('look', 1), **({'holds': move['holds']} if 'holds' in move else {}), **({'faces': move['faces']} if 'faces' in move else {}))))
        print(f'{name}: {count} moments, {len(q)} kept, {len(channels)} tracks')
    TO.mkdir(parents=True, exist_ok=True)
    file.write(TO / f'{hero}.glb')
    for name in ('colour', 'shape'):
        shutil.copy(OUT / f'{hero}-{name}.png', TO / f'{hero}-{name}.png')
    print(f"{len(triangles)} triangles, {len(corner)} corners, {bones} bones, {(TO / f'{hero}.glb').stat().st_size // 1024} KB")


if __name__ == '__main__':
    main(sys.argv[1])
