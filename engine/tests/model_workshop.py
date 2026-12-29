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


def run(folder, blender):
    root = Path(__file__).resolve().parents[2]
    models = root / 'game/models'
    tool = root / 'engine/tools/blender/workshop.py'
    path = folder / 'chest.glb'
    shutil.copyfile(models / 'everywhere/chest.glb', path)
    shutil.copyfile(path, folder / 'fresh.glb')
    shutil.copyfile(models / 'palette.json', folder / 'palette.json')
    for action in ('scale', 'again', 'mesh', 'reopen'):
        subprocess.run([blender, '-b', '--factory-startup', '--disable-autoexec', '-t', '2',
                        '--python-exit-code', '1', '--python-expr',
                        'import bpy; pic = bpy.data.images.new("Guide", 4, 4); pic.filepath_raw = ' +
                        repr(str(path.with_suffix('.png'))) + '; pic.file_format = "PNG"; pic.save()',
                        '--python', tool, '--python', Path(__file__).resolve(), '--', path, action], check=True)


if __name__ == '__main__':
    if '--' in sys.argv:
        edit(sys.argv[-1], Path(sys.argv[-2]))
    else:
        with tempfile.TemporaryDirectory() as work:
            run(Path(work), sys.argv[1] if len(sys.argv) > 1 else 'blender')
