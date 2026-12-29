"""Run python3 engine/tests/model_workshop.py [blender] for a real save and reopen."""
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile


def document(path):
    data = path.read_bytes()
    size = struct.unpack_from('<I', data, 12)[0]
    return json.loads(data[20:20 + size])


def old_drawing_nodes(path):
    # Older workshop exports accidentally included the image guides as empty nodes.
    data = path.read_bytes()
    old_size = struct.unpack_from('<I', data, 12)[0]
    doc = document(path)
    for name in ('Drawing', 'Drawing.001'):
        doc['scenes'][0]['nodes'].append(len(doc['nodes']))
        doc['nodes'].append({'name': name})
    text = json.dumps(doc).encode()
    text += b' ' * (-len(text) % 4)
    path.write_bytes(data[:8] + struct.pack('<II', len(data) - old_size + len(text), len(text)) +
                     data[16:20] + text + data[20 + old_size:])


def seams(join_points):
    # Keep both the hard edge and the colour boundary on two connected triangles.
    import bpy
    mesh = bpy.data.meshes.new('seam check')
    mesh.from_pydata([(0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 0), (0, 1, 0), (0, 0, 1)], [], [(0, 1, 2), (3, 4, 5)])
    mesh.update()
    colours = mesh.color_attributes.new(name='Colour', type='FLOAT_COLOR', domain='POINT')
    for i, value in enumerate(colours.data):
        value.color = (1, 0, 0, 1) if i < 3 else (0, 1, 0, 1)
    for polygon in mesh.polygons:
        polygon.use_smooth = True
    mesh.normals_split_custom_set([(0, 0, 1)] * 3 + [(1, 0, 0)] * 3)
    join_points(mesh)
    assert len(mesh.vertices) == 4
    for polygon in mesh.polygons:
        for i in polygon.loop_indices:
            assert mesh.corner_normals[i].vector.dot(polygon.normal) > .999
            assert mesh.color_attributes['Colour'].data[i].color[polygon.index] > .999
    bpy.data.meshes.remove(mesh)


def edit(action, path):
    import bpy
    scene = bpy.context.scene
    lid = scene.objects['lid']
    folder = path.parent
    expected = document(folder / 'fresh.glb')
    names = sorted(n['name'] for n in expected['nodes'])
    parts = sorted(obj.name for obj in scene.objects if obj.type == 'MESH' or
                   obj.type == 'EMPTY' and obj.empty_display_type != 'IMAGE')
    assert parts == names, parts
    assert scene.objects['hinge'].hide_get() and scene.objects['light'].hide_get()
    assert sum(o.name.startswith('Drawing') for o in scene.objects) == 1
    vertices = lid.data.vertices
    assert len(vertices) == len(set(tuple(v.co) for v in vertices)) == 596, len(vertices)
    assert lid.data.has_custom_normals
    height = lid.dimensions.z
    if action == 'scale':
        (folder / 'height.txt').write_text(str(height))
        lid.scale.z *= 1.2
    else:
        first = float((folder / 'height.txt').read_text())
        factor = 1.2 if action == 'again' else 1.44
        assert abs(height / first - factor) < .001, (height, first)
        if action == 'again':
            lid.scale.z *= 1.2
        if action == 'mesh':
            vertices[0].co.x += .01  # take the ordinary, split-normal GLB path
    assert bpy.ops.object.save_to_game() == {'FINISHED'}
    doc = document(path)
    assert sorted(n['name'] for n in doc['nodes']) == names
    assert 'images' not in doc
    if action in ('scale', 'again'):
        assert 'surface' in doc['meshes'][0]['primitives'][0]['extras']
        shutil.copyfile(path, folder / (action + '.glb'))
    print(action, 'passed with', len(vertices), 'lid points and', len(parts), 'parts')


def edit_pot(workshop, path, reopen):
    import bpy
    body = bpy.data.objects['body']
    points = bpy.data.objects['Profile'].data.vertices
    assert len(points) == 29
    original = path.read_bytes()
    workshop['save']()
    assert path.read_bytes() == original
    if reopen:
        assert abs(points[0].co.x - 3.9 * .9) < .0001
        return
    for scale in [(1, .8, 1), (1.3, 1.3, 1)]:
        body.scale = scale
        try:
            workshop['save']()
        except ValueError:
            assert path.read_bytes() == original
        else:
            raise AssertionError('The pot must stay round and fit its plate.')
    body.scale = (.9, .9, 1.18)
    points[0].co.x += .3
    workshop['save']()
    doc = document(path)
    assert 'images' not in doc and len(doc['nodes']) == 4
    assert abs(doc['extras']['middle'] - 5.2 * 1.18) < .0001
    assert abs(doc['extras']['profile'][0][1] - 3.9 * .9) < .0001


def run(folder, blender):
    root = Path(__file__).resolve().parents[2]
    models = root / 'game/models'
    path = folder / 'chest.glb'
    shutil.copyfile(models / 'everywhere/chest.glb', path)
    shutil.copyfile(path, folder / 'fresh.glb')
    shutil.copyfile(models / 'palette.json', folder / 'palette.json')
    for action in ('scale', 'again', 'mesh', 'reopen', 'legacy'):
        if action == 'legacy':
            old_drawing_nodes(path)
        subprocess.run([blender, '-b', '--factory-startup', '--disable-autoexec', '-t', '2',
                        '--python-exit-code', '1', '--python-expr',
                        'import bpy; pic = bpy.data.images.new("Guide", 4, 4); pic.filepath_raw = ' +
                        repr(str(path.with_suffix('.png'))) + '; pic.file_format = "PNG"; pic.save()',
                        '--python', Path(__file__).resolve(), '--', path, action], check=True)

    path = folder / 'pot.glb'
    shutil.copyfile(models / 'everywhere/pot.glb', path)
    for action in ('shape', 'reopen'):
        subprocess.run([blender, '-b', '--factory-startup', '--disable-autoexec', '-t', '2',
                        '--python-exit-code', '1', '--python', Path(__file__).resolve(), '--', path, action], check=True)


if __name__ == '__main__':
    if '--' in sys.argv:
        import runpy
        workshop = runpy.run_path(str(Path(__file__).resolve().parents[1] / 'tools/blender/workshop.py'))
        path = Path(sys.argv[-2])
        if path.stem == 'pot':
            edit_pot(workshop, path, sys.argv[-1] == 'reopen')
        else:
            seams(workshop['join_points'])
            edit(sys.argv[-1], path)
    else:
        with tempfile.TemporaryDirectory() as work:
            run(Path(work), sys.argv[1] if len(sys.argv) > 1 else 'blender')
