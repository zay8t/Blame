"""Every person and every human-shaped machine: real anatomy underneath, simulated cloth and fitted armour on top.

Each part is its own mesh with its pivot on the joint that carries it (JOINT in human.py). Names ending in _l and _r are worn on that side only.
"""
import math
import numpy as np
import bpy, bmesh
from mathutils import Euler, Matrix, Vector, noise
from mathutils.bvhtree import BVHTree
from human import JOINT, Human, blob, drape, drop, mesh, move, shade, swell
from shapes import add_shape, ball, block, finish, limb, mirror, modify, new_object, tube

def local(o, joint):
    x, y, z = JOINT[joint]
    return move(o, (-x, -y, -z))
def temp(shapes, name='t'):
    bm = bmesh.new()
    for s in shapes: add_shape(bm, s)
    return new_object(name, bm)
def smooth(o, angle=60, uv=60):
    finish(o, angle); return o
def thin(o, faces):
    n = len(o.data.polygons)
    if n > faces: modify(o, 'DECIMATE', ratio=faces / n)
    return o
def sheet(name, rows, cols, point, wrap=False):
    pts = [point(c / (cols if wrap else cols - 1), r / (rows - 1)) for r in range(rows) for c in range(cols)]
    f = [(r * cols + c, r * cols + (c + 1) % cols, (r + 1) * cols + (c + 1) % cols, (r + 1) * cols + c) for r in range(rows - 1) for c in range(cols if wrap else cols - 1)]
    return mesh(name, pts, f)
def curve(points, n):
    """A smooth line through points."""
    p = [Vector(points[0])] + [Vector(q) for q in points] + [Vector(points[-1])]; out = []
    for i in range(n):
        t = i / (n - 1) * (len(points) - 1); k = min(int(t), len(points) - 2); t -= k; a, b, c, d = p[k:k + 4]
        out.append(.5 * ((2 * b) + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t * t * t))
    return out
def strap(points, onto, width=3.4, thick=.7, off=.5, n=40, loop=False):
    """A belt that lies on whatever is under it."""
    onto.data.calc_loop_triangles(); tree = BVHTree.FromPolygons([v.co for v in onto.data.vertices], [t.vertices for t in onto.data.loop_triangles])
    if loop: points = [*points, points[0]]
    line = [tree.find_nearest(q)[:2] for q in curve(points, n)]
    for _ in range(3):      # straps bridge hollows instead of following every fold
        line = [line[0]] + [((line[i - 1][0] + 2 * line[i][0] + line[i + 1][0]) / 4, (line[i - 1][1] + 2 * line[i][1] + line[i + 1][1]).normalized()) for i in range(1, n - 1)] + [line[-1]]
    pts, faces = [], []
    for i in range(n):
        p, nrm = line[i]; d = (line[min(i + 1, n - 1)][0] - line[max(i - 1, 0)][0]).normalized(); s = d.cross(nrm).normalized() * width / 2
        a, b = nrm * off, nrm * (off + thick); pts += [p - s + a, p - s * .94 + b, p + s * .94 + b, p + s + a]
        if i: k = i * 4; faces += [(k - 4 + j, k - 4 + (j + 1) % 4, k + (j + 1) % 4, k + j) for j in range(4)]
    return mesh('strap', pts, faces)
def buckle(points, onto, t, size=(4.6, 5.4, 1.2)):
    p = curve(points, 41)[int(t * 40)]; onto.data.calc_loop_triangles(); tree = BVHTree.FromPolygons([v.co for v in onto.data.vertices], [q.vertices for q in onto.data.loop_triangles]); at, n, *_ = tree.find_nearest(p)
    d = (curve(points, 41)[min(40, int(t * 40) + 1)] - curve(points, 41)[max(0, int(t * 40) - 1)]).normalized(); y = n.cross(d).normalized(); x = y.cross(n); R = Matrix((x, y, n)).transposed().to_4x4()
    bm = bmesh.new(); add_shape(bm, block((0, 0, 1.2), size, bevel=.4)); add_shape(bm, block((0, 0, 1.9), (size[0] * .3, size[1] * .7, .9), bevel=.2)); bm.transform(Matrix.Translation(at) @ R); return new_object('buckle', bm)
def join(name, objects):
    bm = bmesh.new()
    for o in objects: bm.from_mesh(o.data)
    drop(*objects); return new_object(name, bm)
def hard(name, shapes, extra=(), angle=35):
    o = join(name, [temp(shapes), *extra]); return finish(o, angle)

# ---------------------------------------------------------------- heads
def head(name, human, brows=.34, lips=.72, beard=0.0, soot=0.0):
    """A face with eyes. Brows, lips and stubble are painted on the points."""
    v, f = human.part('head'); o = mesh(name, v, f)
    # Close the neck lower down, so that it ends inside the collar.
    bm = bmesh.new(); bm.from_mesh(o.data); rim = [e for e in bm.edges if e.is_boundary and e.verts[0].co.z < 158 and e.verts[1].co.z < 158]
    r = bmesh.ops.extrude_edge_only(bm, edges=rim); bmesh.ops.translate(bm, verts=[q for q in r['geom'] if isinstance(q, bmesh.types.BMVert)], vec=(-1, 0, -7)); bm.to_mesh(o.data); bm.free()
    eyes = [human.v[np.unique(human.faces[human.eye & (human.side[human.faces[:, 0]] == s)])] for s in (-1, 1)]; middle = [Vector((e.min(0) + e.max(0)) / 2) for e in eyes]; size = max((e.max(0) - e.min(0))[2] for e in eyes) / 2
    balls = []
    for c in middle:
        bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=20, v_segments=16, radius=size * .985, matrix=Matrix.Translation(c) @ Matrix.Rotation(math.pi / 2, 4, 'Y')); balls.append(new_object('eye', bm))
    n = len(o.data.vertices); all_ = join(name, [o, *balls]); nose = max(v.co.x for v in all_.data.vertices)
    ez = middle[0].z; ey = abs(middle[0].y); k = size / 1.25; mouth = human.where['oris05']
    def paint(p):
        for c in middle:
            d = p - c
            if d.length < size * 1.0 and d.x > 0:
                a = math.hypot(d.y, d.z) / size
                return .06 if a < .24 else (.42 if a < .5 else 1.12)
        g = 1.0; y, z = abs(p.y), p.z
        if p.x > middle[0].x - 1.5 * k:
            arch = ez + (2.35 - .05 * (y / k - 3.4) ** 2) * k; g *= 1 - (1 - brows) * math.exp(-((z - arch) / (.42 * k)) ** 2) * (1 if 1.3 * k < y < 5.2 * k else 0)
            g *= 1 - .22 * math.exp(-((z - ez + 1.5 * k) / (1.0 * k)) ** 2 - ((y - ey) / (2.2 * k)) ** 2)                          # tired eyes
            m = ez - 6.9 * k; g *= 1 - (1 - lips) * math.exp(-((z - m) / (.75 * k)) ** 2) * (1 if y < 2.4 * k else 0)
            if beard and z < ez - 3.6 * k: g *= 1 - beard * min(1, (ez - 3.6 * k - z) / (3 * k)) * (.8 + .3 * noise.noise(p * 2))
        if soot: g *= 1 - soot * max(0, noise.noise(p * .22))
        return g
    modify(all_, 'TRIANGULATE'); shade(all_, reach=7, rays=36, paint=paint, floor=.3); local(all_, 'head'); return finish(all_, 80)

def strands(name, human, rows, long=9.0, fall=.7, seed=1, back=0.0, lift=1.0, fringe=False):
    """Hair as many thin, tapering locks that grow from the scalp and fall."""
    v, f = human.part('head'); s = mesh('scalp', v, f); s.data.calc_loop_triangles(); tree = BVHTree.FromPolygons([q.co for q in s.data.vertices], [t.vertices for t in s.data.loop_triangles]); top = max(q[2] for q in v); c = Vector((human.where['head'][0] + 1, 0, top - 9.5))
    pts, faces = [], []; rng = np.random.default_rng(seed)
    # A cap under the locks, so that no scalp shows.
    cap = [i for i, p in enumerate(v) if p[2] > top - 5 or (p[0] < c.x - 1 and p[2] > top - 15) or (p[2] > top - 11 and p[0] < c.x + 3 and abs(p[1]) > 6)]; keep = set(cap); capf = [q for q in f if all(i in keep for i in q)]
    capo = swell(mesh('cap', v, capf), .7)
    for i in range(rows):
        a, h = rng.uniform(0, 2 * math.pi), rng.uniform(-.25, 1); d = Vector((math.cos(a) * math.sqrt(1 - max(0, h) ** 2), math.sin(a) * math.sqrt(1 - max(0, h) ** 2), h))
        if d.x > .55 and h < .55 or fringe and (d.x < .3 or h < .5): continue
        hit = tree.ray_cast(c + d * 30, -d, 40)
        if not hit[0]: continue
        p, n = hit[0] + hit[1] * .5, hit[1]; L = long * rng.uniform(.6, 1.15); w = rng.uniform(.7, 1.3); down = Vector((-.25 - back, rng.normal() * .25, -1)); part_ = Vector((0, math.copysign(.6, d.y), 0)); g = (n * lift * .5 + part_ * .5 + Vector((rng.normal() * .3, rng.normal() * .3, 0))).normalized(); base = len(pts); steps = 6
        for j in range(steps + 1):
            t = j / steps; side = g.cross(n).normalized() * w * (1 - t) ** .6 * (1.1 - .3 * t)
            pts.extend([p - side, p + n * .35 * (1 - t), p + side])
            g = (g + down * fall * .34).normalized(); q = p + g * L / steps; near = tree.find_nearest(q)
            if (q - near[0]).dot(near[1]) < 1: q = near[0] + near[1] * (1 + .5 * t)
            p = q
        for j in range(steps):
            for e in (0, 1): faces.append((base + j * 3 + e, base + j * 3 + e + 1, base + j * 3 + e + 4, base + j * 3 + e + 3))
    drop(s); o = join(name, [mesh('l', pts, faces), *([] if fringe else [capo])]); drop(*([capo] if fringe else [])); shade(o, reach=6, rays=24, floor=.12, paint=lambda p: .75 + .5 * abs(noise.noise(p * 1.3))); local(o, 'head'); return finish(o, 80)

# ---------------------------------------------------------------- cloth
def sleeve(name, joint, rings, rows=34, cols=44, slack=.2, pins=(1, 1), dome=0, faces=2600, inner=None, seed=0):
    """A tube of cloth with real folds. rings: (z, radius x, radius y, shift x) from top to bottom."""
    zs = [r[0] for r in rings]
    def at(u, t):
        z = zs[0] + (zs[-1] - zs[0]) * t; k = next((i for i in range(len(zs) - 2) if z >= zs[i + 1]), len(zs) - 2); q = (z - zs[k]) / (zs[k + 1] - zs[k]); a, b = rings[k], rings[k + 1]; a_ = u * 2 * math.pi; rx, ry, sx = (a[i] + (b[i] - a[i]) * q for i in (1, 2, 3))
        w = 1 + .035 * noise.noise(Vector((math.cos(a_) * 2 + seed, math.sin(a_) * 2, z * .12)))
        return Vector((sx + rx * math.cos(a_) * w, ry * math.sin(a_) * w, z))
    o = sheet(name, rows, cols, at, wrap=True)
    core = temp([limb((a[3], 0, a[0]), (b[3], 0, b[0]), min(a[1], a[2]) * .8, min(b[1], b[2]) * .8) for a, b in zip(rings, rings[1:])]) if inner is None else inner
    top, end = zs[0], zs[-1]; L = top - end
    drape(o, lambda p: max(pins[0] * max(0, 1 - (top - p.z) / (L * .06)), pins[1] * max(0, 1 - (p.z - end) / (L * .06))), [core], frames=26, slack=slack, weight=.5, gap=.4)
    if dome:      # a rounded top, so the shoulder stays whole when the arm lifts
        bm = bmesh.new(); bm.from_mesh(o.data); rim = [e for e in bm.edges if e.is_boundary and e.verts[0].co.z > top - L * .1]; c = Vector((rings[0][3], 0, top))
        for k in range(1, 5):
            r = bmesh.ops.extrude_edge_only(bm, edges=rim); vs = [q for q in r['geom'] if isinstance(q, bmesh.types.BMVert)]; rim = [q for q in r['geom'] if isinstance(q, bmesh.types.BMEdge)]; a = k / 4 * math.pi / 2; s0 = math.cos((k - 1) / 4 * math.pi / 2)
            for q in vs: q.co = c + Vector(((q.co.x - c.x) * max(.02, math.cos(a)) / s0, q.co.y * max(.02, math.cos(a)) / s0, dome * math.sin(a)))
        bm.to_mesh(o.data); bm.free()
    drop(core); modify(o, 'SUBSURF', levels=1); thin(o, faces); shade(o, reach=7, rays=30, floor=.1); return finish(o, 80)

def jacket(name, human, grow=2.0, slack=.1, faces=6000, extra=(), low=94, reach_up=158, folds=1.0, voxel=1.5):
    """The upper body in heavy cloth, with a collar. extra adds padding under it."""
    v, f = human.part('torso'); keep = v[:, 2] > low - 14; body = mesh('b', v, [q for q in f if keep[q].all()]); modify(body, 'SOLIDIFY', thickness=3, offset=-1)
    solid = blob('solid', [body, temp([ball((0, 0, 98), (11.5, 15.5, 9)), ball((-.5, 0, 112), (10, 13.4, 16)), ball((.5, 0, 133), (11.4, 16, 16)), limb((0, 0, 136), (0, 0, 153), 8, 6.4), *mirror([ball((-.5, 19.5, 141), (7.4, 6.2, 7.2)), limb((0, 6, 146), (-.5, 18, 143), 6.5, 6.2)]), *extra])], voxel=1.3, smooth=6)
    o = solid.copy(); o.data = solid.data.copy(); o.name = name; bpy.context.scene.collection.objects.link(o); modify(o, 'REMESH', mode='VOXEL', voxel_size=voxel); swell(o, grow)
    drape(o, lambda p: max(0, 1 - (p.z - low) / 5) + max(0, (p.z - 147) / 5) + .5 * max(0, (abs(p.y) - 21) / 4) + .06 * max(0, (p.z - 120) / 20), [solid], frames=22, slack=slack * folds, weight=.35, gap=.5)
    drop(body, solid); modify(o, 'SMOOTH', factor=.4, iterations=1); thin(o, faces); return o

def tailor(o):
    """Collar, zip, seams and pockets for a jacket that is already in place."""
    ring = lambda z, rx, ry, x=0: [(x + rx * math.cos(a), ry * math.sin(a), z) for a in np.linspace(0, 2 * math.pi, 9)]
    bits = [strap([(20, 0, z) for z in (94, 108, 122, 136, 147)], o, 1.5, .5, .15, 34), strap([(20, 2.6, z) for z in (94, 108, 122, 136, 147)], o, .5, .3, .1, 34), strap([(20, -2.6, z) for z in (94, 108, 122, 136, 147)], o, .5, .3, .1, 34), strap(ring(95.5, 20, 24), o, 3.6, .5, .1, 64), strap(ring(121, 22, 24), o, .5, .3, .05, 64)]
    for s in (-1, 1): bits += [strap([(20, 6 * s, 135), (20, 10 * s, 134.4), (18, 14 * s, 133)], o, 3.4, .6, .2, 12), strap([(20, 6 * s, 131), (20, 10 * s, 130.4), (18, 14 * s, 129)], o, 6.4, .5, .1, 12), strap([(20, 7 * s, 109), (18, 11 * s, 105), (15, 15 * s, 102)], o, 1.6, .5, .15, 12), strap([(12, 13 * s, 150), (3, 17 * s, 151), (-10, 14 * s, 146)], o, .6, .3, .1, 20)]
    collar = sheet('collar', 8, 48, lambda u, v: Vector((.8 + math.cos(math.pi * 2 * (.02 + u * .96)) * (8.2 + 1.5 * v), math.sin(math.pi * 2 * (.02 + u * .96)) * (8.0 + 1.5 * v), 148.5 + 7.5 * v + .8 * math.cos(math.pi * 2 * u) * -v))); drape(collar, lambda p: max(0, 1 - (p.z - 148.5) / 3), frames=10, slack=.06, weight=.3); modify(collar, 'SOLIDIFY', thickness=1, offset=0)
    name = o.name; o.name = 'x'; new = join(name, [o, collar, *bits]); modify(new, 'TRIANGULATE'); return new

def coat_skirt(name, long, spread, flare, legs, top=98, rows=54, cols=76, wind=(1, .15, 0, .12), hem=5, tears=0, faces=5200, slit=False):
    def at(u, v):
        a = math.radians(180 + (u - .5) * 2 * spread); r = flare * v ** 1.15 + 1.6 * math.sin(u * 26) * v
        return Vector((-1.5 + math.cos(a) * (13.5 + r), math.sin(a) * (17.5 + r * .92), top - long * v))
    o = sheet(name, rows, cols, at)
    if tears or slit:
        bm = bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table()
        rag = lambda c: (c.z < top - long + hem * (.6 + 1.6 * abs(noise.noise(Vector((c.x * .16, c.y * .16, tears)))) + 1.4 * max(0, noise.noise(Vector((c.x * .55, c.y * .55, 4)))))) or (slit and abs(c.y) < .5 and c.x < 0 and c.z < top - long * .45)
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if rag(f.calc_center_median())], context='FACES'); bm.to_mesh(o.data); bm.free()
    drape(o, lambda p: max(0, 1 - (top - p.z) / 3), [legs], frames=44, slack=.05, weight=1, gap=.7, wind=wind)
    modify(o, 'SOLIDIFY', thickness=.7, offset=0); modify(o, 'SUBSURF', levels=1); thin(o, faces); shade(o, [legs], reach=14, rays=32, floor=.1, paint=lambda p: .82 + .3 * min(1, (p.z - top + long) / 30) + .16 * noise.noise(p * .2)); local(o, 'coat'); return finish(o, 80)

def hood_up(name, human, peak=6, faces=3600, wide=1.0):
    top = human.v[human.region == 'head'][:, 2].max(); hv, hf = human.part('head'); inner = mesh('h', hv, hf); modify(inner, 'SOLIDIFY', thickness=1, offset=1)
    bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=56, v_segments=40, radius=1)
    for v in bm.verts:
        x, y, z = v.co; v.co = Vector((2.5 + x * (16.5 if x > 0 else 14) - max(0, z) * max(0, -x) * peak + 2.0 * max(0, z) * max(0, x), y * 11.8 * wide * (1 - .16 * max(0, z)), top - 14 + z * (17.5 if z > 0 else 17)))
    cut = lambda c: c.x > 7.0 and (c.y / 8.6) ** 2 + ((c.z - (top - 14.5)) / 13.2) ** 2 < 1 or c.z < top - 28
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if cut(f.calc_center_median())], context='FACES'); o = new_object(name, bm)
    drape(o, lambda p: .55 * max(0, (p.x - 8) / 5) + max(0, 1 - (p.z - top + 28) / 3) + .12 * max(0, (p.z - top + 4) / 4), [inner], frames=20, slack=.05, weight=.25, gap=.6)
    modify(o, 'SOLIDIFY', thickness=1.1, offset=0); modify(o, 'SUBSURF', levels=1); thin(o, faces); shade(o, [inner], reach=12, rays=34, floor=.04); drop(inner); local(o, 'head'); return finish(o, 80)

def scarf(name, rings, faces=3000, seed=0, joint='head', inner=None):
    """Loops of thick cloth around the neck: (z, radius, thickness, tilt)."""
    core = inner or temp([limb((-1, 0, 136), (1, 0, 160), 7, 6.2)]); parts = []
    for k, (z, r, t, tilt) in enumerate(rings):
        def at(u, w, k=k, z=z, r=r, t=t, tilt=tilt):
            a, b = u * 2 * math.pi, w * 2 * math.pi; q = t * (1 + .25 * noise.noise(Vector((math.cos(a) * 1.4 + k * 5 + seed, math.sin(a) * 1.4, w * 2)))); R = r + q * math.cos(b)
            return Vector((1.2 + math.cos(a) * R * 1.02, math.sin(a) * R * .98, z + tilt * math.cos(a) + 1.1 * math.sin(a * 2 + k) + q * 1.15 * math.sin(b)))
        o = sheet('ring', 18, 64, at, wrap=True); drape(o, lambda p: .02, [core], frames=16, slack=.2, weight=.15, gap=.4); parts.append(o)
    o = join(name, parts); thin(o, faces); shade(o, reach=8, rays=32, floor=.06)
    if inner is None: drop(core)
    local(o, joint); return finish(o, 80)

# ---------------------------------------------------------------- armour cut from the body itself
def shell(human, test, *regions, side=0, off=1.2, thick=1.2, level=1, grow=None):
    """A plate that follows the body: the skin where test(point) is true, lifted off and thickened."""
    v, f = human.part(*regions, side=side); m = mesh('s', v, f); c = [np.mean(v[q], 0) for q in f]; bm = bmesh.new(); bm.from_mesh(m.data); bm.faces.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[q for q in bm.faces if not test(q.calc_center_median())], context='FACES'); bm.to_mesh(m.data); bm.free(); modify(m, 'SMOOTH', factor=.5, iterations=6); swell(m, off)
    modify(m, 'SOLIDIFY', thickness=thick, offset=1); modify(m, 'BEVEL', width=.25, segments=1, limit_method='ANGLE')
    if level: modify(m, 'SUBSURF', levels=level)
    return m

def suit(name, human, joint, *regions, side=0, grow=.2, ribs=.5, faces=2600, squash=1.0, long=1.0):
    """Synthetic muscle: the body drawn tight, with cords running along it."""
    v, f = human.part(*regions, side=side); o = mesh(name, v, f); modify(o, 'SUBSURF', levels=1); n = [q.normal.copy() for q in o.data.vertices]; c = Vector(JOINT[joint]); c.y *= side or 1
    for q, d in zip(o.data.vertices, n):
        a = math.atan2(q.co.y - c.y, q.co.x - c.x); w = math.sin(a * 11 + q.co.z * .22 + 2 * noise.noise(q.co * .09)); q.co += d * (grow + ribs * (abs(w) - .7))
        if q.co.z % 9 < .9: q.co -= d * ribs * .8
    thin(o, faces); shade(o, reach=6, rays=28, floor=.08); x, y, z = JOINT[joint]; move(o, (-x, -y * (side or 1), -z)); o.data.transform(Matrix.Diagonal((squash, squash, long, 1))); return finish(o, 70)

def plated(name, joint, pieces, side=0, wear=.3, faces=None, others=(), squash=1.0, long=1.0, angle=45):
    o = join(name, pieces); modify(o, 'TRIANGULATE')
    if faces: thin(o, faces)
    shade(o, others, reach=9, rays=28, wear=wear, floor=.15); x, y, z = JOINT[joint]; move(o, (-x, -y * (side or 1), -z)); o.data.transform(Matrix.Diagonal((squash, squash, long, 1))); return finish(o, angle)

def tidy():
    """Removes the shapes that were only there to be cut from or draped over."""
    worn = {m for b in BODIES.values() for items in b.values() for m, _ in items} | {'gear_lantern_glow'}
    drop(*[o for o in bpy.data.objects if o.type == 'MESH' and o.name not in worn and o.name.split('.')[0] in SCRAPS])
SCRAPS = {'t', 'f', 'b', 's', 'h', 'x', 'worn', 'legs', 'up', 'solid', 'strap', 'buckle', 'm1', 'm2', 'l', 'cap', 'scalp', 'eye', 'ring'}

def pair(name, make):
    """Makes the left and the right one."""
    make(name + '_l', -1); make(name + '_r', 1)

# ---------------------------------------------------------------- everyone
def people():
    man, woman, old, child = Human('man', fist=(1,)), Human('woman'), Human('old'), Human('child')
    loose = Human('man')
    head('face_man', man, beard=.3, soot=.12); head('face_woman', woman, brows=.42, lips=.6); head('face_old', old, brows=.7, lips=.8, beard=.18, soot=.2); head('face_child', child, brows=.5, lips=.66)
    strands('hair_short', man, 620, 7.5, .75, 3); strands('hair_fringe', man, 900, 6.5, 1.0, 12, lift=.2, fringe=True); strands('hair_child', child, 700, 9.5, .9, 5, lift=1.2); strands('hair_old', old, 520, 15, 1.0, 9)
    tied = strands('hair_tied', woman, 620, 9, .9, 7, back=1.0, lift=.35)
    bun = temp([ball((-12.4, 0, 14), (4.2, 4.8, 4.4)), limb((-12, 1, 14), (-15, 3, 4), 1.6, .4), limb((-12, -1, 13), (-16, -2, 1), 1.5, .3), limb((-9, 0, 13), (-12, 0, 14), 3, 2.6)]); 
    for v in bun.data.vertices: v.co += v.normal * .35 * math.sin(v.co.z * 4 + v.co.y * 3)
    shade(bun, reach=6, rays=20, floor=.2); finish(bun, 80); both = join('hair_tied', [tied, bun]); both.name = 'hair_tied'; finish(both, 80)

    # Clothes that everybody shares.
    sleeve('upperarm', 'upperarm', [(1, 6.9, 6.6, 0), (-10, 6.7, 6.5, 0), (-28, 5.7, 5.6, 0), (-30, 5.5, 5.4, 0)], slack=.17, dome=6.2)
    sleeve('forearm', 'forearm', [(3, 5.6, 5.5, 0), (-8, 5.7, 5.5, .2), (-20, 4.7, 4.4, 0), (-25, 4.2, 3.8, 0)], slack=.22, seed=4)
    sleeve('thigh', 'thigh', [(4, 9.0, 8.6, -.6), (-16, 8.8, 8.2, 0), (-40, 6.6, 6.5, .2), (-46, 6.4, 6.4, 0)], rows=40, slack=.13, seed=9)
    sleeve('shin', 'shin', [(4, 6.6, 6.5, 0), (-10, 6.9, 6.5, -.8), (-22, 6.4, 6.2, -.8), (-27, 5.9, 5.7, -.6)], slack=.2, seed=13, faces=2000)
    v, f = man.part('torso', 'thigh'); hips = blob('pelvis', [temp([ball((0, 0, 92), (11.8, 16.6, 11)), ball((-4, 0, 88), (10.5, 15.5, 9)), limb((0, 0, 92), (0, 0, 103), 11, 11.5), *mirror([limb((0, 9, 92), (0, 9.2, 84), 9.2, 9)])])], voxel=1.1, smooth=5); swell(hips, .4)
    modify(hips, 'REMESH', mode='VOXEL', voxel_size=1.2); drape(hips, lambda p: max(0, (p.z - 98) / 5) + max(0, 1 - (p.z - 80) / 6) + .05, frames=12, slack=.06, weight=.1); thin(hips, 2600); shade(hips, reach=9, floor=.12); local(hips, 'pelvis'); finish(hips, 80)
    for name, h, close in (('hand', loose, 0), ('hand_grip', man, 1)):
        def hand(n, s, h=h):
            v, f = h.part('hand', 'forearm', side=s); keep = v[:, 2] < 94; o = mesh(n, v, [q for q in f if keep[q].all()]); shade(o, reach=5, rays=34, floor=.25, paint=lambda p: .95 + .25 * noise.noise(p * .8)); x, y, z = JOINT['hand']; move(o, (-x, -s * y, -z)); return finish(o, 80)
        if close: hand('hand_grip_r', 1)
        else: pair('hand', hand)
    boots(man)

    # Upper bodies.
    torso = tailor(jacket('torso', man)); shade(torso, reach=10, floor=.1); base = torso.copy(); base.data = torso.data.copy(); bpy.context.scene.collection.objects.link(base); base.name = 'worn'
    legs = blob('legs', [temp([ball((0, 0, 93), (12, 17, 11)), *mirror([limb((0, 9, 90), (0, 9.5, 8), 9.5, 7.5)])])], voxel=2, smooth=3)
    wide = jacket('torso_shawl', old, grow=2.4, slack=.12); 
    def mantle(name, joint_mesh, reach, drop_, slack, n=70, tear=3):
        def at(u, v):
            a = u * 2 * math.pi; r = 8.5 + reach * v; return Vector((1 + math.cos(a) * r * .84, math.sin(a) * r * 1.12, 156 - 3 * v - drop_ * v * v))
        o = sheet(name, 44, n, at, wrap=True); bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.delete(bm, geom=[q for q in bm.faces if (lambda c: math.hypot(c.x, c.y) > (8.5 + reach) * (.93 - .3 * max(0, noise.noise(c * .11 + Vector((tear, 0, 0))))))(q.calc_center_median())], context='FACES'); bm.to_mesh(o.data); bm.free()
        arms = temp([*mirror([limb((0, 21, 141), (0, 21, 95), 6.8, 5)])]); drape(o, lambda p: max(0, 1 - (math.hypot(p.x - 1, p.y) - 8) / 2.5), [joint_mesh, arms], frames=46, slack=slack, weight=1.1, gap=.8); modify(o, 'SOLIDIFY', thickness=.8, offset=0); modify(o, 'SMOOTH', factor=.4, iterations=1); return o, arms
    shawl, a1 = mantle('m1', wide, 36, 10, .05); o = join('torso_shawl', [wide, shawl]); o.name = 'torso_shawl'; drop(a1); thin(o, 8200); shade(o, reach=12, floor=.08); local(o, 'spine'); finish(o, 80)
    small = jacket('torso_poncho', child, grow=2.0); poncho, a2 = mantle('m2', small, 52, 14, .04, tear=9); o = join('torso_poncho', [small, poncho]); o.name = 'torso_poncho'; drop(a2); thin(o, 8000); shade(o, reach=12, floor=.08); local(o, 'spine'); finish(o, 80)
    cape, a3 = mantle('cape', base, 17, 4, .06, tear=17); drop(a3); modify(cape, 'SUBSURF', levels=1); thin(cape, 4200); shade(cape, [base], reach=10, floor=.08); local(cape, 'spine'); finish(cape, 80)
    coat_skirt('coat_long', 78, 134, 13, legs, tears=3, slit=True); coat_skirt('coat_short', 46, 128, 8, legs, rows=36, tears=8, faces=3400, wind=(1, 0, 0, .05)); coat_skirt('coat_lab', 66, 142, 7, legs, rows=48, tears=0, wind=(1, 0, 0, .04))
    hood_up('hood', man); hood_up('hood_old', old, 9, wide=1.06)
    scarf('scarf', [(151, 11.6, 3.8, -1.5), (155.5, 10.6, 3.6, -2.4), (159.5, 10.4, 3.0, -2.6)]); scarf('scarf_low', [(150.5, 11.4, 3.4, -2.6), (154, 10.8, 3, -2)], 2200, 3, 'spine')
    gear(base, legs, man); local(torso, 'spine'); finish(torso, 80); machines(man, legs); drop(base, legs); tidy()

def boots(man):
    def make(name, s):
        v, f = man.part('foot', side=s); foot = mesh('f', v, f); swell(foot, 1.2); modify(foot, 'SOLIDIFY', thickness=1.5, offset=-1); y = 9 * s; toe = max(p[0] for p in v); heel = min(p[0] for p in v); mid = float(np.mean(v[v[:, 2] < 4][:, 1]))
        out = math.atan2(float(np.mean(v[v[:, 0] > toe - 6][:, 1])) - mid, toe - (toe + heel) / 2)
        o = blob('up', [foot, temp([limb((-.5, y, 12), (-.5, y, 5), 5.6, 5.6), ball((toe - 5, float(np.mean(v[v[:, 0] > toe - 8][:, 1])), 3.6), (6.2, 5.2, 4.0)), limb((heel + 5, mid, 3.4), (toe - 7, mid + (toe - 9) * math.tan(out) * .4, 3.6), 4.6, 4.8)])], voxel=.8, smooth=4, faces=1700); swell(o, .5)
        # A thick sole cut from the outline of the boot.
        low = np.array([q.co for q in o.data.vertices if q.co.z < 5]); cx, cy = low[:, 0].mean(), low[:, 1].mean(); ang = np.arctan2(low[:, 1] - cy, low[:, 0] - cx); rim = []
        for k in range(28):
            a = -math.pi + (k + .5) * 2 * math.pi / 28; near = low[np.abs((ang - a + math.pi) % (2 * math.pi) - math.pi) < .2]; r = np.hypot(near[:, 0] - cx, near[:, 1] - cy).max() + .15 if len(near) else 5; rim.append((cx + r * math.cos(a), cy + r * math.sin(a)))
        pts = [(x, q, z) for z in (2.6, 1.6, 1.5, 0) for x, q in ([((x - cx) * (.95 if z == 1.6 else 1) + cx, (q - cy) * (.95 if z == 1.6 else 1) + cy) for x, q in rim])]; faces = [(r * 28 + k, r * 28 + (k + 1) % 28, r * 28 + 28 + (k + 1) % 28, r * 28 + 28 + k) for r in range(3) for k in range(28)] + [tuple(range(28))[::-1], tuple(range(84, 112))]
        sole = mesh('sole', pts, faces); treads = temp([block((heel + 3 + i * 3.6, mid, .3), (1.7, 8.4, 1.4), (0, 0, 0), .2) for i in range(int((toe - heel - 6) / 3.6) + 1) if abs(heel + 3 + i * 3.6 - 2) > 3])
        laces = [strap([(8.6 - i * 1.6, mid - 4, 6 + i * 1.7), (9.6 - i * 1.9, mid, 8.6 + i * 1.8), (8.6 - i * 1.6, mid + 4, 6 + i * 1.7)], o, .8, .5, .1, 10) for i in range(4)]
        b = join(name, [o, sole, treads, *laces]); modify(b, 'TRIANGULATE'); shade(b, reach=6, wear=.12, floor=.12); x, _, z = JOINT['foot']; move(b, (-x, -y, -z)); finish(b, 50)
    pair('boot', make)
    # The shaft of the boot belongs to the shin.
    body = sleeve('t', 'shin', [(-20, 6.9, 6.7, -.8), (-24, 6.6, 6.5, -.8), (-33, 5.5, 5.4, -.5), (-41, 5.6, 5.6, -.4)], rows=26, slack=.07, faces=1500, seed=21)
    straps = [strap([(8 * math.cos(a), 8 * math.sin(a), z) for a in np.linspace(0, 2 * math.pi, 7)], body, 2.0, .6, .1, 22) for z in (-23, -30, -37)]
    clips = temp([block((-.8, s * r, z), (3, 1.2, 2.6), bevel=.3) for s in (-1, 1) for z, r in ((-23, 7.0), (-30, 6.3), (-37, 6.0))]); b = join('boot_shaft', [body, *straps, clips]); modify(b, 'TRIANGULATE'); shade(b, reach=6, wear=.12, floor=.12); finish(b, 50)

def gear(torso, legs, man):
    """What the wanderer carries. Straps lie on the jacket."""
    x0 = 13
    cross = [(6, -13, 150), (12, -9, 143), (15, 1, 130), (13, 12, 116), (4, 18, 108)]; other = [(6, 13, 150), (11, 11, 143), (13, 11, 130), (12, 12, 118), (5, 16, 108)]; left = [(6, -10, 150), (11, -11, 140), (13, -11, 130), (12, -12, 118), (5, -16, 108)]; band = [(12, -12, 131), (14, 0, 129.5), (12, 12, 131)]
    straps = [strap(cross, torso, 4.2), strap(other, torso, 3.2, off=.9), strap(left, torso, 3.2, off=.9), strap(band, torso, 2.2, off=1.2, n=20)]
    clips = [buckle(cross, torso, .42, (5.6, 6, 1.4)), buckle(other, torso, .55, (3.6, 4.4, 1.1)), buckle(left, torso, .55, (3.6, 4.4, 1.1)), buckle(band, torso, .5, (3, 3.2, 1.2))]
    cells = temp([q for i in range(3) for q in (tube((15.8 - i * 1.4, 3.2 + i * 3.2, 125.6 - i * 4.4), (16.4 - i * 1.4, 1.4 + i * 3.2, 131.6 - i * 4.4), 1.25, 1.25), tube((16.4 - i * 1.4, 1.35 + i * 3.2, 131.7 - i * 4.4), (16.5 - i * 1.4, 1.1 + i * 3.2, 132.6 - i * 4.4), .9, .9))])
    pouch = temp([block((14.2, -11, 116), (4.4, 7.4, 9), (0, -5, 22), 1.1), block((15.6, -11.7, 119), (3.4, 7.8, 3.6), (0, -5, 22), .8), tube((17.2, -12.4, 118), (18, -12.8, 118), .7, .7)])
    plated('gear_chest', 'spine', [*straps, *clips, cells, pouch], wear=.35, others=[torso])
    # Backpack: a hard frame, a soft roll, a coil and an air unit.
    frame = [block((-20, 0, 126), (10, 25, 36), (0, -4, 0), 2.4), block((-26.2, 0, 128), (4.4, 19, 25), (0, -4, 0), 1.8), block((-28.4, 0, 136), (1.6, 14, 5), (0, -4, 0), .6), block((-27.8, 0, 121), (2.6, 15, 9), (0, -4, 0), .9), *[block((-28.8, 0, 126.5 + 1.9 * i), (1.4, 13, .8), (0, -4, 0), .25) for i in range(4)],
             tube((-29.1, -4, 121), (-29.8, -4, 121), 2.6, 2.4), tube((-29.1, 4, 121), (-29.8, 4, 121), 2.6, 2.4), tube((-29.3, 4, 121), (-30.4, 4, 121), 1.2, 1.2), *mirror([tube((-15, 10.5, 106), (-16, 10.5, 150), 1.2, 1.2), block((-21, 14.4, 118), (8, 4.6, 15), (0, -4, 0), 1.2), block((-21, 16.4, 121), (6.6, 1.4, 5), (0, -4, 0), .4)]), tube((-16, -10.5, 149), (-16, 10.5, 149), 1.2, 1.2),
             limb((-22, 13.6, 110), (-20.5, 14.2, 146), 2.5, 2.5), tube((-20.5, 14.2, 146), (-20.4, 14.3, 151), 1.1, 1.1), tube((-21.9, 13.6, 116), (-21.8, 13.7, 117.6), 2.9, 2.9), tube((-21, 14, 136), (-20.9, 14, 137.6), 2.9, 2.9)]
    hose = [limb(a, b, .85, .85) for a, b in zip(*(lambda c: (c, c[1:]))(curve([(-20.4, 14.3, 151), (-15, 15, 157), (-6, 13, 155), (2, 12, 150), (8, 9, 146)], 22)))]
    roll = sheet('roll', 40, 40, lambda u, v: Vector((-20 + 5.4 * math.cos(u * 6.2832) * (1 - .12 * abs(2 * v - 1) ** 6), -21 + 42 * v, 104.5 + 5.0 * math.sin(u * 6.2832) * (1 - .12 * abs(2 * v - 1) ** 6))), wrap=True); drape(roll, lambda p: 1 if abs(abs(p.y) - 11) < 1.4 else .08, frames=18, slack=.2, weight=.2); modify(roll, 'SOLIDIFY', thickness=.8, offset=0); thin(roll, 2200)
    ends = temp([tube((-20, s * 20.2, 104.5), (-20, s * 20.8, 104.5), r, r) for s in (-1, 1) for r in (4.4, 3.2, 2)]); bands = [strap([(-20 + 7 * math.cos(a), y, 104.5 + 7 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 7)], roll, 2, .6, .1, 24) for y in (-11, 11)]
    plated('pack', 'spine', [temp(frame), temp(hose)], wear=.4, others=[torso]); r = join('pack_roll', [roll, ends, *bands]); modify(r, 'TRIANGULATE'); shade(r, [torso], reach=8, floor=.1); local(r, 'spine'); finish(r, 70)
    # Belt, bracer, knee and shin.
    waist = strap([(16 * math.cos(a), 20 * math.sin(a), 101) for a in np.linspace(0, 2 * math.pi, 9)], torso, 5, .9, .4, 60)
    bags = [block((9, 17.4, 97), (8, 5, 10), (0, 0, -26), 1.3), block((9.6, 18.4, 100.6), (8.6, 4.6, 3.4), (0, 0, -26), .9), block((-3, 20.4, 97), (9, 4.6, 11), (0, 0, 8), 1.3), block((-3, 21, 101), (9.6, 4.4, 3.4), (0, 0, 8), .9), block((8, -18.4, 97.5), (7, 4.6, 9), (0, 0, 28), 1.2), tube((-6, -19.5, 102), (-6, -20.5, 88), 2.6, 2.3), tube((-6, -19.5, 102), (-6, -19.4, 104), 1.8, 1.8), block((16.4, 0, 101), (1.6, 7, 6), (0, 0, 0), .5), block((17.2, 0, 101), (1, 4, 3), (0, 0, 0), .3)]
    plated('belt', 'pelvis', [waist, temp(bags)], wear=.35, others=[torso])
    plated('gear_arm', 'forearm', [temp([block((4.7, 21, 105), (2, 6.6, 15), (0, 5, 0), .8), block((5.8, 21, 106), (1, 4.4, 8), (0, 5, 0), .3), *[block((6.4, 21, 103.6 + 1.7 * i), (.5, 3.2, .7), (0, 5, 0), .1) for i in range(4)], tube((5.6, 21, 100.4), (6.8, 21, 100.4), 1.3, 1.3), *[tube((0, 21, z), (0, 21, z - 2), 6.3, 6.2) for z in (112, 100)], limb((2, 26.4, 112), (1.6, 25.8, 99), .7, .7)])], side=1, wear=.4)
    knee = [ball((6.6, 9, 49.5), (3.2, 6, 6.6)), block((8.6, 9, 49.5), (2, 6, 5), (0, 0, 0), .8), block((6.6, 9, 41.6), (2.2, 9, 5), (0, 8, 0), .9), block((6.4, 9, 33), (2, 8.4, 11), (0, 5, 0), .9), block((7.4, 9, 33), (1.2, 4, 8), (0, 5, 0), .4), *[tube((-.6, 9, z), (-.6, 9, z - 1.8), 7.5, 7.4) for z in (43, 34)]]
    plated('gear_shin', 'shin', [temp(knee)], side=1, wear=.4)
    # The keeper's frame, worn over the shawl.
    plated('gear_lantern', 'spine', [temp([tube((-15, 12, 100), (-19, 14, 178), 1.4, 1.1), *[tube((-15 - .05 * z, 12 + .026 * z, 100 + z), (-15 - .05 * z, 12 + .026 * z, 102 + z), 1.9, 1.9) for z in (6, 28, 52, 74)], limb((-19, 14, 178), (-10, 18, 187), 1, .9), limb((-10, 18, 187), (3, 21.6, 184), .9, .8), tube((3, 21.6, 184), (3, 21.6, 176), .3, .3), tube((3, 21.6, 173), (3, 21.6, 177), 6.6, 1.4), tube((3, 21.6, 155), (3, 21.6, 157.6), 6, 6.6), tube((3, 21.6, 171.6), (3, 21.6, 173), 6.6, 6.6), *[tube((3 + 5.4 * math.cos(a), 21.6 + 5.4 * math.sin(a), 157), (3 + 5.4 * math.cos(a), 21.6 + 5.4 * math.sin(a), 172), .4, .4) for a in np.arange(.4, 6.5, 1.047)],
        block((-17, 0, 122), (10, 22, 28), (0, -4, 0), 2.2), block((-22.6, 0, 124), (2, 15, 18), (0, -4, 0), .8), *[limb((-20, -9 + 6 * i, 137), (-22, -9 + 6 * i, 146 + 3 * (i % 2)), 1.6, 1.6) for i in range(4)]])], wear=.35)
    g = temp([tube((3, 21.6, 158.5), (3, 21.6, 170.5), 3.4, 3.4)], 'gear_lantern_glow'); local(g, 'spine'); finish(g, 60)

def machines(man, legs):
    """The Guardian and the hunter: synthetic muscle under plates cut from the body's own surface."""
    slim = man
    for s, S in ((-1, 'l'), (1, 'r')):
        suit(f'upperarm_suit_{S}', slim, 'upperarm', 'upperarm', side=s, squash=.86); suit(f'forearm_suit_{S}', slim, 'forearm', 'forearm', side=s, squash=.86); suit(f'thigh_suit_{S}', slim, 'thigh', 'thigh', side=s, squash=.88, faces=3000); suit(f'shin_suit_{S}', slim, 'shin', 'shin', side=s, squash=.86)
        plated(f'forearm_plate_{S}', 'forearm', [shell(slim, lambda c: c.z < 113 and c.z > 93 and (c.y - 21 * s) * s > -1.4, 'forearm', side=s, off=.9, thick=1), shell(slim, lambda c: 104 < c.z < 115 and (c.y - 21 * s) * s < .5 and c.x < 0, 'forearm', side=s, off=.8, thick=.8), temp([limb((-5, 21 * s + s * 2, 112), (-6.6, 21 * s + s * 3, 128), 1.4, .15)])], side=s, squash=.94)
        plated(f'thigh_plate_{S}', 'thigh', [shell(slim, lambda c: 58 < c.z < 88 and (c.x > 2 or (c.y - 9 * s) * s > 3), 'thigh', side=s, off=.8, thick=1.2), shell(slim, lambda c: 55 < c.z < 78 and c.x < -3, 'thigh', side=s, off=.7, thick=.9)], side=s, squash=.94)
        plated(f'shin_plate_{S}', 'shin', [shell(slim, lambda c: 12 < c.z < 42 and c.x > -1.2, 'shin', side=s, off=.8, thick=1.1), shell(slim, lambda c: 24 < c.z < 42 and c.x < -2.4, 'shin', side=s, off=.8, thick=.9), temp([ball((5.4, 9 * s, 49), (3, 5, 6)), limb((7, 9 * s, 51), (9.5, 9 * s, 60), 1.8, .2)])], side=s, squash=.95)
        for style, spike in (('pauldron', 0), ('pauldron_spined', 1)):
            horn = [temp([limb((-1, 25 * s, 146), (-7 - 3 * i, (37 + 3 * i) * s, 164 - 9 * i), 2.6 - .4 * i, .1) for i in range(3)])] if spike else [temp([block((0, 28.4 * s, 139), (5, 1, 7), (-8 * s, 0, 0), .4)])]
            plated(f'{style}_{S}', 'upperarm', [shell(slim, lambda c: c.z > 135 and (c.y - 19 * s) * s > -2, 'upperarm', side=s, off=1.8, thick=1.5), shell(slim, lambda c: 127 < c.z < 134.5 and (c.y - 20 * s) * s > -1, 'upperarm', side=s, off=1.1, thick=1.1), *horn], side=s, squash=.98)
        # Blade feet: a split toe and a high heel.
        plated(f'foot_plate_{S}', 'foot', [temp([ball((-1, 9 * s, 8), (4.2, 3.8, 4.6)), limb((0, 9 * s, 7), (9, 10.6 * s, 3), 3, 2), limb((9, 10.6 * s, 3), (17, 12 * s, .9), 2, .5), limb((9, 9.4 * s, 3), (16.5, 8.4 * s, .9), 2, .5), limb((-2, 9 * s, 6), (-7, 9 * s, .7), 2.4, .7), block((5, 9.8 * s, 6), (9, 5, 2.6), (0, 24, 9 * s), .9)])], side=s)
        v, f = Human('man').part('hand', 'forearm', side=s); keep = v[:, 2] < 92; h = mesh(f'hand_claw_{S}', v, [q for q in f if keep[q].all()])
        for q in h.data.vertices:
            t = max(0, 82 - q.co.z); q.co.z -= t * .75; m = 1 - min(.45, t * .028); q.co.y = 21 * s + (q.co.y - 21 * s) * m
        for q in h.data.vertices: q.co += q.normal * .22 * math.sin(q.co.z * 2.4)
        shade(h, reach=5, wear=.2, floor=.12); x, y, z = JOINT['hand']; move(h, (-x, -s * y, -z)); finish(h, 60)
    o = suit('torso_suit', slim, 'spine', 'torso', ribs=.7, faces=5200, squash=.97)
    chest = [shell(slim, lambda c: 124 < c.z < 146 and c.x > 3 and abs(c.y) > .7 and abs(c.y) < 15, 'torso', off=1.1, thick=1.4), shell(slim, lambda c: 108 < c.z < 122 and c.x > 3 and abs(c.y) < 10 and (c.z % 7) > 1.6, 'torso', off=.7, thick=1), shell(slim, lambda c: 122 < c.z < 147 and c.x < -3 and abs(c.y) > 1.2 and abs(c.y) < 15, 'torso', off=1, thick=1.3)]
    spine = [q for i in range(9) for q in (block((-12.4 - 1.2 * math.sin(i * .4), 0, 104 + 5.4 * i), (3.4, 4.4, 3.4), (0, -8, 0), .8), limb((-13.4 - 1.2 * math.sin(i * .4), 0, 105 + 5.4 * i), (-17 - 1.2 * math.sin(i * .4), 0, 103.6 + 5.4 * i), 1, .3))]
    ring = [tube((.8, 0, 150), (1, 0, 152.6), 8, 7.4), tube((1, 0, 153.6), (1.2, 0, 155.2), 6.6, 6.4)]
    plated('plates', 'spine', [*chest, temp(spine + ring)], wear=.35)
    chest = [shell(slim, lambda c: 122 < c.z < 144 and c.x > 3 and 1.6 < abs(c.y) < 13 and (c.z + abs(c.y) * .7) % 6 > 1.5, 'torso', off=1.1, thick=1.6), shell(slim, lambda c: 118 < c.z < 146 and c.x < -3 and 1.5 < abs(c.y) < 14, 'torso', off=1, thick=1.4)]
    quills = [limb((-11, 0, 108 + 6 * i), (-24 - 4.4 * i + .35 * i * i, 0, 114 + 10.5 * i), 2.2, .12) for i in range(8)] + [q for s in (-1, 1) for i in range(4) for q in (limb((-8, (9 + 3 * i) * s, 146), (-20 - 5 * i, (13 + 8 * i) * s, 168 - 7 * i), 1.9, .1),)]
    plated('plates_spined', 'spine', [*chest, temp(quills + ring)], wear=.35)
    v, f = slim.part('torso', 'thigh'); keep = (v[:, 2] < 106) & (v[:, 2] > 80); o = mesh('b', v, [q for q in f if keep[q].all()]); modify(o, 'SOLIDIFY', thickness=2, offset=-1); b = blob('pelvis_suit', [o, temp([ball((0, 0, 92), (8.6, 13, 9)), limb((0, 0, 90), (0, 0, 104), 9, 9)])], voxel=1, smooth=4, faces=2400); drop(o); swell(b, .1); shade(b, reach=8, floor=.12); local(b, 'pelvis'); finish(b, 80)
    plated('hip_plates', 'pelvis', [temp([q for s in (-1, 1) for q in (block((1, 15.6 * s, 93), (13, 2, 13), (-10 * s, 0, 0), .9), block((9.6, 8 * s, 92), (2.2, 9, 11), (0, 8, 16 * s), .9), block((-10, 7 * s, 93), (2.2, 10, 12), (0, -8, -14 * s), .9))] + [block((11.6, 0, 91), (2, 5, 14), (0, 12, 0), .8)])], wear=.35)
    # Masks: a face worn smooth, with no eyes in it.
    def mask(name, melt):
        v, f = man.part('head'); h = mesh('h', v, f); h.data.calc_loop_triangles(); tree = BVHTree.FromPolygons([q.co for q in h.data.vertices], [t.vertices for t in h.data.loop_triangles]); c = Vector((2.5, 0, 166))
        bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=96, v_segments=72, radius=1)
        for q in bm.verts:
            d = q.co.normalized(); ear = abs(d.y) > .8 and abs(d.z) < .5; hit = tree.ray_cast(c + d * 30, -d, 40)[0]; r = (hit - c).length if hit else 11
            q.co = c + d * min(r, 7.9 if ear else 13 if d.z < -.5 else 99)
        o = new_object(name, bm); modify(o, 'SMOOTH', factor=.5, iterations=melt); swell(o, .7); drop(h); return o
    m = mask('mask_calm', 26); 
    for q in m.data.vertices:
        c = q.co
        if c.x > 4:       # a seam down the middle and around the jaw, cut into the mask
            line = min(abs(c.y), abs(math.hypot(c.y, (c.z - 167) * .72) - 7.4)); q.co -= q.normal * .4 * max(0, 1 - line / .45)
            slit = ((abs(c.y) - 3.2) / 2.3) ** 2 + ((c.z - 167.2 + .12 * (abs(c.y) - 3.2)) / .5) ** 2; q.co -= q.normal * 1.5 * max(0, 1 - slit * .7)
    thin(m, 6500); shade(m, reach=6, wear=.1, floor=.1, paint=lambda p: .25 if p.x > 7 and ((abs(p.y) - 3.2) / 2.0) ** 2 + ((p.z - 167.2 + .12 * (abs(p.y) - 3.2)) / .42) ** 2 < 1 else 1.12); local(m, 'head'); finish(m, 80)
    plated('mask_gear', 'head', [temp([*mirror([tube((.5, 7.2, 167), (.5, 8.9, 167), 3.2, 2.8), tube((.5, 8.9, 167), (.5, 9.4, 167), 1.5, 1.5), limb((-1, 6.4, 172), (-9, 5.4, 178), 1.2, .3), limb((-3, 5, 160), (-6, 5, 151), .9, .9), limb((-4, 3, 160), (-7.6, 3, 151), .9, .9)]), *[block((-8.8 + .12 * i * i, 0, 162 + 3.4 * i), (2.6, 4 + .5 * i, 2.4), (0, -14 * i, 0), .6) for i in range(5)]])], wear=.35)
    m = mask('mask_long', 18)
    for q in m.data.vertices:
        c = q.co; low = max(0, 164 - c.z)
        if c.x > 2: c.z -= low * .7; c.y *= 1 - min(.55, low * .045); c.x += low * .16
        up = max(0, c.z - 172); c.x -= up * .9; c.z += up * .35
        if c.x > 4 and c.z < 168: q.co -= q.normal * .7 * max(0, 1 - abs(c.y) / .5)
        for e in range(3):
            hole = ((abs(c.y) - 2.6 - .7 * e) / 1.15) ** 2 + ((c.z - 166.8 - 2.8 * e) / .62) ** 2
            if c.x > 2: q.co -= q.normal * 1.5 * max(0, 1 - hole * .7)
    thin(m, 7000); shade(m, reach=6, wear=.12, floor=.08, paint=lambda p: .2 if p.x > 2 and any(((abs(p.y) - 2.6 - .7 * e) / 1.05) ** 2 + ((p.z - 166.8 - 2.8 * e) / .55) ** 2 < 1 for e in range(3)) else 1.1); local(m, 'head'); finish(m, 80)
    plated('mask_horns', 'head', [temp([*mirror([limb((-2, 6, 172), (-12, 9, 186), 2.2, 1.3), limb((-12, 9, 186), (-26, 8, 194), 1.3, .1), limb((-4, 6, 168), (-18, 11, 174), 1.7, .1), limb((3, 6.6, 160), (6, 8.4, 149), 1.2, .1)]), limb((-6, 0, 178), (-26, 0, 190), 2.2, .1)])], wear=.3)

# joint: [(mesh, surface)]. A mesh name that ends in _l or _r is worn on that side only. Surfaces: cloth, skin, metal, dark
def both(name, surface): return [(name + '_l', surface), (name + '_r', surface)]
LEGS = {'thigh': [('thigh', 'cloth')], 'shin': [('shin', 'cloth'), ('boot_shaft', 'dark')], 'foot': both('boot', 'dark'), 'pelvis': [('pelvis', 'cloth')]}
ARMS = {'upperarm': [('upperarm', 'cloth')], 'forearm': [('forearm', 'cloth')], 'hand': both('hand', 'skin')}
SUIT = {'upperarm': both('upperarm_suit', 'dark'), 'forearm': both('forearm_suit', 'dark') + both('forearm_plate', 'metal'), 'hand': both('hand_claw', 'metal'), 'thigh': both('thigh_suit', 'dark') + both('thigh_plate', 'metal'), 'shin': both('shin_suit', 'dark') + both('shin_plate', 'metal'), 'foot': both('foot_plate', 'metal'), 'pelvis': [('pelvis_suit', 'dark'), ('hip_plates', 'metal')]}
BODIES = {
    'wanderer': {**LEGS, **ARMS, 'hand': [('hand_l', 'skin'), ('hand_grip_r', 'skin')], 'forearm': ARMS['forearm'] + [('gear_arm', 'metal')], 'shin': LEGS['shin'] + [('gear_shin', 'metal')], 'pelvis': [('pelvis', 'cloth'), ('belt', 'metal')], 'spine': [('torso', 'cloth'), ('cape', 'cloth'), ('pack', 'metal'), ('pack_roll', 'dark'), ('gear_chest', 'metal')], 'head': [('face_man', 'skin'), ('hair_fringe', 'dark'), ('hood', 'cloth'), ('scarf', 'cloth')], 'coat': [('coat_long', 'cloth')]},
    'survivor': {**LEGS, **ARMS, 'spine': [('torso_shawl', 'cloth')], 'head': [('face_old', 'skin'), ('hood_old', 'cloth')], 'coat': [('coat_short', 'cloth')]},
    'survivor2': {**LEGS, **ARMS, 'spine': [('torso_shawl', 'cloth')], 'head': [('face_woman', 'skin'), ('hair_tied', 'dark')], 'coat': [('coat_short', 'cloth')]},
    'survivor3': {**LEGS, **ARMS, 'spine': [('torso', 'cloth'), ('scarf_low', 'dark')], 'head': [('face_man', 'skin'), ('hair_short', 'dark')], 'coat': [('coat_short', 'cloth')]},
    'scientist': {**LEGS, **ARMS, 'pelvis': [('pelvis', 'cloth'), ('belt', 'metal')], 'spine': [('torso', 'cloth'), ('scarf_low', 'cloth')], 'head': [('face_woman', 'skin'), ('hair_tied', 'dark')], 'coat': [('coat_lab', 'cloth')]},
    'child': {**LEGS, **ARMS, 'spine': [('torso_poncho', 'cloth')], 'head': [('face_child', 'skin'), ('hair_child', 'dark')]},
    'guardian': {**SUIT, 'upperarm': SUIT['upperarm'] + both('pauldron', 'metal'), 'spine': [('torso_suit', 'dark'), ('plates', 'metal')], 'head': [('mask_calm', 'metal'), ('mask_gear', 'dark')], 'coat': [('coat_short', 'cloth')]},
    'keeper': {**LEGS, **ARMS, 'pelvis': [('pelvis', 'cloth'), ('belt', 'metal')], 'spine': [('torso_shawl', 'cloth'), ('gear_lantern', 'metal')], 'head': [('face_old', 'skin'), ('hair_old', 'dark'), ('scarf', 'cloth')], 'coat': [('coat_long', 'cloth')]},
    'hunter': {**SUIT, 'upperarm': SUIT['upperarm'] + both('pauldron_spined', 'metal'), 'spine': [('torso_suit', 'dark'), ('plates_spined', 'metal')], 'head': [('mask_long', 'metal'), ('mask_horns', 'dark')]},
}
