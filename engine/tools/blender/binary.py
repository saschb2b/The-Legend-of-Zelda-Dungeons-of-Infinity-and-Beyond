"""A small glTF 2 writer for the workshop. Coordinates here are glTF (Y up)."""
import json
import struct
from collections import defaultdict


def carving_palette():
    # The drawing stays in the room. One slot chooses a pair of its colours.
    # These shades make the boundaries between slots visible in Blender.
    return {f'carving-{i}': dict(matter='stone', colours=[colour], gloss=0)
               for i, colour in enumerate('aba394 e0ccad ab6961 72a7a5 434452 897161 647782 d4b271 7b8661 998681'.split())}


def chunk(kind, data, fill):
    data += fill * (-len(data) % 4)
    return struct.pack('<I4s', len(data), kind) + data


def write(path, palette, scenes, generator=None, extras=None):
    """Scenes contain named parts with an origin and faces. A face has a material
    name, its four corners in strip order, and optional surface information.
    A triangle repeats the last corner. Only the first scene opens by default.
    """
    doc = dict(asset=dict(version='2.0'), scene=0, scenes=[], nodes=[], meshes=[],
               materials=[], accessors=[], bufferViews=[])
    if extras:
        doc['extras'] = extras
    if generator:
        doc['asset']['generator'] = generator
    blob = bytearray()
    materials = {}

    def array(rows, indices=False, bounds=False):
        width = len(rows[0])
        pack = struct.Struct('<' + str(width) + ('H' if indices else 'f')).pack
        start = len(blob)
        for row in rows:
            blob.extend(pack(*row))
        view = dict(buffer=0, byteOffset=start, byteLength=len(blob) - start)
        blob.extend(bytes(-len(blob) % 4))
        acc = dict(bufferView=len(doc['bufferViews']), count=len(rows),
                   type=['', 'SCALAR', 'VEC2', 'VEC3', 'VEC4'][width], componentType=5123 if indices else 5126)
        if bounds:
            points = struct.iter_unpack('<3f', blob[start:])
            axes = list(zip(*points))
            acc.update(min=list(map(min, axes)), max=list(map(max, axes)))
        doc['bufferViews'].append(view)
        doc['accessors'].append(acc)
        return len(doc['accessors']) - 1

    def vertex(corner):
        # Deduplicate the values actually stored, including after a round trip.
        return tuple(struct.unpack('<%df' % len(v), struct.pack('<%df' % len(v), *v)) for v in corner)

    def material(name):
        if name not in materials:
            info = palette[name]
            rgb = bytes.fromhex(info['colours'][len(info['colours']) // 3])
            colour = [(v / 255) ** 2.2 for v in rgb] + [1]
            metal = info['matter'] in ('gold', 'iron', 'steel')
            pbr = dict(baseColorFactor=colour, metallicFactor=0.7 if metal else 0,
                       roughnessFactor=1 - 0.7 * min(1, info['gloss']))
            materials[name] = len(doc['materials'])
            doc['materials'].append(dict(name=name, pbrMetallicRoughness=pbr))
        return materials[name]

    for title, parts in scenes.items():
        scene = dict(name=title, nodes=[])
        doc['scenes'].append(scene)
        for name, (origin, faces) in parts.items():
            node = dict(name=name, translation=origin)
            scene['nodes'].append(len(doc['nodes']))
            doc['nodes'].append(node)
            if not faces:
                continue
            mesh = dict(name=name, primitives=[])
            node['mesh'] = len(doc['meshes'])
            doc['meshes'].append(mesh)
            groups = defaultdict(list)
            for paint, corners, finish in faces:
                groups[paint].append((corners, finish))
            for paint, group in groups.items():
                vertices, indices, surface = {}, [], []
                for corners, finish in group:
                    a, b, c, d = [vertices.setdefault(vertex(v), len(vertices)) for v in corners]
                    indices.extend([(a,), (c,), (b,), (c,), (d,), (b,)])
                    surface.extend((x,) for x in finish)
                attributes = {key: array(values, bounds=key == 'POSITION') for key, values in
                              zip(('POSITION', 'NORMAL', 'TEXCOORD_0', '_FINISH'), zip(*vertices))}
                primitive = dict(attributes=attributes, indices=array(indices, True), material=material(paint))
                if surface:
                    primitive['extras'] = dict(surface=array(surface))
                mesh['primitives'].append(primitive)
    doc['buffers'] = [dict(byteLength=len(blob))]
    data = chunk(b'JSON', json.dumps(doc, separators=(',', ':'), allow_nan=False).encode(), b' ')
    data += chunk(b'BIN\0', blob, b'\0')
    path.write_bytes(struct.pack('<4sII', b'glTF', 2, len(data) + 12) + data)


def check_meshes(doc, length):
    """Bound the allocations and traversal of Blender's regular importer."""
    def item(items, index):
        if type(index) is not int or not 0 <= index < len(items):
            raise ValueError('A part of the model is missing.')
        return items[index]

    def size(value):
        if type(value) is not int or not 0 <= value <= length:
            raise ValueError('Check the size of the exported mesh.')
        return value

    views = doc['bufferViews']
    for view in views:
        if ('uri' in view or view['buffer'] != 0 or
                size(view.get('byteOffset', 0)) + size(view['byteLength']) > length):
            raise ValueError('Keep all the mesh data inside one GLB.')
    for acc in doc['accessors']:
        view = item(views, acc['bufferView'])
        width = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}.get(acc['type'], 0)
        step = width * {5120: 1, 5121: 1, 5122: 2, 5123: 2, 5125: 4, 5126: 4}.get(acc['componentType'], 0)
        stride = size(view.get('byteStride', step))
        count = size(acc['count'])
        if ('sparse' in acc or not step or not step <= stride <= 252 or not 0 < count <= 72000 or
                size(acc.get('byteOffset', 0)) + (count - 1) * stride + step > view['byteLength']):
            raise ValueError('A piece of this mesh is missing or too large.')

    seen = set()
    left = 72000

    def visit(index, depth):
        nonlocal left
        node = item(doc['nodes'], index)
        if index in seen or depth > 32:
            raise ValueError('Give each object one parent and keep the hierarchy shallow.')
        seen.add(index)
        for child in node.get('children', []):
            visit(child, depth + 1)
        if 'mesh' in node:
            for prim in item(doc['meshes'], node['mesh'])['primitives']:
                if prim.get('mode', 4) != 4 or 'targets' in prim:
                    raise ValueError('Use a static mesh with faces.')
                positions = prim['attributes']['POSITION']
                left -= item(doc['accessors'], prim.get('indices', positions))['count']
                if left < 0:
                    raise ValueError('Reduce the number of triangles before saving.')

    for scene in doc['scenes']:
        for index in scene.get('nodes', []):
            visit(index, 0)
    if len(seen) != len(doc['nodes']):
        raise ValueError('Put all objects in a scene before exporting.')


def read(path):
    try:
        return read_glb(path)
    except (KeyError, IndexError, TypeError, RecursionError, struct.error, json.JSONDecodeError) as error:
        raise ValueError('Please save this model again as a complete GLB.') from error


def read_glb(path):
    """Read our own paired triangles without following any URL or loading an image."""
    if path.stat().st_size > 4 * 1024 * 1024:
        raise ValueError('This model is too large.')
    with path.open('rb') as file:
        data = file.read(4 * 1024 * 1024 + 1)
    if not 32 <= len(data) <= 4 * 1024 * 1024:
        raise ValueError('Open a complete workshop GLB.')
    magic, version, length, size, kind = struct.unpack_from('<4sIII4s', data)
    if (magic, version, length, kind) != (b'glTF', 2, len(data), b'JSON') or size > 262144:
        raise ValueError('Open a workshop GLB.')
    doc = json.loads(data[20:20 + size])
    if ('images' in doc or 'textures' in doc or 'extensionsUsed' in doc or 'extensionsRequired' in doc or
            len(doc['buffers']) != 1 or 'uri' in doc['buffers'][0]):
        raise ValueError('Please leave pictures and external files out of the model.')
    blob = memoryview(data)[28 + size:]
    if (size % 4 or len(blob) != doc['buffers'][0]['byteLength'] or
            struct.unpack_from('<I4s', data, 20 + size) != (len(blob), b'BIN\0')):
        raise ValueError('The binary part of this GLB is incomplete.')
    nodes = doc['nodes']
    if not 0 < len(doc['scenes']) <= 128 or not 0 < len(nodes) <= 128:
        raise ValueError('Check the number of parts and variants.')
    if 'surface' not in doc['meshes'][0]['primitives'][0].get('extras', {}):
        # The normal Blender importer handles hierarchies and split normals.
        # It may see only self-contained binary meshes.
        if 'animations' in doc or 'skins' in doc:
            raise ValueError('Use a static mesh without linked files.')
        check_meshes(doc, len(blob))
        return None
    seen = set()

    def values(index, width, short=False):
        a = doc['accessors'][index]
        view = doc['bufferViews'][a['bufferView']]
        fmt = struct.Struct('<' + str(width) + ('H' if short else 'f'))
        offset = view.get('byteOffset', 0)
        start = offset + a.get('byteOffset', 0)
        if not (view['buffer'] == 0 and 'byteStride' not in view and 'sparse' not in a and
                a['componentType'] == (5123 if short else 5126) and
                a['type'] == ['', 'SCALAR', 'VEC2', 'VEC3', 'VEC4'][width] and
                0 <= offset <= start and 0 < a['count'] <= 192000 and
                start + a['count'] * fmt.size <= offset + view['byteLength'] <= len(blob)):
            raise ValueError('A piece of this file is missing.')
        return lambda i: fmt.unpack_from(blob, start + i * fmt.size) if 0 <= i < a['count'] else ()

    scenes = {}
    left = 24000
    for scene in doc['scenes']:
        parts = scenes[scene['name']] = {}
        for node in scene['nodes']:
            if node in seen or not 0 <= node < len(nodes):
                raise ValueError('Every part must belong to one variant.')
            seen.add(node)
            part = nodes[node]
            rows = []
            parts[part['name']] = (part['translation'], rows)
            if 'mesh' not in part:
                continue
            primitives = doc['meshes'][part['mesh']]['primitives']
            if not 0 < len(primitives) <= 128:
                raise ValueError('Too many material groups.')
            for p in primitives:
                name = doc['materials'][p['material']]['name']
                attributes = [values(p['attributes'][key], width) for key, width in
                              [('POSITION', 3), ('NORMAL', 3), ('TEXCOORD_0', 2), ('_FINISH', 4)]
                              if key in p['attributes']]
                surface = values(p['extras']['surface'], 1)
                index = values(p['indices'], 1, True)
                count, rest = divmod(doc['accessors'][p['indices']]['count'], 6)
                if rest or p.get('mode', 4) != 4:
                    raise ValueError('Use pairs of triangles.')
                left -= count
                if left < 0:
                    raise ValueError('Too many faces in the file.')
                for i in range(count):
                    points = [tuple(a(index(i * 6 + n)[0]) for a in attributes) for n in (0, 2, 1, 4)]
                    rows.append((name, points, tuple(surface(i * 8 + n)[0] for n in range(8))))
    if len(seen) != len(nodes):
        raise ValueError('A part is missing from the scenes.')
    return scenes
