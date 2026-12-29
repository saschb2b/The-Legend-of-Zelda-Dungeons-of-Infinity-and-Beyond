"""blender --factory-startup --disable-autoexec --python workshop.py -- PATH.glb

Open an original carving as joined quads or an edited GLB as Blender sees
it. Export evaluated geometry while leaving modifiers and the drawing in
the artist's scene. Keep the optional finish if nothing has changed.
"""
import json
import sys
from pathlib import Path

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
needs_lock = chest and not path.stem.endswith('present')


def blender(p):
    return Vector((p[0], -p[2], p[1]))


def build(collection, name, origin, faces):
    mesh = None
    if faces:
        mesh = bpy.data.meshes.new(name)
        points, polygons, keep = {}, [], []
        for i, (paint, corners, _) in enumerate(faces):
            poly = []
            for n in (0, 2, 3, 1):
                at = points.setdefault(corners[n][0], len(points))
                if at not in poly:
                    poly.append(at)
            if len(poly) >= 3:
                keep.append(i)
                polygons.append(poly)
        mesh.from_pydata([blender(p) for p in points], [], polygons)
        mesh.update()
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


def geometry():
    return [obj for obj in bpy.context.scene.objects if obj.type == 'MESH' or
            (obj.type == 'EMPTY' and obj.empty_display_type != 'IMAGE')]


def signature():
    # Keep the optional hand finish on an untouched original. For a changed
    # shape the evaluated mesh and its split normals are authoritative.
    result = []
    for obj in geometry():
        mesh = obj.data
        result.append((obj.name, obj.parent.name if obj.parent else '', tuple(map(tuple, obj.matrix_basis)),
                       tuple(m.name for m in obj.modifiers)))
        if mesh:
            result.append(tuple((slot.material.name if slot.material else '') for slot in obj.material_slots))
            result.append(tuple(tuple(v.co) for v in mesh.vertices))
            result.append(tuple((tuple(p.vertices), p.material_index, p.use_smooth) for p in mesh.polygons))
            result.append(tuple(e.use_edge_sharp for e in mesh.edges))
            result.append(tuple(tuple(n.vector) for n in mesh.corner_normals))
    return result


def check_scene():
    scene = bpy.context.scene.objects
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


def save():
    if bpy.context.mode != 'OBJECT':
        bpy.ops.object.mode_set(mode='OBJECT')
    bpy.context.view_layer.update()
    if source and signature() == initial:
        save_bytes(original)
        return
    # The standard exporter evaluates modifiers on a copy. Bring hidden
    # variants into the dependency graph only for the duration of the save.
    hidden = [c for c in bpy.context.scene.collection.children_recursive if c.hide_viewport]
    temp = path.with_suffix('.next.glb')
    try:
        for group in hidden:
            group.hide_viewport = False
        bpy.context.view_layer.update()
        check_scene()
        status = bpy.ops.export_scene.gltf(
            filepath=str(temp), export_format='GLB', export_apply=True,
            export_animations=False, export_skins=False, export_morph=False,
            export_image_format='NONE', export_cameras=False, export_lights=False,
            export_texcoords=False, export_normals=True, use_active_scene=True)
        if 'FINISHED' not in status:
            raise ValueError('Blender could not export this mesh.')
        binary.read(temp)
        temp.replace(path)
    finally:
        temp.unlink(missing_ok=True)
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
    carved = any(name.startswith('carving-') for parts in (source or {}).values()
                 for _, faces in parts.values() for name, _, _ in faces)
    carved |= any(m.name.startswith('carving-') for m in bpy.data.materials)
    for name, info in (binary.carving_palette() if carved else palette).items():
        if ('patch' in info) != chest:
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


setup()
initial = signature()
