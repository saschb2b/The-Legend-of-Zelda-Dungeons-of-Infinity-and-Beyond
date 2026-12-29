"""The half of light.py that runs in Blender: closes the parts of each group to one skin, leaves out triangles, unwraps all of it, and says for every pixel of the picture which triangle of the master lies there.
blender -b --factory-startup -P light_blender.py -- JOB.npz OUT.npz SIDE"""
import json
import sys
import time

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

job_, out_, side_ = sys.argv[sys.argv.index('--') + 1:]
JOB, SIDE = np.load(job_), int(side_)
GROUPS = json.loads(str(JOB['groups']))
STARTED = time.time()
said = lambda what: print(f'-> {what}: {time.time() - STARTED:.0f} s')


def object_of(name, places, triangles):
    mesh = bpy.data.meshes.new(name)
    mesh.vertices.add(len(places))
    mesh.vertices.foreach_set('co', np.asarray(places, np.float32).ravel())
    mesh.loops.add(len(triangles) * 3)
    mesh.loops.foreach_set('vertex_index', np.asarray(triangles, np.int32).ravel())
    mesh.polygons.add(len(triangles))
    mesh.polygons.foreach_set('loop_start', np.arange(len(triangles), dtype=np.int32) * 3)
    mesh.update(calc_edges=True)
    mesh.validate()
    body = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(body)
    return body


def worked(body):
    """The same with its modifiers."""
    graph = bpy.context.evaluated_depsgraph_get()
    mesh = bpy.data.meshes.new_from_object(body.evaluated_get(graph))
    body.modifiers.clear()
    body.data = mesh
    return body


def joined(body, far=1e-4, closed=False):
    """Corners that lie on each other become one, and every closed form looks outwards. `closed`: what is only laid on (a mark, a line) belongs to the picture and not to the form."""
    form = bmesh.new()
    form.from_mesh(body.data)
    bmesh.ops.remove_doubles(form, verts=form.verts, dist=far)
    bmesh.ops.dissolve_degenerate(form, edges=form.edges, dist=far)
    if closed:
        left, gone = set(form.faces), []
        while left:
            around, todo, is_open = [], [left.pop()], False
            while todo:
                face = todo.pop()
                around.append(face)
                for edge_ in face.edges:
                    is_open |= len(edge_.link_faces) < 2
                    for other in edge_.link_faces:
                        if other in left:
                            left.discard(other)
                            todo.append(other)
            if is_open:
                gone += around
        bmesh.ops.delete(form, geom=gone, context='FACES')
    bmesh.ops.recalc_face_normals(form, faces=form.faces)
    bmesh.ops.triangulate(form, faces=form.faces)
    form.to_mesh(body.data)
    form.free()
    return body


def closed_again(body):
    form = bmesh.new()
    form.from_mesh(body.data)
    bmesh.ops.remove_doubles(form, verts=form.verts, dist=1e-4)
    bmesh.ops.holes_fill(form, edges=[e for e in form.edges if e.is_boundary], sides=0)
    bmesh.ops.triangulate(form, faces=form.faces)
    left = sum(e.is_boundary for e in form.edges)
    print(f'{body.name}: {left} open edges went below 1')
    form.to_mesh(body.data)
    form.free()


def lightened(body, faces):
    now = sum(len(p.vertices) - 2 for p in body.data.polygons)
    if now > faces:
        less = body.modifiers.new('less', 'DECIMATE')
        less.decimate_type, less.ratio, less.use_collapse_triangulate = 'COLLAPSE', faces / now, True
        worked(body)
    return joined(body, 1e-3)


light = []
for i, group in enumerate(GROUPS):
    body = object_of(group['name'], JOB[f'{i}_places'], JOB[f'{i}_triangles'])
    if group.get('cut'):  # what was cut off under a hat is open there, and a skin around something open is none at all
        closed_again(body)
    if group['how'] == 'skin':  # one skin around all of it, so that nothing is left of what nobody sees
        around = body.modifiers.new('around', 'REMESH')
        around.mode, around.voxel_size, around.use_smooth_shade = 'VOXEL', group['fine'], True
        worked(body)
    elif group['how'] != 'given':
        joined(body, closed=group.get('closed', False))
    before = len(body.data.polygons)
    if group['how'] != 'given':
        lightened(body, group['faces'])
    print(f"{group['name']}: {len(JOB[f'{i}_triangles'])} -> {before} -> {len(body.data.polygons)}")
    mark = body.data.attributes.new('group', 'INT', 'FACE')
    mark.data.foreach_set('value', np.full(len(body.data.polygons), i, np.int32))
    light.append(body)

said('triangles left out')
for body, group in zip(light, GROUPS):
    form = bmesh.new()
    form.from_mesh(body.data)
    if 'until' in group:  # another group has what comes after this place
        at, way = Vector(group['until'][:3]), Vector(group['until'][3:])
        bmesh.ops.delete(form, geom=[f for f in form.faces if (f.calc_center_median() - at).dot(way) > 0 and (f.calc_center_median() - at).length < 5], context='FACES')
    if 'below' in group:  # hair lies on the skin. Both have few triangles, and without this one would come through the other
        over = light[[g['name'] for g in GROUPS].index(group['below'])]
        tree, moved = BVHTree.FromObject(over, bpy.context.evaluated_depsgraph_get()), 0
        for corner_ in form.verts:
            way, start = corner_.normal.copy(), corner_.co - corner_.normal * .35
            high, gone = None, 0.0
            for _ in range(4):
                spot, normal, _, far = tree.ray_cast(start + way * gone, way, .6 - gone)
                if spot is None:
                    break
                gone += far + 1e-3
                if normal.dot(way) > 0:
                    high = gone - .35  # so far over the skin the hair ends
            if high is not None and high < .14:
                corner_.co -= way * (.14 - high)
                moved += 1
        print(f"{group['name']}: {moved} corners went below {group['below']}")
    form.to_mesh(body.data)
    form.free()
bpy.ops.object.select_all(action='DESELECT')
for body in light:
    body.select_set(True)
bpy.context.view_layer.objects.active = light[0]
bpy.ops.object.join()
whole = light[0]
if not whole.data.uv_layers:
    whole.data.uv_layers.new(name='on')
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.smart_project(angle_limit=1.30, island_margin=0.0, area_weight=0.0)
bpy.ops.object.mode_set(mode='OBJECT')
mesh = whole.data
of = np.zeros(len(mesh.polygons), np.int32)
mesh.attributes['group'].data.foreach_get('value', of)
corner = np.zeros(len(mesh.loops), np.int32)
mesh.loops.foreach_get('vertex_index', corner)
places = np.zeros(len(mesh.vertices) * 3, np.float32)
mesh.vertices.foreach_get('co', places)
places = places.reshape(-1, 3)
triangles = corner.reshape(-1, 3)
on = np.zeros(len(mesh.loops) * 2, np.float32)
mesh.uv_layers.active.data.foreach_get('uv', on)
on = on.reshape(-1, 3, 2)
# What is drawn on something with many folds must not be cut up by them: `flat` is the way one looks at it, and it gets two islands, its front and its back
for i, group in enumerate(GROUPS):
    if 'flat' in group:
        own = np.flatnonzero(of == i)
        ways = np.array(group['flat']).reshape(3, 3)
        q = places[triangles[own]]
        front = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]) @ ways[2] > 0
        on[own] = np.stack([q @ ways[0], q @ ways[1]], axis=-1) * .01 * np.where(front, 1, -1)[:, None, None] * (1, 1) + np.where(front, 0, 5)[:, None, None]
        on[own[~front], :, 1] *= -1
# As fine on all of it, finer where one looks: the size on the picture for the size in space
edge = lambda q: np.linalg.norm(q - np.roll(q, 1, axis=1), axis=2).sum(axis=1)
for i, group in enumerate(GROUPS):
    own = of == i
    if own.any():
        on[own] *= group.get('sharp', 1.0) * edge(places[triangles[own]]).sum() / max(edge(on[own]).sum(), 1e-9) * .01
mesh.uv_layers.active.data.foreach_set('uv', on.ravel())
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.select_all(action='SELECT')
bpy.ops.uv.pack_islands(rotate=True, scale=True, margin_method='FRACTION', margin=0.0022)
bpy.ops.object.mode_set(mode='OBJECT')
mesh.uv_layers.active.data.foreach_get('uv', on := np.zeros(len(mesh.loops) * 2, np.float32))
on = on.reshape(-1, 3, 2)

said('unwrapped')
# Which place of the light model is at every pixel of the picture
a, b, c = (places[triangles[:, k]] for k in range(3))
flat = np.cross(b - a, c - a)
smooth = np.zeros_like(places)
for k in range(3):
    np.add.at(smooth, triangles[:, k], flat)
smooth /= np.maximum(np.linalg.norm(smooth, axis=1, keepdims=True), 1e-9)
found, where = np.full((SIDE, SIDE), -1, np.int32), np.zeros((SIDE, SIDE, 3), np.float32)
missed = 0
trees, both_sides = [], []
for i, group in enumerate(GROUPS):
    both_sides.append(JOB[f'{i}_all_flat'].tolist())
    high = object_of('high', JOB[f'{i}_all_places'], JOB[f'{i}_all_triangles'])
    trees.append(BVHTree.FromObject(high, bpy.context.evaluated_depsgraph_get()))
for t in range(len(triangles)):
    group, tree, flat_one = GROUPS[of[t]], trees[of[t]], both_sides[of[t]]
    p = on[t] * SIDE
    low, high = np.maximum(np.floor(p.min(axis=0)).astype(int) - 1, 0), np.minimum(np.ceil(p.max(axis=0)).astype(int) + 1, SIDE - 1)
    x, y = np.meshgrid(np.arange(low[0], high[0] + 1), np.arange(low[1], high[1] + 1))
    q = np.stack([x + .5, y + .5], axis=-1).reshape(-1, 2) - p[0]
    u, v = p[1] - p[0], p[2] - p[0]
    whole_ = u[0] * v[1] - u[1] * v[0]
    if abs(whole_) < 1e-9:
        continue
    s, r = (q[:, 0] * v[1] - q[:, 1] * v[0]) / whole_, (u[0] * q[:, 1] - u[1] * q[:, 0]) / whole_
    here = (s >= 0) & (r >= 0) & (s + r <= 1)
    if not here.any():
        continue
    s, r, xs, ys = s[here][:, None], r[here][:, None], x.ravel()[here], y.ravel()[here]
    at = a[t] * (1 - s - r) + b[t] * s + c[t] * r
    way = smooth[triangles[t, 0]] * (1 - s - r) + smooth[triangles[t, 1]] * s + smooth[triangles[t, 2]] * r
    way += flat[t] / max(np.linalg.norm(flat[t]), 1e-9) * .5
    way /= np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-9)
    out = group.get('out', .45)
    for k in range(len(at)):
        w = Vector(way[k])
        start, gone, hit = Vector(at[k]) + w * out, 0.0, None
        for _ in range(4):
            spot, normal, index, far = tree.ray_cast(start, -w, out * 2.4 - gone)
            if spot is None:
                break
            if normal.dot(w) > 0.02 or flat_one[index]:  # what is laid on or cut from planes may look either way
                hit = spot, index
                break
            gone += far + 1e-3  # the back of something: on to what lies behind it
            start = spot - w * 1e-3
        if hit is None:
            spot, normal, index, far = tree.find_nearest(Vector(at[k]))
            missed += 1
            hit = spot, index
        found[ys[k], xs[k]], where[ys[k], xs[k]] = hit[1], hit[0]
said('every pixel found')
np.savez(out_, places=places, triangles=triangles, on=on, group=of, found=found, where=where)
print(f'{len(triangles)} triangles, {len(places)} places, {(found >= 0).mean():.2f} of the picture used, {missed} pixels by the nearest place')
