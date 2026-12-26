"""Real human bodies (human.npz, from MakeHuman's CC0 data) posed to match the game's joints, and cloth that is simulated on them.

Everything comes out in the game's centimetres: x forward, y right, z up, feet on z 0, standing with the arms straight down.
"""
import math, os
import numpy as np
import bpy, bmesh
from mathutils import Matrix, Vector, noise
from mathutils.bvhtree import BVHTree
from shapes import finish, modify, new_object

DATA = np.load(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'human.npz'))
NAMES = list(DATA['names'])
# Where the game's joints are on a standing body: same numbers as CityLook.cpp and Web/city.js.
JOINT = {'pelvis': (0, 0, 93), 'coat': (-6, 0, 97), 'spine': (0, 0, 99), 'head': (2, 0, 155), 'upperarm': (0, 21, 143), 'forearm': (0, 21, 115), 'hand': (0, 21, 89), 'thigh': (0, 9, 93), 'shin': (0, 9, 49), 'foot': (0, 9, 8)}
REGION = [('head', ('neck', 'head', 'jaw', 'eye', 'oculi', 'oris', 'orbic', 'levator', 'risorius', 'special', 'tongue', 'temporalis')), ('hand', ('wrist', 'metacarpal', 'finger')), ('upperarm', ('upperarm',)), ('forearm', ('lowerarm',)),
          ('foot', ('foot', 'toe')), ('thigh', ('upperleg',)), ('shin', ('lowerleg',)), ('torso', ('',))]

def turn_to(a, b):
    """The smallest rotation that takes direction a to direction b."""
    return np.array(Vector(a).rotation_difference(Vector(b)).to_matrix())

class Human:
    def __init__(self, body='man', height=178, fist=()):
        """fist: the sides (-1 left, 1 right) whose hand holds something. The other hand hangs loose."""
        to = lambda p: np.stack([p[:, 2], -p[:, 0], p[:, 1]], 1).astype(float)
        p, head, tail = to(DATA[body]), to(DATA[body + '_head']), to(DATA[body + '_tail'])
        low, high = p[:, 2].min(), p[:, 2].max(); k = height / (high - low)
        move = lambda q: (q - [0, 0, low]) * k
        p, head, tail = move(p), move(head), move(tail)
        p[:, 0] -= head[NAMES.index('neck02')][0] - 1; tail[:, 0] -= head[NAMES.index('neck02')][0] - 1; head[:, 0] -= head[NAMES.index('neck02')][0] - 1
        self.scale = k; bones = DATA['bone']; weight = DATA['weight'].astype(float); parent = DATA['parent']
        R = {i: (np.eye(3), np.zeros(3)) for i in range(len(NAMES))}
        def spin(name, M):
            """Turns a bone, with everything below it, around its own head."""
            b = NAMES.index(name); under = {b}
            while True:
                more = {i for i in range(len(NAMES)) if parent[i] in under} - under
                if not more: break
                under |= more
            r, t = R[b]; c = r @ head[b] + t
            for i in under: r, t = R[i]; R[i] = (M @ r, M @ (t - c) + c)
        at = lambda n, e: R[NAMES.index(n)][0] @ e[NAMES.index(n)] + R[NAMES.index(n)][1]
        for s, S in ((-1, 'L'), (1, 'R')):
            spin(f'upperarm01.{S}', turn_to(at(f'lowerarm01.{S}', head) - at(f'upperarm01.{S}', head), (0, s * .06, -1)))
            spin(f'lowerarm01.{S}', turn_to(at(f'wrist.{S}', head) - at(f'lowerarm01.{S}', head), (0, 0, -1)))
            spin(f'wrist.{S}', turn_to(at(f'finger3-1.{S}', head) - at(f'wrist.{S}', head), (0, 0, -1)))
            # Roll the hand until the thumb side is in front and the palm faces the leg.
            across = at(f'finger2-1.{S}', head) - at(f'finger5-1.{S}', head); a = math.atan2(across[1], across[0])
            roll = np.array(Matrix.Rotation(-a, 3, 'Z')); half = np.array(Matrix.Rotation(-a * .5, 3, 'Z'))
            spin(f'lowerarm02.{S}', half); spin(f'wrist.{S}', half)
            closed = s in fist
            for f in range(2, 6):
                bend = (62, 78, 48) if closed else (16 + 4 * f, 20 + 3 * f, 12)
                if closed and f == 2: bend = (38, 62, 30)
                for k2 in range(3): spin(f'finger{f}-{k2 + 1}.{S}', np.array(Matrix.Rotation(math.radians(-s * bend[k2]), 3, 'X')))
            thumb = (34, 30, 34) if closed else (6, 12, 10)
            for k2 in range(3): spin(f'finger1-{k2 + 1}.{S}', np.array(Matrix.Rotation(math.radians(-s * thumb[k2]), 3, 'X') @ Matrix.Rotation(math.radians(s * (16 if closed and k2 == 0 else 0)), 3, 'Z')))
        q = np.zeros_like(p)
        for i, (r, t) in R.items():
            w = np.where(bones == i, weight, 0).sum(1, keepdims=True); q += w * (p @ r.T + t)
        self.v, self.faces, self.eye = q, DATA['faces'][:, ::-1], DATA['eye']      # the change of axes mirrors the mesh, so the faces turn too
        best = bones[np.arange(len(p)), weight.argmax(1)]; kind = [next(r for r, starts in REGION if n.startswith(starts)) for n in NAMES]
        self.region = np.array([kind[b] for b in best]); self.side = np.where(q[:, 1] < 0, -1, 1)
        self.where = {n: at(n, head) for n in NAMES}
        # Line each limb up with the game's joints.
        for s, S in ((-1, 'L'), (1, 'R')):
            for region, bone in (('upperarm', 'upperarm01'), ('forearm', 'lowerarm01'), ('hand', 'wrist'), ('thigh', 'upperleg01'), ('shin', 'lowerleg01'), ('foot', 'foot')):
                x, y, z = JOINT[region]; m = (self.region == region) & (self.side == s) & ~np.isin(np.arange(len(q)), [])
                off = np.array([x, s * y, z]) - self.where[f'{bone}.{S}']
                if region in ('upperarm', 'forearm', 'hand'): self.v[m] += off
                else: self.v[m] += off * [1, 1, .5]

    def part(self, *regions, side=0, grow=0, eyes=False):
        """The faces of some regions as (points, faces). side -1 or 1 keeps one side of the body."""
        ok = np.isin(self.region, regions) & ((self.side == side) if side else True); f = self.faces[ok[self.faces].all(1) & (~self.eye | eyes)]
        used, inv = np.unique(f, return_inverse=True); return self.v[used].copy(), inv.reshape(f.shape)

    def solid(self):
        """The whole body as a collider for cloth."""
        f = self.faces[~self.eye]; used, inv = np.unique(f, return_inverse=True); return self.v[used], inv.reshape(f.shape)

def mesh(name, points, faces):
    m = bpy.data.meshes.new(name); m.from_pydata([tuple(p) for p in points], [], [tuple(dict.fromkeys(int(i) for i in f)) for f in faces]); m.validate(); m.update()
    o = bpy.data.objects.new(name, m); bpy.context.scene.collection.objects.link(o); bpy.context.view_layer.objects.active = o
    return o

def move(o, by, scale=1):
    o.data.transform(Matrix.Scale(scale, 4) @ Matrix.Translation(Vector(by)))
    return o

def blob(name, shapes_or_objects, voxel=1.0, smooth=2, faces=None):
    """Joins closed meshes and melts them into one skin."""
    bm = bmesh.new()
    for o in shapes_or_objects: bm.from_mesh(o.data)
    o = new_object(name, bm); modify(o, 'REMESH', mode='VOXEL', voxel_size=voxel)
    if smooth: modify(o, 'SMOOTH', factor=.5, iterations=smooth)
    if faces and len(o.data.polygons) > faces: modify(o, 'DECIMATE', ratio=faces / len(o.data.polygons))
    return o

def swell(o, amount):
    n = [v.normal.copy() for v in o.data.vertices]
    for v, d in zip(o.data.vertices, n): v.co += d * (amount(v.co) if callable(amount) else amount)
    o.data.update(); return o

def drape(o, pin, solids=(), frames=30, slack=.08, weight=1.0, stiff=12, gap=.5, wind=None, seams=0, own=False):
    """Lets an object behave as cloth. pin(point) from 0 to 1 says how firmly each point is held. slack makes the cloth larger than its shape, so it folds."""
    scene = bpy.context.scene; k = .01
    o.data.transform(Matrix.Scale(k, 4)); g = o.vertex_groups.new(name='pin')
    for v in o.data.vertices:
        w = pin(v.co / k)
        if w > 0: g.add([v.index], min(1, w), 'REPLACE')
    walls = []
    for s in solids:
        c = s.copy(); c.data = s.data.copy(); c.data.transform(Matrix.Scale(k, 4)); scene.collection.objects.link(c); m = c.modifiers.new('c', 'COLLISION'); c.collision.thickness_outer = gap * k; c.collision.cloth_friction = 12; walls.append(c)
    mod = o.modifiers.new('cloth', 'CLOTH'); s = mod.settings; s.quality = 6; s.mass = .35; s.vertex_group_mass = 'pin'; s.pin_stiffness = 40; s.shrink_min = -slack
    s.tension_stiffness = s.compression_stiffness = stiff; s.shear_stiffness = stiff * .5; s.bending_stiffness = .35; s.air_damping = 2; s.effector_weights.gravity = weight
    mod.collision_settings.use_collision = bool(walls); mod.collision_settings.distance_min = gap * k; mod.collision_settings.collision_quality = 3
    mod.collision_settings.use_self_collision = own; mod.collision_settings.self_distance_min = .006
    mod.point_cache.frame_start = 1; mod.point_cache.frame_end = frames
    blow = None
    if wind:
        bpy.ops.object.effector_add(type='WIND', location=(0, 0, 0), rotation=Vector(wind[:3]).to_track_quat('Z', 'Y').to_euler()); blow = bpy.context.object; blow.field.strength = wind[3]; blow.field.noise = 3; blow.field.flow = 0
    scene.frame_start, scene.frame_end = 1, frames
    for f in range(1, frames + 1): scene.frame_set(f)
    done = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    o.modifiers.clear(); old = o.data; o.data = done; bpy.data.meshes.remove(old); o.vertex_groups.clear(); o.data.transform(Matrix.Scale(1 / k, 4)); o.data.name = o.name
    for c in walls + ([blow] if blow else []): bpy.data.objects.remove(c)
    scene.frame_set(1); return o

def drop(*objects):
    for o in objects: bpy.data.objects.remove(o)

# ---------------------------------------------------------------- shade: dark creases and worn edges, stored on the points
def shade(o, others=(), reach=16, rays=40, wear=0.0, paint=None, floor=.16):
    """Writes a grey per point: 0.8 is plain, less is a crease the light cannot reach, more is a worn edge."""
    m = o.data; trees = []
    for q in (o, *others):
        q.data.calc_loop_triangles(); trees.append(BVHTree.FromPolygons([v.co for v in q.data.vertices], [t.vertices for t in q.data.loop_triangles]))
    golden = math.pi * (3 - math.sqrt(5)); ball = [Vector((math.cos(i * golden) * math.sqrt(1 - ((i + .5) / rays) ** 2), math.sin(i * golden) * math.sqrt(1 - ((i + .5) / rays) ** 2), (i + .5) / rays)) for i in range(rays)]
    grey = []
    edge = [0.0] * len(m.vertices); count = [0] * len(m.vertices)
    if wear:
        for e in m.edges:
            a, b = m.vertices[e.vertices[0]], m.vertices[e.vertices[1]]; d = b.co - a.co; L = d.length or 1; c = (b.normal - a.normal).dot(d) / L / L
            for v in e.vertices: edge[v] += c; count[v] += 1
    for v in m.vertices:
        n = v.normal; q = n.to_track_quat('Z', 'Y'); p = v.co + n * .12; light = total = 0
        for d in ball:
            w = q @ d; total += d.z; near = min((h[3] for h in (t.ray_cast(p, w, reach) for t in trees) if h[0]), default=None); light += d.z * (1 if near is None else (near / reach) ** .7 * .8)
        g = .8 * (floor + (1 - floor) * light / total)
        if wear and count[v.index]: g += wear * max(0, min(1, edge[v.index] / count[v.index] * 1.2 - .12))
        if paint: g *= paint(v.co)
        grey.append(max(0, min(1, g)))
    a = m.color_attributes.get('Grey') or m.color_attributes.new('Grey', 'BYTE_COLOR', 'POINT')
    a.data.foreach_set('color_srgb', [c for g in grey for c in (g, g, g, 1)]); m.color_attributes.active_color = a
    return o
