"""The half of light.py that makes the skin for small pictures: the same one again with a quarter of its triangles. Every corner keeps its place on the picture, so both have the same colours.
blender -b --factory-startup -P fewer_blender.py -- HERO.npz OUT.npz"""
import sys

import bpy
import numpy as np

from_, to_ = sys.argv[sys.argv.index('--') + 1:]
LIGHT = np.load(from_)
places, triangles, on, group, wanted = (LIGHT[k] for k in ('places', 'triangles', 'on', 'group', 'fewer'))
out = {k: [] for k in ('places', 'triangles', 'on', 'group')}
count = 0
for i, faces in enumerate(wanted):
    own = group == i
    used, corner = np.unique(triangles[own], return_inverse=True)
    mesh = bpy.data.meshes.new(str(LIGHT['names'][i]))
    mesh.from_pydata(places[used].tolist(), [], corner.reshape(-1, 3).tolist())
    mesh.uv_layers.new(name='on').data.foreach_set('uv', on[own].astype(np.float32).ravel())
    body = bpy.data.objects.new(mesh.name, mesh)
    bpy.context.scene.collection.objects.link(body)
    less = body.modifiers.new('fewer', 'DECIMATE')
    less.ratio, less.use_collapse_triangulate = min(faces / own.sum(), 1), True
    made = body.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    made.calc_loop_triangles()
    q, t, loops, uv = np.zeros(len(made.vertices) * 3), np.zeros(len(made.loop_triangles) * 3, int), np.zeros(len(made.loop_triangles) * 3, int), np.zeros(len(made.loops) * 2)
    made.vertices.foreach_get('co', q)
    made.loop_triangles.foreach_get('vertices', t)
    made.loop_triangles.foreach_get('loops', loops)
    made.uv_layers.active.data.foreach_get('uv', uv)
    out['places'].append(q.reshape(-1, 3))
    out['triangles'].append(t.reshape(-1, 3) + count)
    out['on'].append(uv.reshape(-1, 2)[loops].reshape(-1, 3, 2))
    out['group'].append(np.full(len(t) // 3, i))
    count += len(made.vertices)
    print(f'-> {mesh.name}: {own.sum()} -> {len(t) // 3}')
np.savez(to_, names=LIGHT['names'], **{k: np.concatenate(v) for k, v in out.items()})
