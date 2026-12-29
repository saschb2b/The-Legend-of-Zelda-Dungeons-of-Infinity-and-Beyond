"""Grey clay in Blender: blender -b --factory-startup -P clay.py -- IN.npz OUT.png [WIDE] [colour]. One light from the upper left; from the front, half turned, side, behind, and from the game's height."""
import math
import sys

import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector

words = sys.argv[sys.argv.index('--') + 1:]
data = np.load(words[0])
wide = int(words[2]) if len(words) > 2 else 1500
colour = 'colour' in words
VIEWS = ((0, 2), (-38, 5), (-90, 0), (180, 2), (0, 56)) if 'close' not in words else ((0, 2), (-38, 5), (-90, 0))
scene = bpy.context.scene
for thing in list(scene.objects):
    bpy.data.objects.remove(thing)
tones = {'skin': 0.52, 'lip': 0.46, 'white': 0.62, 'iris': 0.16, 'iris dark': 0.08, 'pupil': 0.02, 'glint': 0.9, 'line': 0.03, 'brow': 0.09, 'cloth': 0.30, 'boot': 0.20, 'hair': 0.17, 'streak': 0.55, 'ember': 0.4, 'iris light': 0.30, 'band': 0.36, 'brass': 0.4, 'hair light': 0.24, 'sheen': 0.55, 'scar': 0.56, 'cloth2': 0.33, 'beard': 0.2}


def matter(name, own):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes['Principled BSDF']
    g = tones.get(name, 0.5)
    c = [(x / 255) ** 2.2 for x in own] if colour else (g, g, g * 0.98)
    b.inputs['Base Color'].default_value = (*c, 1)
    b.inputs['Roughness'].default_value = 0.55
    return m


names = [str(n) for n in data['names']]
matters = [matter(n, data['colours'][i]) for i, n in enumerate(names)]
mesh = bpy.data.meshes.new('body')
places, triangles = data['places'], data['triangles']
mesh.vertices.add(len(places))
mesh.vertices.foreach_set('co', places.astype(np.float32).ravel())
mesh.loops.add(triangles.size)
mesh.loops.foreach_set('vertex_index', triangles.astype(np.int32).ravel())
mesh.polygons.add(len(triangles))
mesh.polygons.foreach_set('loop_start', np.arange(0, triangles.size, 3, dtype=np.int32))
for m in matters:
    mesh.materials.append(m)
mesh.polygons.foreach_set('material_index', data['matter'].astype(np.int32))
mesh.update(calc_edges=True)
if 'normals' in data:
    mesh.normals_split_custom_set_from_vertices(data['normals'].astype(np.float32).tolist())
low, high = places.min(axis=0), places.max(axis=0)
tall = high[2] - low[2]
middle = Vector((0, float(low[1] + high[1]) / 2, float(low[2] + high[2]) / 2))
each = max(high[1] - low[1], high[0] - low[0], tall * 0.8) * 1.06
for i, (turned, down) in enumerate(VIEWS):
    body = bpy.data.objects.new('body %d' % i, mesh)
    turn = Euler((math.radians(down), 0, 0)).to_matrix().to_4x4() @ Matrix.Rotation(-math.radians(turned), 4, 'Z')
    body.matrix_world = Matrix.Translation(((i - (len(VIEWS) - 1) / 2) * each, 0, 0)) @ turn @ Matrix.Translation(-middle)
    scene.collection.objects.link(body)
eye = bpy.data.cameras.new('eye')
eye.type, eye.ortho_scale = 'ORTHO', each * len(VIEWS)
seer = bpy.data.objects.new('eye', eye)
seer.location, seer.rotation_euler = (0, -100, 0), (math.pi / 2, 0, 0)
scene.collection.objects.link(seer)
scene.camera = seer
for way, power, angle in (((-0.62, -0.62, 0.74), 3.4, 5), ((0.9, -0.5, 0.1), 0.22, 60)):
    sun = bpy.data.lights.new('sun', 'SUN')
    sun.energy, sun.angle = power, math.radians(angle)
    lamp = bpy.data.objects.new('sun', sun)
    lamp.rotation_euler = Vector(way).to_track_quat('Z', 'Y').to_euler()
    scene.collection.objects.link(lamp)
world = bpy.data.worlds.new('world')
scene.world = world
world.use_nodes = True
world.node_tree.nodes['Background'].inputs[0].default_value = (0.10, 0.105, 0.115, 1)
world.node_tree.nodes['Background'].inputs[1].default_value = 1.0
scene.render.engine = 'CYCLES'
scene.cycles.device, scene.cycles.samples, scene.cycles.use_denoising = 'CPU', 14, True
scene.cycles.max_bounces = 2
scene.render.threads_mode, scene.render.threads = 'FIXED', 8
scene.render.resolution_x, scene.render.resolution_y = wide, int(wide * tall * 1.10 / (each * len(VIEWS)))
scene.view_settings.view_transform = 'Standard'
scene.render.filepath = words[1]
bpy.ops.render.render(write_still=True)
