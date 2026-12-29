"""blender --factory-startup --disable-autoexec --python workshop.py -- PATH.glb

Open an original carving as joined quads or an edited GLB as Blender sees
it. Export evaluated geometry while leaving modifiers and the drawing in
the artist's scene. Keep the optional finish if nothing has changed.
"""
import json
import math
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import binary

path = Path(sys.argv[sys.argv.index('--') + 1]).resolve()
if path.suffix.lower() != '.glb':
    raise ValueError('Choose the GLB saved by the game.')
palette_path = path.with_name('palette.json')
if not palette_path.exists():
    palette_path = path.parent.parent / 'palette.json'
palette = json.loads(palette_path.read_text(encoding='utf-8'))
try:
    source = binary.read(path)
except (ValueError, OSError) as error:
    if not bpy.app.background:
        message = str(error)
        bpy.context.window_manager.popup_menu(
            lambda menu, context: menu.layout.label(text=message),
            title='Model workshop', icon='ERROR')
    raise
objects = {}
materials = {}
original = path.read_bytes()
chest = path.stem in ('chest', 'golden-chest', 'large-chest', 'ribbon-chest', 'red-present', 'green-present')
drawn = {'block': 'sItem_TreasureBlock', 'pot': 'pot', 'torch': 'sTorch', 'spiked-block': 'sSpikeBlock'}.get(path.stem, '')
tiled = any(palette.get(name, {}).get('drawing') == 'tile'
            for parts in (source or {}).values() for _, faces in parts.values() for name, _, _ in faces)
needs_lock = chest and not path.stem.endswith('present')


def blender(p):
    return Vector((p[0], -p[2], p[1]))


def build(collection, name, origin, faces):
    mesh = None
    if faces:
        mesh = bpy.data.meshes.new(name)
        points, polygons, keep, normals, pixels = {}, [], [], [], []
        for i, (paint, corners, _) in enumerate(faces):
            poly, directions, uv = [], [], []
            for n in (0, 2, 3, 1):
                at = points.setdefault(corners[n][0], len(points))
                if at not in poly:
                    poly.append(at)
                    directions.append(blender(corners[n][1]))
                    if drawn or tiled:
                        u, v = corners[n][2]
                        uv.append((u, 1 - v))
            if len(poly) >= 3:
                keep.append(i)
                polygons.append(poly)
                normals.extend(directions)
                pixels.extend(uv)
        mesh.from_pydata([blender(p) for p in points], [], polygons)
        mesh.update()
        mesh.normals_split_custom_set(normals)
        if pixels:
            layer = mesh.uv_layers.new(name='Drawing')
            for loop, point in zip(layer.data, pixels):
                loop.uv = point
        for mat in materials.values():
            mesh.materials.append(mat)
        slots = list(materials)
        for poly, i in zip(mesh.polygons, keep):
            poly.material_index = slots.index(faces[i][0])
    obj = bpy.data.objects.new(name, mesh)
    obj.location = blender(origin)
    collection.objects.link(obj)
    objects[name] = obj
    if not mesh:
        obj.empty_display_size = 0.6
        obj.hide_set(True)


def join_points(mesh):
    """glTF splits a point at every material and normal seam. Keep the seams on loops."""
    first = {}
    pairs = []
    for v in mesh.vertices:
        other = first.setdefault(tuple(v.co), v.index)
        if other != v.index:
            pairs.append((v.index, other))
    if not pairs:
        return
    # Carry every loop's normal through the weld, even if the operation
    # renumbers loops. UVs and existing corner colours already travel with it.
    normals = [n.vector.copy() for n in mesh.corner_normals]
    name = mesh.attributes.new('workshop-normal', 'FLOAT_VECTOR', 'CORNER').name
    for target, n in zip(mesh.attributes[name].data, normals):
        target.vector = n
    for colour in list(mesh.color_attributes.keys()):
        attr = mesh.color_attributes[colour]
        if attr.domain != 'POINT':
            continue
        values = [tuple(attr.data[loop.vertex_index].color) for loop in mesh.loops]
        kind = attr.data_type
        mesh.color_attributes.remove(attr)
        corners = mesh.color_attributes.new(name=colour, type=kind, domain='CORNER')
        for target, value in zip(corners.data, values):
            target.color = value
    bm = bmesh.new()
    try:
        bm.from_mesh(mesh)
        bm.verts.ensure_lookup_table()
        bmesh.ops.weld_verts(bm, targetmap={bm.verts[i]: bm.verts[j] for i, j in pairs})
        bm.to_mesh(mesh)
    finally:
        bm.free()
    attribute = mesh.attributes[name]
    normals = [v.vector.copy() for v in attribute.data]
    mesh.attributes.remove(attribute)
    mesh.update()
    mesh.normals_split_custom_set(normals)


def geometry():
    return [obj for obj in bpy.context.scene.objects if obj.type == 'MESH' or
            (obj.type == 'EMPTY' and obj.empty_display_type != 'IMAGE')]


def signature(ignore_scale=False):
    # Keep the optional hand finish on an untouched original. For a changed
    # shape the evaluated mesh and its split normals are authoritative.
    result = []
    for obj in geometry():
        mesh = obj.data
        matrix = obj.matrix_basis.copy()
        if ignore_scale:
            for i in range(3):
                matrix[i][i] = 1
        result.append((obj.name, obj.parent.name if obj.parent else '', tuple(map(tuple, matrix)),
                       tuple(m.name for m in obj.modifiers)))
        if mesh:
            result.append(tuple((slot.material.name if slot.material else '') for slot in obj.material_slots))
            if obj != guide or not ignore_scale:
                result.append(tuple(tuple(v.co) for v in mesh.vertices))
            result.append(tuple((tuple(p.vertices), p.material_index, p.use_smooth) for p in mesh.polygons))
            result.append(tuple(e.use_edge_sharp for e in mesh.edges))
            result.append(tuple(tuple(n.vector) for n in mesh.corner_normals))
            if drawn or tiled:
                for layer in mesh.uv_layers:
                    result.append(tuple(tuple(p.uv) for p in layer.data))
    return result


def check_scene():
    scene = bpy.context.scene.objects
    if drawn:
        for name in ('flame', 'foot') if path.stem == 'torch' else ('foot',):
            if not scene.get(name) or scene[name].type != 'EMPTY':
                raise ValueError('Keep the empty named ' + name + '.')
    if path.stem == 'shop-sign':
        for name in 'fruit smith treasure potion pub arcade book bombs jewels crystal'.split():
            if not scene.get(name):
                raise ValueError('Keep the carving named ' + name + '.')
    if chest:
        for name in ('body', 'lid', 'lock') if needs_lock else ('body', 'lid'):
            if not scene.get(name):
                raise ValueError('Please keep a part named ' + name + '.')
        for suffix in ('', '.light'):
            lid, mark = (scene.get(key + suffix) for key in ('lid', 'hinge'))
            if lid and mark and (lid.matrix_world.translation - mark.matrix_world.translation).length > .001:
                raise ValueError('Move the pivot of ' + lid.name + ' to its hinge.')
    graph = bpy.context.evaluated_depsgraph_get()
    triangles = 0
    for obj in geometry():
        if obj.type != 'MESH':
            continue
        evaluated = obj.evaluated_get(graph)
        mesh = evaluated.data
        triangles += len(mesh.loop_triangles)
        if triangles > 24000:
            raise ValueError('Reduce the number of triangles before saving.')
        for slot in {p.material_index for p in mesh.polygons}:
            mat = evaluated.material_slots[slot].material if slot < len(evaluated.material_slots) else None
            if not mat or mat.name not in materials:
                raise ValueError('Choose a palette material for ' + obj.name + '.')
    if not triangles:
        raise ValueError('Keep at least one visible face in the model.')


def scaled_chest():
    # Keep the original finish, draw order and hinge for the common scale
    # edit. Scale normals with the inverse transpose. The GLB stays editable.
    if not chest or not source or signature(ignore_scale=True) != unscaled:
        return None
    scales = {}
    for obj in geometry():
        x, y, z = (obj.matrix_basis[i][i] for i in range(3))
        if min(x, y, z) <= 0 or obj.type != 'MESH' and (x, y, z) != (1, 1, 1):
            return None
        scales[obj.name] = (x, z, y)

    def resized(point, scale):
        p, n, *rest = point
        pos = tuple(v * a for v, a in zip(p, scale))
        normal = Vector(tuple(v / a for v, a in zip(n, scale))).normalized()
        return pos, tuple(normal), *rest

    scenes = {}
    for title, parts in source.items():
        group = scenes[title] = {}
        for name, (origin, faces) in parts.items():
            scale = scales[name]
            if name.endswith('.light') and scale == (1, 1, 1):
                scale = scales.get(name[:-6], scale)
            if scale != (1, 1, 1):
                faces = [(paint, [resized(p, scale) for p in corners], finish) for paint, corners, finish in faces]
            group[name] = (origin, faces)
    return scenes


def pot_line():
    size = int.from_bytes(original[12:16], 'little')
    return json.loads(original[20:20 + size])['extras']


def add_profile():
    line = pot_line()['profile']
    mesh = bpy.data.meshes.new('Profile')
    mesh.from_pydata([(r, 0, h) for _, r, h, _ in line], [(i, i + 1) for i in range(len(line) - 1)], [])
    guide = bpy.data.objects.new('Profile', mesh)
    bpy.context.scene.collection.objects.link(guide)
    guide.parent = objects['body']
    guide.show_in_front = True
    guide.hide_render = True
    guide.lock_location = guide.lock_rotation = guide.lock_scale = (True, True, True)
    return guide


def profile_point(line, way):
    # The same cubic section as PotLine::at. Move the existing rings with
    # their control points and leave the angle, belt coordinates and cuts alone.
    i = next(i for i in range(len(line) - 1) if way <= line[i + 1][0])
    a, b = line[i:i + 2]
    before = line[i - 1] if i else [2 * v - w for v, w in zip(a, b)]
    after = line[i + 2] if i + 2 < len(line) else [2 * w - v for v, w in zip(a, b)]
    span = b[0] - a[0]
    t = (way - a[0]) / span

    def curve(j):
        start = span * (b[j] - before[j]) / (b[0] - before[0])
        end = span * (after[j] - a[j]) / (after[0] - a[0])
        second = 3 * (b[j] - a[j]) - 2 * start - end
        third = start + end - 2 * (b[j] - a[j])
        return a[j] + t * (start + t * (second + t * third)), start + t * (2 * second + 3 * t * third)

    return curve(1), curve(2)


def save_pot(temp):
    # The painted surface, both body meshes and the profile that breaks into
    # shards belong together. One scale on the closed body changes all four.
    if not source or signature(ignore_scale=True) != unscaled:
        raise ValueError('Scale body in Object Mode. Keep the pot round and its paint and rings intact.')
    for obj in geometry():
        if obj.name != 'body' and tuple(obj.scale) != (1, 1, 1):
            raise ValueError('Scale body alone. Its paint and simpler version follow automatically.')
    x, y, z = objects['body'].scale
    if abs(x - y) > 1e-6 or min(x, z) <= 0:
        raise ValueError('Use S, Shift Z for the width and S, Z for the height.')
    scale = (x, z, x)
    extras = pot_line()
    line = extras['profile']
    if not guide or len(guide.data.vertices) != len(line):
        raise ValueError('Keep all 29 points of Profile.')
    for knot, vertex in zip(line, guide.data.vertices):
        r, depth, h = vertex.co
        if abs(depth) > .0001 or abs(h - knot[2]) > .0001 or r < 0:
            raise ValueError('Move the points of Profile only along X, to the right of the axis.')
        if abs(knot[1] - r) > .00001:
            knot[1] = r
        knot[1] *= x
        knot[2] *= z
    if line[-1][1] or any(k[1] > 7.5 for k in line):
        raise ValueError('Keep the last point on the axis and every radius within 7.5 pixels.')
    for key in ('ball', 'ring'):
        extras[key] = [v * s for v, s in zip(extras[key], (x, z, x, z))]
    extras['ball'][2] = line[4][1]
    extras['ring'][0] = line[13][1] - extras['ring'][2]
    extras['middle'] *= z
    width = 2 * extras['ball'][2]
    height = extras['ring'][1] + extras['ring'][3]
    if not (10 <= width <= 15 and 8.4 <= height <= 12.6):
        raise ValueError('Keep the pot 10 to 15 pixels across and 8.4 to 12.6 high.')

    def resized(point, origin, painted):
        p, n, uv, finish = point
        pos = tuple((v + o) * s - o for v, o, s in zip(p, origin, scale))
        normal = tuple(Vector(tuple(v / s for v, s in zip(n, scale))).normalized())
        if not painted or uv[1] < 16:
            (radius, dr), (height, dh) = profile_point(line, round(uv[1], 2))
            angle = uv[0] * math.tau / (8 if painted else 1)
            across, down = math.sin(angle), math.cos(angle)
            pos = radius * across - origin[0], height, radius * down - origin[2]
            if painted or abs(n[1]) != 1:
                normal = tuple(Vector((across * dh, -dr, down * dh)).normalized())
        if painted:
            finish = (*(round(127.5 + 127.5 * v) / 255 for v in (normal[0], normal[2], normal[1])), finish[3])
        return pos, normal, uv, finish

    scenes = {}
    for title, parts in source.items():
        group = scenes[title] = {}
        for name, (origin, faces) in parts.items():
            group[name] = (origin, [(ink, [resized(p, origin, name.startswith('paint')) for p in corners], surface)
                                    for ink, corners, surface in faces])
    binary.write(temp, palette, scenes, extras=extras)


def save():
    if bpy.context.mode != 'OBJECT':
        bpy.ops.object.mode_set(mode='OBJECT')
    bpy.context.view_layer.update()
    if signature() == initial and not stale_drawings:
        save_bytes(original)
        return
    # The standard exporter evaluates modifiers on a copy. Bring hidden
    # variants into the dependency graph only for the duration of the save.
    hidden = [c for c in bpy.context.scene.collection.children_recursive if c.hide_viewport]
    temp = path.with_suffix('.next.glb')
    drawings = [(obj, list(obj.users_collection)) for obj in bpy.context.scene.objects
                if obj.type == 'EMPTY' and obj.empty_display_type == 'IMAGE']
    try:
        if path.stem == 'pot':
            save_pot(temp)
            binary.read(temp)
            temp.replace(path)
            return
        scaled = scaled_chest()
        if scaled:
            binary.write(temp, palette, scaled)
            binary.read(temp)
            temp.replace(path)
            return
        for obj, groups in drawings:
            for group in groups:
                group.objects.unlink(obj)
        for group in hidden:
            group.hide_viewport = False
        bpy.context.view_layer.update()
        check_scene()
        status = bpy.ops.export_scene.gltf(
            filepath=str(temp), export_format='GLB', export_apply=True,
            export_animations=False, export_skins=False, export_morph=False,
            export_image_format='NONE', export_cameras=False, export_lights=False,
            export_texcoords=bool(drawn or tiled), export_normals=True, use_active_scene=True)
        if 'FINISHED' not in status:
            raise ValueError('Blender could not export this mesh.')
        binary.read(temp)
        temp.replace(path)
    finally:
        temp.unlink(missing_ok=True)
        for obj, groups in drawings:
            for group in groups:
                if obj.name not in group.objects:
                    group.objects.link(obj)
        for group in hidden:
            group.hide_viewport = True


def save_bytes(data):
    temp = path.with_suffix('.next.glb')
    temp.write_bytes(data)
    temp.replace(path)


class SaveModel(bpy.types.Operator):
    bl_idname = 'object.save_to_game'
    bl_label = 'Save to the game'

    def execute(self, context):
        try:
            save()
        except (ValueError, KeyError, OSError, IndexError, RuntimeError) as error:
            self.report({'ERROR'}, str(error))
            return {'CANCELLED'}
        self.report({'INFO'}, 'Saved ' + path.name)
        return {'FINISHED'}


def button(self, context):
    self.layout.operator(SaveModel.bl_idname, icon='FILE_TICK')


def setup():
    bpy.context.preferences.view.show_splash = False
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    for mat in list(bpy.data.materials):
        if not mat.users:
            bpy.data.materials.remove(mat)
    if source is None:
        bpy.ops.import_scene.gltf(filepath=str(path), merge_vertices=True)
        for obj in geometry():
            if obj.type == 'MESH':
                join_points(obj.data)
            elif obj.name.split('.')[0] == 'Drawing':
                stale_drawings.append(obj.name)
                bpy.data.objects.remove(obj, do_unlink=True)
            else:
                obj.hide_set(True)
        objects.update({obj.name: obj for obj in geometry()})
        # The standard exporter keeps both details in a single scene.
        # Put the simpler version out of sight when the artist comes back.
        groups = {}
        for obj in objects.values():
            root = obj
            while root.parent:
                root = root.parent
            if root.name.endswith('.light'):
                title = 'Low and Medium'
            elif path.stem == 'shop-sign' and root.name != 'fruit':
                title = root.name
            else:
                continue
            if title not in groups:
                group = groups[title] = bpy.data.collections.new(title)
                bpy.context.scene.collection.children.link(group)
            for collection in list(obj.users_collection):
                collection.objects.unlink(obj)
            groups[title].objects.link(obj)
        for group in groups.values():
            group.hide_viewport = group.hide_render = True
    # A carving uses indexed tints of its own drawing. Only the slot
    # numbers travel with it, so it has its own swatches in the editor.
    global tiled
    tiled |= any(palette.get(m.name, {}).get('drawing') == 'tile' for m in bpy.data.materials)
    carved = any(name.startswith('carving-') for parts in (source or {}).values()
                 for _, faces in parts.values() for name, _, _ in faces)
    carved |= any(m.name.startswith('carving-') for m in bpy.data.materials)
    for name, info in (binary.carving_palette() if carved else palette).items():
        if 'drawing' in info:
            if info['drawing'] != drawn and not (info['drawing'] == 'tile' and not chest and not drawn):
                continue
        elif ('patch' in info) != bool(chest or drawn):
            continue
        mat = materials[name] = bpy.data.materials.get(name) or bpy.data.materials.new(name)
        rgb = bytes.fromhex(info['colours'][len(info['colours']) // 3])
        mat.diffuse_color = [pow(v / 255, 2.2) for v in rgb] + [1]
        mat.metallic = 0.7 if info['matter'] in ('gold', 'iron', 'steel') else 0
        mat.roughness = 1 - 0.7 * min(1, info['gloss'])
    scene = bpy.context.scene
    # Match the palette's sRGB swatches without a filmic tone curve.
    scene.view_settings.view_transform = 'Standard'
    scene.view_settings.look = 'None'
    for i, (title, parts) in enumerate((source or {}).items()):
        group = bpy.data.collections.new(title)
        scene.collection.children.link(group)
        for name, (origin, faces) in parts.items():
            build(group, name, origin, faces)
        group.hide_viewport = group.hide_render = i != 0
    bpy.context.view_layer.update()
    bounds = [obj.matrix_world @ Vector(v) for obj in objects.values()
              if obj.type == 'MESH' and obj.visible_get() for v in obj.bound_box]
    low, high = (Vector(map(fn, zip(*bounds))) for fn in (min, max))
    centre, width = (low + high) / 2, max(high - low)
    for label, direction in [('Above', (0, 0.559, -0.829)), ('Behind', (0, 1, -0.28))]:
        camera = bpy.data.cameras.new(label)
        camera.type = 'ORTHO'
        camera.ortho_scale = width * 1.65
        eye = bpy.data.objects.new(label, camera)
        scene.collection.objects.link(eye)
        eye.location = centre - Vector(direction) * width * 2
        eye.rotation_euler = Vector(direction).to_track_quat('-Z', 'Y').to_euler()
        eye.hide_set(True)
        if label == 'Above':
            scene.camera = eye
    view_angle = Vector((-0.57, 1, -0.51)).to_track_quat('-Z', 'Y')
    reference = path.with_suffix('.png')
    if reference.is_file():
        drawing = bpy.data.objects.new('Drawing', None)
        scene.collection.objects.link(drawing)
        drawing.empty_display_type = 'IMAGE'
        drawing.data = bpy.data.images.load(str(reference))
        drawing.empty_display_size = width * .54
        drawing.empty_image_depth = 'BACK'
        drawing.hide_select = True
        drawing.location = centre + view_angle @ Vector((-.91, .25, -.75)) * width
        drawing.rotation_euler = view_angle.to_euler()
    if bpy.context.screen:
        for area in bpy.context.screen.areas:
            if area.type == 'VIEW_3D':
                space = area.spaces.active
                space.shading.type = 'SOLID'
                space.shading.light = 'STUDIO'
                if 'paint.sl' in bpy.context.preferences.studio_lights:
                    space.shading.studio_light = 'paint.sl'
                space.shading.color_type = 'MATERIAL'
                # Metallic reflections in Solid mode otherwise darken the
                # gold to olive, even when its palette colour is correct.
                space.shading.show_specular_highlight = False
                space.shading.show_cavity = True
                space.overlay.show_cursor = False
                space.overlay.show_floor = False
                space.overlay.show_axis_x = space.overlay.show_axis_y = False
                view = space.region_3d
                view.view_location = centre
                view.view_distance = width * 1.95
                view.view_rotation = view_angle
                view.view_perspective = 'ORTHO'
    bpy.utils.register_class(SaveModel)
    bpy.types.VIEW3D_HT_header.prepend(button)


stale_drawings = []
setup()
guide = add_profile() if path.stem == 'pot' and source else None
initial = signature()
unscaled = signature(ignore_scale=True)
