"""Builds every character, enemy and the emitter as Blender models.

Run it in Blender (Scripting tab, Run Script), or with:  pip install bpy  then  python Tools/Blender/make_models.py
It writes SourceArt/Models/: Blame.blend to edit by hand, one .fbx per part for Unreal, and models.json for the browser version.

Each body part is its own mesh with its pivot on the joint, so the game's animation code can move it.
Coordinates here are the game's: centimetres, x forward, y right, z up. All designs are original.
To replace a part, model over it in Blame.blend, keep its name and pivot, and run export_only() from this file.
"""
import base64, json, math, os, struct, sys
import bpy, bmesh
from mathutils import Euler, Matrix, Vector, noise

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
OUT = os.path.join(ROOT, 'SourceArt', 'Models')

# ---------------------------------------------------------------- sculpting helpers
def ball(c, r, rot=(0, 0, 0)):
    return ('ball', Vector(c), Vector(r), Euler([math.radians(a) for a in rot]))
def limb(a, b, ra, rb):
    return ('limb', Vector(a), Vector(b), ra, rb)
def block(c, s, rot=(0, 0, 0), bevel=1.0):
    return ('block', Vector(c), Vector(s), Euler([math.radians(a) for a in rot]), bevel)

def add_shape(bm, s, fine=True):
    if s[0] == 'ball':
        bmesh.ops.create_uvsphere(bm, u_segments=24 if fine else 12, v_segments=16 if fine else 8, radius=1, matrix=Matrix.LocRotScale(s[1], s[3], s[2]))
    elif s[0] == 'limb':
        a, b, ra, rb = s[1:]
        q = (b - a).to_track_quat('Z', 'Y')
        bmesh.ops.create_cone(bm, cap_ends=True, segments=20 if fine else (5 if max(ra, rb) < 3 else 9), radius1=ra, radius2=rb, depth=(b - a).length, matrix=Matrix.LocRotScale((a + b) / 2, q, None))
        for p, r in ((a, ra), (b, rb)):
            if not fine and r < 2.6:
                continue
            bmesh.ops.create_uvsphere(bm, u_segments=20 if fine else 9, v_segments=12 if fine else 6, radius=r, matrix=Matrix.Translation(p))
    else:
        t = bmesh.new()
        bmesh.ops.create_cube(t, size=1, matrix=Matrix.Diagonal((*s[2], 1)))
        if s[4]:
            bmesh.ops.bevel(t, geom=t.edges[:], offset=min(s[4], min(s[2]) * .45), segments=2 if fine else 1, affect='EDGES', profile=.7)
        t.transform(Matrix.LocRotScale(s[1], s[3], None))
        m = bpy.data.meshes.new('t'); t.to_mesh(m); t.free(); bm.from_mesh(m); bpy.data.meshes.remove(m)

def new_object(name, bm):
    m = bpy.data.meshes.new(name); bm.to_mesh(m); bm.free()
    o = bpy.data.objects.new(name, m); bpy.context.scene.collection.objects.link(o)
    bpy.context.view_layer.objects.active = o
    return o

def modify(o, kind, **settings):
    mod = o.modifiers.new(kind, kind)
    for k, v in settings.items():
        setattr(mod, k, v)
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.modifier_apply(modifier=mod.name)

def finish(o, angle=50):
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(angle))
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.uv.cube_project(cube_size=60, correct_aspect=False, scale_to_bounds=False)
    bpy.ops.object.mode_set(mode='OBJECT')
    modify(o, 'TRIANGULATE')
    return o

def sculpt(name, shapes, faces=700, voxel=1.1, folds=0.0, stretch=(1, 1, .28), smooth=3):
    """Melts shapes into one surface. folds pushes soft vertical creases into it, like cloth."""
    bm = bmesh.new()
    for s in shapes:
        add_shape(bm, s)
    o = new_object(name, bm)
    modify(o, 'REMESH', mode='VOXEL', voxel_size=voxel)
    modify(o, 'SMOOTH', factor=.5, iterations=smooth)
    if folds:
        crease(o, folds, stretch)
    modify(o, 'DECIMATE', ratio=min(1, faces / max(1, len(o.data.polygons) * 2)))
    return finish(o, 70)

def crease(o, amount, stretch):
    normals = [v.normal.copy() for v in o.data.vertices]
    for v, n in zip(o.data.vertices, normals):
        p = Vector((v.co.x * stretch[0], v.co.y * stretch[1], v.co.z * stretch[2]))
        ridge = 1 - abs(noise.noise(p * .16 + Vector((3.1, 7.7, 1.3)))) * 2.2
        v.co += n * amount * (ridge - .5 + .4 * noise.noise(p * .5))

def build(name, shapes):
    """Hard-edged pieces: bevelled blocks and tubes, kept as they are."""
    bm = bmesh.new()
    for s in shapes:
        add_shape(bm, s, fine=False)
    return finish(new_object(name, bm), 40)

def mirror(shapes):
    out = []
    for s in shapes:
        out.append(s)
        s = list(s); s[1] = Vector((s[1].x, -s[1].y, s[1].z))
        if s[0] == 'limb':
            s[2] = Vector((s[2].x, -s[2].y, s[2].z))
        else:
            s[3] = Euler((-s[3].x, s[3].y, -s[3].z))
        out.append(tuple(s))
    return out

def sheet(name, rows, cols, point, thick):
    """A bent sheet of cloth: point(u, v) with u and v from 0 to 1."""
    bm = bmesh.new()
    g = [[bm.verts.new(point(c / (cols - 1), r / (rows - 1))) for c in range(cols)] for r in range(rows)]
    for r in range(rows - 1):
        for c in range(cols - 1):
            bm.faces.new((g[r][c], g[r][c + 1], g[r + 1][c + 1], g[r + 1][c]))
    o = new_object(name, bm)
    modify(o, 'SOLIDIFY', thickness=thick, offset=0)
    return finish(o, 80)

def coat(name, length, spread, flare, hem=4):
    def p(u, v):
        a = math.radians(180 + (u - .5) * 2 * spread)
        fold = math.sin(u * 31) * 2.4 * v + math.sin(u * 13 + 2) * 2.2 * v
        ragged = hem * math.sin(u * 47) * math.sin(u * 19) if v == 1 else 0
        return Vector((6 + math.cos(a) * (13 + flare * v + fold), math.sin(a) * (17 + flare * .9 * v + fold), 4 - length * v + ragged))
    return sheet(name, 9, 34, p, 1.3)

def hood(name, scale=1.0, peak=5.0):
    """A shell with an opening at the front."""
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=28, v_segments=18, radius=1)
    for v in bm.verts:
        x, y, z = v.co
        v.co = Vector((-3 + x * 15 - max(0, z) * max(0, -x) * peak, y * 12.6 * (1 - .12 * max(0, z)), 10 + z * 17.5 - max(0, -z) * 3)) * scale
    cut = [f for f in bm.faces if (lambda c: c.x > 3.5 * scale and (c.y / (8.6 * scale)) ** 2 + ((c.z - 9.5 * scale) / (12.5 * scale)) ** 2 < 1)(f.calc_center_median())]
    bmesh.ops.delete(bm, geom=cut, context='FACES')
    o = new_object(name, bm); crease(o, .8, (1, 1, .5))
    modify(o, 'SOLIDIFY', thickness=1.5, offset=0)
    return finish(o, 80)

# ---------------------------------------------------------------- the models
THIGH = SHIN = 44

def people():
    skull = [ball((1, 0, 11), (10, 8.2, 11.5)), ball((4.5, 0, 4), (6.5, 5.8, 6)), limb((0, 0, -4), (0, 0, 4), 4.6, 4.8)]
    face = skull + [limb((10, 0, 12), (12, 0, 7.5), 1.1, 1.7), ball((10.3, 0, 3.6), (1.6, 2.6, .9)), ball((7.6, 0, .4), (3, 3, 2.4))] + mirror([
        ball((9, 4, 13.6), (2, 3, 1.1)), ball((8, 5, 7.8), (2.4, 2.2, 2.4)), ball((0, 8.4, 9), (2, 1.1, 3))])
    sculpt('face', face, 900, .55, smooth=2)
    hood('hood')
    sculpt('scarf', [ball((3, 0, 3), (11.5, 10.5, 5)), ball((0, 0, -2.5), (13, 13, 4.5)), ball((9, 0, 4.5), (3.4, 6, 4))], 420, .8, .9, (1, 1, 1.6))
    sculpt('hair_tied', [ball((-1.6, 0, 13.5), (10.8, 9.2, 10.4)), ball((-12, 0, 12), (4.6, 4.4, 4.4)), limb((-7, 0, 12), (-8, 0, -4), 7, 5), limb((-1, 8, 13), (-3, 8, 1), 3, 1.6), limb((-1, -8, 13), (-3, -8, 1), 3, 1.6), ball((7.6, -3, 19), (4, 5, 2.4), (0, 25, 0))], 420, .8, .5, (1, .5, .4))
    sculpt('hair_short', [ball((-1.2, 0, 14), (11.2, 9.8, 10.2)), ball((8.2, 0, 19.5), (3.8, 6.6, 3)), ball((-7, 0, 5), (4.5, 7.4, 5))] , 420, .8, .9, (1, 1, .6))

    chest = [ball((0, 0, 34), (12.5, 18.5, 15)), limb((0, 0, 8), (0, 0, 30), 11.5, 13), ball((0, 0, 2), (11, 14.5, 8)), limb((0, 0, 44), (1, 0, 55), 8, 5.4)] + mirror([ball((0, 14, 42.5), (7.6, 7.4, 6.6))])
    sculpt('torso', chest + [ball((3, 0, 50), (10, 11.5, 4))], 2000, 1.0, 1.1)
    sculpt('torso_shawl', chest + [limb((0, 0, 14), (0, 0, 50), 17, 11), ball((-3, 0, 36), (17, 25, 16)), ball((0, 0, 12), (18, 21, 8)), ball((3, 0, 51), (12, 14, 6))], 900, 1.1, 2.0)
    sculpt('torso_poncho', chest + [limb((0, 0, 2), (0, 0, 50), 27, 11), ball((0, 0, 51), (12, 13, 5))], 800, 1.1, 1.8)
    sculpt('pelvis', [ball((0, 0, 0), (12.5, 16.5, 11.5)), ball((-3, 0, -3), (11, 15, 9))], 420, 1.0, .7)
    build('belt', [limb((0, -1, 9.5), (0, 1, 9.5), .1, .1)] + [block((0, 0, 9), (27, 34, 4.2), bevel=2)] + [block((14, 0, 9), (2.4, 6, 5.4), bevel=.6)] + mirror([block((4, 17.6, 5.5), (9, 4.6, 9.5), (0, 0, 8), .9), block((-6, 17, 5.5), (7, 4.4, 8.5), (0, 0, -14), .9)]))
    build('pack', [block((-21, 0, 26), (15, 29, 39), (0, -4, 0), 2.6), block((-29.4, 0, 20), (4, 20, 20), (0, -4, 0), 1.2), limb((-21, -20, 50.5), (-21, 20, 50.5), 6.6, 6.6), limb((-20, -17.6, 14), (-20, -17.6, 38), 3.2, 3.2)]
          + mirror([block((-1, 10.5, 49), (28, 3.6, 1.8), (0, 0, 0), .5), block((13, 10.5, 34), (1.8, 3.6, 30), (0, -9, 0), .5)]))
    coat('coat_long', 74, 118, 15)
    coat('coat_short', 46, 104, 10, 2)
    sculpt('upperarm', [ball((0, 0, -1), (6.8, 6.4, 7)), limb((0, 0, -2), (0, 0, -27), 5.8, 4.8)], 850, .8, .7)
    sculpt('forearm', [ball((0, 0, 0), (5.4, 5.2, 5.6)), limb((0, 0, -1), (0, 0, -21), 5.4, 4.1), ball((0, 0, -21.5), (5, 4.8, 3))], 380, .75, .6)
    fingers = [limb((-2.6 + 1.7 * i, 0, -30), (-2.0 + 1.7 * i, -1.2 + .2 * i, -35.5 - (1 if i in (1, 2) else 0)), 1.05, .85) for i in range(4)]
    sculpt('hand', [ball((0, 0, -26.8), (3.8, 2.2, 4.8)), limb((3, -.4, -25.5), (4.6, -1.8, -30.5), 1.3, 1.0)] + fingers, 420, .38, smooth=1)
    sculpt('thigh', [ball((0, 0, 0), (9.4, 8.8, 9)), limb((0, 0, -3), (0, 0, -THIGH), 8.6, 6.2)], 420, .9, .8)
    boot = [limb((0, 0, 0), (0, 0, -14), 6.2, 6.4), limb((-1, 0, -12), (0, 0, -SHIN + 6), 6.8, 4.8), limb((0, 0, -26), (0, 0, -SHIN + 4), 6.4, 5.8), ball((0, 0, -26), (7.2, 7, 2.2)),
            limb((-3, 0, -SHIN), (13, 0, -SHIN - .6), 4.8, 4.2), ball((8, 0, -SHIN - 1.2), (9, 5, 3.6)), block((4, 0, -SHIN - 3.6), (25, 9.6, 3), bevel=1.2)]
    sculpt('shin', boot, 1200, .8, .5)

def gear():
    # What the wanderer wears over the coat: a harness, bracers and shin guards.
    def strap(points, width=1.5):
        return [limb(a, b, width, width) for a, b in zip(points, points[1:])]
    cross = [(12.5, -13, 47), (15.5, -6, 40), (15.6, 0, 33), (14.6, 7, 25), (11.5, 13.5, 17)]
    build('gear_chest', strap(cross, 1.3) + strap([(x, -y, z) for x, y, z in cross], 1.3) + [block((16.6, 0, 33), (2.2, 7, 7), bevel=.8), block((14, -8.5, 22), (4, 6.5, 8), (0, -6, 14), .9), block((14.6, 8, 41), (2.6, 4, 5), (0, 8, -18), .6)])
    build('gear_arm', [limb((0, 0, -7), (0, 0, -21), 5.6, 4.7)] + [limb((0, 0, z), (0, 0, z - 1.6), 6.2, 6.1) for z in (-7, -13, -19)] + [block((4.6, 0, -14), (2.2, 5, 9), bevel=.7)])
    build('gear_shin', [block((7, 0, -13), (3, 9, 19), (0, 4, 0), 1.6), block((7.6, 0, 1), (4.2, 10, 9), (0, -6, 0), 1.9)] + [limb((0, 0, z), (0, 0, z - 1.8), 7.6, 7.5) for z in (-9, -19)])

def armoured():
    # Smooth masks with one slit. Plates over thin black limbs.
    sculpt('mask_calm', [ball((0, 0, 11), (11, 8.8, 13)), ball((4, 0, 4), (7, 6, 7)), limb((0, 0, -4), (0, 0, 4), 4, 4.4), ball((-6, 0, 16), (8, 6.4, 8))], 520, .7, smooth=5)
    build('mask_slit', [block((10.4, 0, 12.4), (1.6, 11.5, 1.1), (0, 0, 0), .3)] + mirror([block((2, 8.7, 11), (7, .9, 9), (0, 0, 4), .3)]))
    sculpt('mask_long', [ball((1, 0, 10), (10, 7.6, 14)), limb((5, 0, 6), (9, 0, -7), 5.4, 1.8), limb((-3, 0, 18), (-20, 0, 26), 5, 1.4), limb((0, 0, -5), (0, 0, 4), 3.4, 4)] + mirror([limb((-2, 6, 15), (-17, 8, 19), 2.6, .8)]), 620, .7, smooth=4)
    sculpt('torso_thin', [ball((0, 0, 35), (10.5, 15.5, 13)), limb((0, 0, 4), (0, 0, 28), 7.4, 9), limb((0, 0, 44), (1, 0, 55), 5, 4)] + mirror([ball((0, 14, 43), (6.5, 6.5, 6.5))]) + [ball((0, 0, 7 + 6 * i), (8.6, 9.6, 1.6)) for i in range(4)], 800, .85, smooth=2)
    build('plates', [block((10, 0, 37), (5, 21, 19), (0, -12, 0), 2.2), block((9.4, 0, 22), (3.6, 13, 9), (0, -6, 0), 1.4), block((-10.5, 0, 36), (4.4, 24, 24), (0, 8, 0), 2), limb((-13, 0, 14), (-13, 0, 47), 2.2, 2.6)]
          + mirror([block((0, 20, 47), (17, 11, 6), (-24, 0, 0), 2.4), block((0, 24.5, 42), (14, 4, 10), (-10, 0, 0), 1.4)]))
    build('plates_spined', [block((10, 0, 37), (4.4, 18, 20), (0, -14, 0), 2), block((-10, 0, 36), (4, 20, 26), (0, 8, 0), 1.6)]
          + [limb((-11, 0, 16 + 8 * i), (-27 - 3 * i, 0, 21 + 12 * i), 2.3, .4) for i in range(5)] + mirror([block((-1, 20, 48), (15, 10, 5), (-30, 0, 0), 1.8), limb((-3, 22, 50), (-16, 33, 70), 2.6, .3), limb((-6, 16, 46), (-26, 25, 60), 2.2, .3)]))
    sculpt('pelvis_thin', [ball((0, 0, 0), (9.6, 13, 9.5)), ball((3, 0, -5), (7, 7, 6))], 320, .9)
    sculpt('upperarm_thin', [ball((0, 0, 0), (6, 6, 6)), limb((0, 0, 0), (0, 0, -28), 4, 3.4)], 260, .8)
    build('forearm_plate', [limb((0, 0, 0), (0, 0, -23), 3.6, 2.8), block((1.4, 0, -12), (8.4, 8.6, 19), (0, 3, 0), 2)])
    sculpt('hand_long', [ball((0, 0, -26), (3, 2, 4.4))] + [limb((-2.2 + 1.5 * i, 0, -28), (-2.6 + 1.8 * i, -1.5, -41 + abs(i - 1.5) * 1.6), .95, .35) for i in range(4)] + [limb((2.6, 0, -25), (5, -1.8, -34), 1, .35)], 380, .36, smooth=1)
    build('thigh_plate', [limb((0, 0, 0), (0, 0, -THIGH), 6, 4.6), block((3, 0, -19), (11, 13.5, 27), (0, 3, 0), 2.6)])
    build('shin_plate', [limb((0, 0, 0), (0, 0, -SHIN + 4), 4.8, 3.6), block((4.6, 0, -1), (5.6, 8.6, 11), (0, 0, 0), 2), block((2.6, 0, -23), (8.6, 9.6, 26), (0, 3, 0), 2.2), block((5, 0, -SHIN - .6), (25, 8.6, 7.4), (0, 2, 0), 2.2)])

def machines():
    # Safeguard: a hanging ribbed torso under a flat sensor head, on four stilts.
    sculpt('guard_core', [ball((0, 0, 232), (15, 26, 19)), limb((0, 0, 176), (0, 0, 226), 9, 15), ball((2, 0, 180), (11, 15, 9)), limb((2, 0, 240), (8, 0, 262), 5, 5)] + [ball((1, 0, 188 + 8 * i), (12 + i * 1.1, 15 + i * 1.7, 2)) for i in range(5)] + mirror([ball((0, 24, 236), (9, 9, 9)), ball((4, 28, 180), (8, 8, 8)), ball((-8, 24, 180), (8, 8, 8))]), 1300, 1.3, smooth=2)
    build('guard_shell', [limb((9, 0, 257), (9, 0, 266), 15.5, 13), block((25, 0, 262), (3, 20, 5), bevel=1), block((14, 0, 234), (6, 30, 25), (0, -10, 0), 3), block((-15, 0, 230), (7, 36, 34), (0, 8, 0), 3), limb((-16, 0, 244), (-31, 0, 312), 3, .5), limb((-17, 7, 240), (-29, 14, 288), 2.2, .4), limb((-17, -7, 240), (-29, -14, 288), 2.2, .4)])
    build('guard_upper', [ball((0, 0, 0), (9, 9, 9)), limb((0, 0, 0), (0, 0, -92), 4.4, 3), block((3.4, 0, -34), (6, 8.6, 46), (0, 2, 0), 1.6), limb((-5, 0, -8), (-4, 0, -84), 1.3, 1.3)])
    build('guard_lower', [ball((0, 0, 0), (6.4, 6.4, 6.4)), limb((0, 0, 0), (0, 0, -62), 3.6, 2.6), limb((0, 0, -62), (0, 0, -92), 2.6, .5), block((3, 0, -26), (5, 7, 32), (0, 1, 0), 1.4), limb((0, 0, -70), (9, 0, -90), 1.5, .4), limb((0, 0, -70), (-9, 0, -90), 1.5, .4)])
    # Silicon Life: a low cracked body under a ridge of shards.
    sculpt('silicon_core', [ball((0, 0, 72), (58, 33, 25)), ball((-34, 0, 78), (32, 28, 24)), ball((52, 0, 76), (25, 18, 13)), limb((60, 0, 72), (90, 0, 66), 9, 3.4), ball((10, 0, 92), (34, 20, 16))] + mirror([limb((66, 8, 70), (97, 13, 58), 3.6, 1), ball((40, 28, 76), (13, 12, 12)), ball((2, 30, 76), (13, 12, 12)), ball((-36, 28, 76), (13, 12, 12))]), 1500, 2.0, 2.6, (1, 1, 1), 2)
    shards = []
    for i in range(13):
        t = i / 12; h = 26 + 34 * math.sin(t * 3.1) + 9 * math.sin(i * 5.1); y = 13 * math.sin(i * 2.4)
        shards.append(limb((44 - 92 * t, y, 90), (36 - 112 * t, y * 1.7, 96 + h), 6.4 - 2 * abs(t - .4), .5))
    build('silicon_shards', shards + mirror([block((30 - 34 * i, 24, 92), (26, 15, 4), (-38, 6, 10 * i - 8), 1.2) for i in range(3)]))
    build('silicon_upper', [ball((0, 0, 0), (8, 8, 8)), limb((0, 0, 0), (0, 0, 64), 5.4, 3.8), block((0, 0, 30), (8, 10, 36), (0, 0, 0), 2.4), limb((0, 0, 44), (0, 9, 66), 2.4, .5)])
    build('silicon_lower', [ball((0, 0, 0), (6.4, 6.4, 6.4)), limb((0, 0, 0), (0, 0, 70), 4.4, 3), limb((0, 0, 70), (0, 0, 124), 3, .4), block((0, 0, 26), (6.6, 8, 34), bevel=2), limb((0, 0, 44), (0, 8, 34), 1.6, .4)])

def weapon():
    # Points along x. The grip is at the origin.
    build('emitter', [block((0, 0, 0), (30, 4.6, 8.6), bevel=1), block((-11, 0, -7.4), (6.4, 3.8, 12), (0, 16, 0), 1), block((19, 0, 1), (15, 3.8, 5.4), bevel=.8), limb((10, 0, 1), (31, 0, 1), 1.9, 1.5), limb((30, 0, 1), (32.5, 0, 1), 2.5, 2.5), block((-2, 0, 5.2), (24, 2.4, 2.4), bevel=.5), block((4, 0, -4.8), (9, 3.4, 3), (0, 0, 0), .6)] + mirror([block((2, 2.6, .6), (17, .8, 4), bevel=.2), block((-12, 2.5, 1), (5, .8, 5), bevel=.2)]))

def props():
    # Scenery. The origin is on the floor, x points away from the wall behind it.
    build('prop_pipes', [limb((-14, y, 0), (-14, y, h), r, r) for y, h, r in ((-34, 250, 9), (-10, 290, 6), (8, 230, 5), (30, 270, 11))] + [limb((-14, -34, 250), (-34, -34, 262), 9, 9), limb((-14, 30, 270), (-34, 30, 282), 11, 11), limb((-14, 8, 230), (-34, 8, 236), 5, 5), block((-12, 0, 70), (30, 96, 8), bevel=1), block((-12, 0, 190), (30, 96, 8), bevel=1), limb((-5, 30, 118), (12, 30, 118), 3, 3)] + [limb((12, 30, 118), (12, 30 + 15 * math.cos(a), 118 + 15 * math.sin(a)), 2.1, 2.1) for a in (0, 1.57, 3.14, 4.71)])
    chunks = []
    for i in range(15):
        a, d = i * 2.4, 14 + 5.2 * i
        s = 40 - 2 * i
        chunks.append(block((d * math.cos(a) * .55, d * math.sin(a), s * .28), (s, s * .8, s * .6), (17 * i, 31 * i, 53 * i), 2))
    build('prop_rubble', chunks + [limb((-10, -40, 10), (22, 30, 58), 1.6, 1.6), limb((0, 20, 8), (-20, 52, 62), 1.6, 1.6)])
    bars = [block((-23.5, -38 + 76 * ((i * 37) % 100) / 100, 262 - 14 * (i // 5) - 3), (1.6, 6 + (i * 13) % 12, 5), bevel=0) for i in range(20)]
    build('prop_sign', [block((-26, 0, 238), (5, 100, 66), (0, 0, 2), 1.4), limb((-30, -40, 271), (-30, -40, 292), 1.4, 1.4), limb((-30, 40, 271), (-30, 40, 292), 1.4, 1.4)] + bars)
    build('prop_desk', [block((0, 0, 73), (58, 124, 5), bevel=1), block((0, -48, 36), (52, 24, 70), bevel=1.4), block((0, 57, 36), (52, 4, 70), bevel=1)] + [block((27, -48, 16 + 21 * i), (2, 20, 17), bevel=.6) for i in range(3)]
          + [block((-10, 12, 98), (6, 48, 34), (0, -8, 0), 1.6), block((-10, 12, 79), (14, 18, 8), bevel=1), block((14, 14, 77), (15, 40, 3), (0, 0, 5), .8), block((8, -46, 80), (24, 18, 9), (0, 0, 17), .5)])
    build('prop_chair', [block((6, 0, 26), (42, 42, 6), (62, 0, 20), 2), block((-10, 22, 28), (40, 5, 46), (62, 0, 20), 2), limb((6, 0, 26), (24, -24, 14), 2.4, 2.4)] + [limb((24, -24, 14), (24 + 21 * math.cos(a), -24 + 8 * math.sin(a), 14 + 13 * math.sin(a)), 1.8, 1.8) for a in (0, 1.26, 2.5, 3.8, 5)])
    build('prop_cabinet', [block((-6, -21, 90), (46, 40, 180), bevel=1.6), block((-6, 21, 66), (46, 40, 132), bevel=1.6)] + [block((18, -21, 20 + 35 * i), (3, 35, 31), bevel=.8) for i in range(5)] + [block((18 + 14 * (i == 1), 21, 20 + 32 * i), (3 + 26 * (i == 1), 35, 28), bevel=.8) for i in range(4)] + [block((21 + 26 * (i == 1), 21, 24 + 32 * i), (3, 12, 2), bevel=0) for i in range(4)])
    build('prop_crate', [block((-2, -26, 27), (54, 54, 54), bevel=2), block((-6, -30, 75), (42, 44, 42), (0, 0, 14), 2), limb((0, 34, 3), (0, 34, 78), 24, 24), limb((0, 34, 24), (0, 34, 27), 26, 26), limb((0, 34, 54), (0, 34, 57), 26, 26)] + [block((26, -26, z), (4, 58, 7), bevel=.8) for z in (8, 46)])
    build('prop_net', [limb((-16, -62, 0), (-16, -62, 205), 4, 4), limb((-16, 62, 0), (-16, 62, 205), 4, 4), limb((-16, -70, 200), (-16, 70, 200), 4, 4)] + [limb((-16 + 3 * math.sin(k), -56 + 14 * k, 200), (-10 + 6 * math.sin(k * 2.1), -53 + 14 * k + 5 * math.sin(k), 200 - 95 - 40 * abs(math.sin(k * 1.7))), 1.9, 1.5) for k in range(9)]
          + [limb((-12 + 13 * math.cos(a), -30 + 13 * math.sin(a), 4 + a), (-12 + 13 * math.cos(a + .7), -30 + 13 * math.sin(a + .7), 4.7 + a), 2, 2) for a in [k * .7 for k in range(18)]])
    build('prop_stove', [limb((0, 0, 14), (0, 0, 66), 25, 25), limb((0, 0, 66), (0, 0, 70), 27, 27), limb((-18, 0, 70), (-18, 0, 250), 6, 6), limb((8, 0, 72), (8, 0, 90), 14, 15), block((24, 0, 36), (6, 22, 17), bevel=1.4)] + [limb((14 * math.cos(a), 14 * math.sin(a), 14), (21 * math.cos(a), 21 * math.sin(a), 0), 2.2, 2.2) for a in (.8, 2.4, 4, 5.5)])
    sculpt('prop_bedroll', [ball((0, 0, 5), (34, 88, 6)), ball((2, 14, 12), (32, 62, 9)), ball((-2, -68, 13), (20, 16, 9))], 700, 2, 2.4, (1, 1, 1))
    roots = []
    for k in range(7):
        y = -66 + 22 * k; p = Vector((-26, y, 0)); r = 11 + 4 * math.sin(k * 2.3)
        for i in range(8):
            q = p + Vector((9 * math.sin(i * 1.1 + k), 11 * math.sin(i * .9 + k * 1.7), 38 + 5 * math.sin(k)))
            q.x = min(8, max(-32, q.x)); roots.append(limb(p, q, r * (1 - i * .1), r * (.92 - i * .1))); p = q
    sculpt('prop_growth', roots + [ball((-24, 0, 60), (16, 46, 50)), ball((-22, 26, 150), (13, 30, 38))], 1500, 2.4, 3.0, (.6, .6, 1.4), 2)
    build('prop_plant', [limb((0, 0, 0), (0, 0, 26), 15, 19), limb((0, 0, 26), (0, 0, 29), 21, 21)] + [limb((0, 0, 24), (9 * math.cos(a), 9 * math.sin(a), 24 + h * .6), 1.2, 1) for a, h in ((0, 60), (1.3, 74), (2.5, 52), (3.7, 80), (5, 66))] + [limb((9 * math.cos(a), 9 * math.sin(a), 24 + h * .6), (20 * math.cos(a), 20 * math.sin(a), 24 + h), 1, .7) for a, h in ((0, 60), (1.3, 74), (2.5, 52), (3.7, 80), (5, 66))])
    bm = bmesh.new()
    for k in range(26):
        a, h = (0, 1.3, 2.5, 3.7, 5)[k % 5] + .5 * math.sin(k * 3.3), 34 + (k * 17) % 62
        base = Vector((math.cos(a), math.sin(a), 0)) * (7 + h * .13) + Vector((0, 0, 24 + h * .8)); out = Vector((math.cos(a + math.sin(k)), math.sin(a + math.sin(k)), .5)).normalized(); side = out.cross(Vector((0, 0, 1))).normalized(); size = 17 + (k * 7) % 11; rows = []
        for i in range(6):
            t = i / 5; w = 5.6 * math.sin(math.pi * min(1, t * .9 + .06)) * size / 22; c = base + out * size * t + Vector((0, 0, -12 * t * t))
            rows.append([bm.verts.new(c - side * w + Vector((0, 0, w * .35))), bm.verts.new(c), bm.verts.new(c + side * w + Vector((0, 0, w * .35)))])
        for i in range(5):
            for j in range(2):
                bm.faces.new((rows[i][j], rows[i][j + 1], rows[i + 1][j + 1], rows[i + 1][j]))
    finish(new_object('prop_leaves', bm), 80)
    # A cable that spans one tile along y and sags.
    line = [Vector((3 * math.sin(i), -200 + 20 * i, -78 * (1 - ((i - 10) / 10) ** 2))) for i in range(21)]
    build('prop_cable', [limb(line[i], line[i + 1], 2.4, 2.4) for i in range(20)] + [limb(line[i] + Vector((9, 0, -10 * (1 - ((i - 10) / 10) ** 2))), line[i + 1] + Vector((9, 0, -10 * (1 - ((i - 9) / 10) ** 2))), 1.4, 1.4) for i in range(20)])

# joint name: [(mesh, surface)]. Limb joints are used for both sides. Surfaces: cloth, skin, metal, dark, glow
CLOTH_LIMBS = {'upperarm': [('upperarm', 'cloth')], 'forearm': [('forearm', 'cloth'), ('hand', 'skin')], 'thigh': [('thigh', 'cloth')], 'shin': [('shin', 'cloth')]}
PLATE_LIMBS = {'upperarm': [('upperarm_thin', 'dark')], 'forearm': [('forearm_plate', 'metal'), ('hand_long', 'dark')], 'thigh': [('thigh_plate', 'metal')], 'shin': [('shin_plate', 'metal')]}
BODIES = {
    'wanderer': {**CLOTH_LIMBS, 'forearm': CLOTH_LIMBS['forearm'] + [('gear_arm', 'metal')], 'shin': CLOTH_LIMBS['shin'] + [('gear_shin', 'metal')], 'pelvis': [('pelvis', 'cloth'), ('belt', 'metal')], 'spine': [('torso', 'cloth'), ('pack', 'metal'), ('gear_chest', 'metal')], 'head': [('face', 'skin'), ('hood', 'cloth'), ('scarf', 'cloth')], 'coat': [('coat_long', 'cloth')]},
    'survivor': {**CLOTH_LIMBS, 'pelvis': [('pelvis', 'cloth')], 'spine': [('torso_shawl', 'cloth')], 'head': [('face', 'skin'), ('hood', 'cloth')], 'coat': [('coat_short', 'cloth')]},
    'scientist': {**CLOTH_LIMBS, 'pelvis': [('pelvis', 'cloth'), ('belt', 'metal')], 'spine': [('torso', 'cloth')], 'head': [('face', 'skin'), ('hair_tied', 'dark')], 'coat': [('coat_long', 'cloth')]},
    'child': {**CLOTH_LIMBS, 'pelvis': [('pelvis', 'cloth')], 'spine': [('torso_poncho', 'cloth')], 'head': [('face', 'skin'), ('hair_short', 'dark')]},
    'guardian': {**PLATE_LIMBS, 'pelvis': [('pelvis_thin', 'dark')], 'spine': [('torso_thin', 'dark'), ('plates', 'metal')], 'head': [('mask_calm', 'metal'), ('mask_slit', 'dark')], 'coat': [('coat_short', 'cloth')]},
    'hunter': {**PLATE_LIMBS, 'pelvis': [('pelvis_thin', 'dark')], 'spine': [('torso_thin', 'dark'), ('plates_spined', 'metal')], 'head': [('mask_long', 'metal')]},
}

# ---------------------------------------------------------------- export
def pack(o):
    """Positions, normals and texture coordinates as small integers, for the browser."""
    m = o.data; seen, verts, index = {}, [], []
    uv = m.uv_layers.active.data; normals = m.corner_normals
    size = max(max(abs(c) for c in v.co) for v in m.vertices) or 1
    for loop in m.loops:
        p = m.vertices[loop.vertex_index].co; n = normals[loop.index].vector; t = uv[loop.index].uv
        # Browser axes: x right, y up, z back.
        key = (*(round(c / size * 32767) for c in (p.y, p.z, -p.x)), *(round(c * 127) for c in (n.y, n.z, -n.x)), *(round(c * 1024) for c in t))
        if key not in seen:
            seen[key] = len(verts); verts.append(key)
        index.append(seen[key])
    # x,y,z mapped to y,z,-x keeps handedness, because the game's own axes are left-handed: flip the winding.
    index = [i for k in range(0, len(index), 3) for i in (index[k], index[k + 2], index[k + 1])]
    b = lambda fmt, data: base64.b64encode(struct.pack('<%d%s' % (len(data), fmt), *data)).decode()
    return {'s': round(size, 4), 'p': b('h', [c for v in verts for c in v[:3]]), 'n': b('b', [c for v in verts for c in v[3:6]]), 't': b('h', [c for v in verts for c in v[6:]]), 'i': b('H', index)}

def export_only():
    os.makedirs(OUT, exist_ok=True)
    parts = [o for o in bpy.data.objects if o.type == 'MESH']
    with open(os.path.join(OUT, 'models.json'), 'w') as f:
        json.dump({'bodies': BODIES, 'parts': {o.name: pack(o) for o in sorted(parts, key=lambda o: o.name)}}, f, separators=(',', ':'))
    for o in parts:
        c = o.copy(); c.data = o.data.copy(); bpy.context.scene.collection.objects.link(c)
        # Unreal mirrors y and multiplies metres by 100 when it imports.
        c.data.transform(Matrix.Diagonal((.01, -.01, .01, 1))); c.data.flip_normals(); c.location = (0, 0, 0)
        bpy.ops.object.select_all(action='DESELECT'); c.select_set(True); bpy.context.view_layer.objects.active = c
        bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, 'SM_' + o.name + '.fbx'), use_selection=True, object_types={'MESH'}, mesh_smooth_type='FACE', add_leaf_bones=False, bake_anim=False)
        m = c.data; bpy.data.objects.remove(c); bpy.data.meshes.remove(m)

def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    people(); gear(); armoured(); machines(); weapon(); props()
    export_only()
    # Spread the parts out so the file is easy to browse. Positions are ignored by the export.
    for i, o in enumerate(sorted(bpy.data.objects, key=lambda o: o.name)):
        o.location = ((i % 8) * 160, (i // 8) * 160, 0)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'Blame.blend'), compress=True)
    for o in bpy.data.objects:
        print('%-16s %5d triangles' % (o.name, len(o.data.polygons)))

if __name__ == '__main__':
    main()
