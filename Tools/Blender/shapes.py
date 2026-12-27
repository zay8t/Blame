"""Sculpting helpers shared by the model scripts. Centimetres, x forward, y right, z up."""
import math
import bpy, bmesh
from mathutils import Euler, Matrix, Vector, noise

def ball(c, r, rot=(0, 0, 0)):
    return ('ball', Vector(c), Vector(r), Euler([math.radians(a) for a in rot]))
def limb(a, b, ra, rb):
    return ('limb', Vector(a), Vector(b), ra, rb)
def tube(a, b, ra, rb):
    """Like limb, with flat ends."""
    return ('tube', Vector(a), Vector(b), ra, rb)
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
    elif s[0] == 'open':       # a plain block without some of its sides, given as (axis, -1 or 1)
        t = bmesh.new(); bmesh.ops.create_cube(t, size=1, matrix=Matrix.LocRotScale(s[1], None, s[2])); t.normal_update()
        bmesh.ops.delete(t, geom=[f for f in t.faces if any(f.normal[a] * d > .9 for a, d in s[3])], context='FACES')
        m = bpy.data.meshes.new('t'); t.to_mesh(m); t.free(); bm.from_mesh(m); bpy.data.meshes.remove(m)
    elif s[0] == 'plain':
        a, b, ra, rb = s[1:]
        bmesh.ops.create_cone(bm, cap_ends=max(ra, rb) > 12, segments=4 if max(ra, rb) < 8 else 6 if max(ra, rb) < 24 else 8, radius1=ra, radius2=rb, depth=(b - a).length, matrix=Matrix.LocRotScale((a + b) / 2, (b - a).to_track_quat('Z', 'Y'), None))
    elif s[0] == 'tube':
        a, b, ra, rb = s[1:]
        bmesh.ops.create_cone(bm, cap_ends=True, segments=5 if max(ra, rb) < 4 else 6 if max(ra, rb) < 6 else 12 if max(ra, rb) < 24 else 16, radius1=ra, radius2=rb, depth=(b - a).length, matrix=Matrix.LocRotScale((a + b) / 2, (b - a).to_track_quat('Z', 'Y'), None))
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

def plainer(shapes):
    """The same shapes for far away: no bevels, no bolts, and six sides to a tube."""
    out = []
    for s in shapes:
        if s[0] == 'block':
            if max(s[2]) > 9: out.append((*s[:4], 0))
        elif s[0] in ('limb', 'tube'): out.append(('plain', *s[1:]))
        else: out.append(s)
    return out

def distant(shapes):
    """A tower for far away: the sides that nobody can see are gone, and so are its thinnest ribs."""
    boxes, out = [s for s in shapes if s[0] == 'block'], []
    def hidden(s, a, d):
        # A small piece counts as covered if the middle of its side is, a large one only if the corners are too.
        u, v = [i for i in range(3) if i != a]; big = min(s[2][u], s[2][v]) > 400; at = Vector(s[1]); at[a] += d * s[2][a] / 2; spots = [at]
        if big:
            for i in (-1, 1):
                for j in (-1, 1): q = at.copy(); q[u] += i * s[2][u] / 2; q[v] += j * s[2][v] / 2; spots.append(q)
        return any(b is not s and all(all(abs(q[i] - b[1][i]) <= b[2][i] / 2 + (.5 if i == a else 0 if big else -1) for i in range(3)) for q in spots) for b in boxes)
    for s in boxes:
        small = sorted(s[2]); band, rib = s[2].z <= 22, s[2].z > 200 and small[1] < 90
        if band and s[2].z > 20 or rib and small[0] < 28: continue
        out.append(('open', s[1], s[2], [(a, d) for a in range(3) for d in (-1, 1) if a == 2 and (band or rib) or hidden(s, a, d)]))
    return out + [('plain', *s[1:]) for s in shapes if s[0] == 'tube']

def panes(shapes):
    """Lit windows as single flat sheets. The browser draws both of their sides."""
    out = []
    for s in shapes:
        a = 0 if s[2].x == 8 else 1; d = 1 if s[1][a] > 0 else -1; out.append(('open', s[1], s[2], [(i, k) for i in range(3) for k in (-1, 1) if (i, k) != (a, d)]))
    return out

FAR = ('face_', 'high_', 'edge_', 'truss_')      # wall pieces, which the browser draws by the hundred

def build(name, shapes):
    """Hard-edged pieces: bevelled blocks and tubes, kept as they are. Wall pieces also get a plain copy, name_far, for the browser."""
    if name.startswith(FAR) and not name.endswith(('_glow', '_far')): build(name + '_far', plainer(shapes))
    if name in ('mega_tower', 'mega_stack'): build(name + '_far', distant(shapes))
    if name in ('mega_tower_glow', 'mega_stack_glow'): build(name + '_far', panes(shapes))
    bm = bmesh.new()
    for s in shapes:
        add_shape(bm, s, fine=False)
    return finish(new_object(name, bm), 40)

def mirror(shapes):
    out = []
    for s in shapes:
        out.append(s)
        s = list(s); s[1] = Vector((s[1].x, -s[1].y, s[1].z))
        if s[0] in ('limb', 'tube'):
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
