"""Write a complete editable carving, including the sides hidden in the overhead view."""
import hashlib
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'blender'))
import binary


def normal(pair):
    x, y = (v / 127 for v in pair)
    z = 1 - abs(x) - abs(y)
    if z < 0:
        x, y = math.copysign(1 - abs(y), x), math.copysign(1 - abs(x), y)
    length = math.hypot(x, y, z)
    return x / length, -y / length, z / length


def write(path, grades, views, halves, scripts):
    palette = binary.carving_palette()
    scenes = {}
    for grade, title in zip(grades, ('body', 'body.light'), strict=True):
        parts = scenes[title] = {}
        pairs = []
        parts[title] = ((0, 0, 0), pairs)
        count = len(grade['quads'])
        ranks = [[i] + [-1] * 7 for i in range(count * halves)]
        for view, (direction, order) in enumerate(zip(views, grade['orders'], strict=True)):
            x, y, z = direction
            for other in range(halves):
                slot = view * halves + other
                if title == 'body':
                    parts[f'view-{slot}'] = (((-x if other else x), -y, z), [])
                for rank, face in enumerate(order):
                    index = (face + other * count) % len(ranks)
                    ranks[index][1 + slot] = rank
        for sign, order in [(1, (0, 1, 3, 2)), (-1, (0, 3, 1, 2))][:halves]:
            vertices = []
            for p, n, light, tone in zip(grade['places'], grade['ways'], grade['open'], grade['tone'], strict=True):
                x, y, z = p
                a, b, c = normal(n)
                vertices.append(((sign * x, -y, z), (sign * a, b, c), (0, 0), (light, tone, 0, 0)))
            for quad, paint in zip(grade['quads'], grade['paints'], strict=True):
                pairs.append((f'carving-{paint}', [vertices[quad[i]] for i in order], ranks[len(pairs)]))
    stamp = hashlib.sha256(b''.join(Path(p).read_bytes().replace(b'\r', b'') for p in (*scripts, __file__)))
    path.parent.mkdir(parents=True, exist_ok=True)
    binary.write(path, palette, scenes, generator='Carving ' + stamp.hexdigest()[:16])
    return path.stat().st_size
