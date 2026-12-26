"""Renders "The Last Lamp", the short film the game opens with. An original story with the project's own figures and City pieces.

python Tools/Blender/make_film.py <folder for frames> [shot numbers] [--test]     then Tools/cut_film.py joins them with sound.
Frames that exist are skipped, so it can be stopped and started. The world is in the game's axes: centimetres, x forward, y right, z up.
"""
import json, math, os, sys, time
import numpy as np
import bpy
from mathutils import Matrix, Quaternion, Vector, noise

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, '..', '..'); sys.path.insert(0, HERE)
from people import BODIES
MOVES = json.load(open(os.path.join(ROOT, 'SourceArt', 'Moves', 'moves.json')))
for m in MOVES.values(): m['q'] = np.array(m['q'], float).reshape(-1, 15, 4) / 10000
FPS, SIZE = 24, (832, 354)
clamp = lambda v, a=0, b=1: max(a, min(b, v))
mix = lambda a, b, t: a + (b - a) * t
def smooth(t): t = clamp(t); return t * t * (3 - 2 * t)
def V(*a): return Vector(a)

# ---------------------------------------------------------------- paint
SKINS = {}
def paint(name, grey, rough=.8, metal=0.0, picture=None, scale=400, glow=0, fog=(.03, .033, .038), far=9000):
    """A material with the shade stored on the points, a texture laid on from three sides, and fog that grows with distance."""
    if name in SKINS: return SKINS[name]
    m = bpy.data.materials.new(name); m.use_nodes = True; T = m.node_tree; T.nodes.clear(); N = T.nodes.new; L = T.links.new
    out = N('ShaderNodeOutputMaterial'); fade = N('ShaderNodeMixShader'); air = N('ShaderNodeEmission'); air.inputs[0].default_value = (*fog, 1); L(fade.outputs[0], out.inputs[0]); L(air.outputs[0], fade.inputs[2])
    d = N('ShaderNodeCameraData'); k = N('ShaderNodeMath'); k.operation = 'MULTIPLY'; k.inputs[1].default_value = -1 / far; L(d.outputs['View Distance'], k.inputs[0]); e = N('ShaderNodeMath'); e.operation = 'EXPONENT'; L(k.outputs[0], e.inputs[0]); i = N('ShaderNodeMath'); i.operation = 'SUBTRACT'; i.inputs[0].default_value = 1; L(e.outputs[0], i.inputs[1])
    ray = N('ShaderNodeLightPath'); see = N('ShaderNodeMath'); see.operation = 'MULTIPLY'; L(i.outputs[0], see.inputs[0]); L(ray.outputs['Is Camera Ray'], see.inputs[1]); L(see.outputs[0], fade.inputs[0])
    if glow:
        s = N('ShaderNodeEmission'); s.inputs[0].default_value = (.9, .95, 1, 1); s.inputs[1].default_value = glow; L(s.outputs[0], fade.inputs[1]); m.cycles.emission_sampling = 'NONE'; SKINS[name] = m; return m      # lamps light the place, not the bright shapes
    s = N('ShaderNodeBsdfPrincipled'); s.inputs['Roughness'].default_value = rough; s.inputs['Metallic'].default_value = metal; L(s.outputs[0], fade.inputs[1])
    a = N('ShaderNodeAttribute'); a.attribute_name = 'Grey'; g = N('ShaderNodeMath'); g.operation = 'MULTIPLY'; g.inputs[1].default_value = 1.25; L(a.outputs['Fac'], g.inputs[0])
    has = N('ShaderNodeMath'); has.operation = 'MAXIMUM'; none = N('ShaderNodeMath'); none.operation = 'SUBTRACT'; none.inputs[0].default_value = 1; L(a.outputs['Alpha'], none.inputs[1]); L(g.outputs[0], has.inputs[0]); L(none.outputs[0], has.inputs[1])
    base = N('ShaderNodeMix'); base.data_type = 'RGBA'; base.blend_type = 'MULTIPLY'; base.inputs[0].default_value = 1; base.inputs[6].default_value = (grey, grey * 1.01, grey * 1.04, 1); L(has.outputs[0], base.inputs[7]); L(base.outputs[2], s.inputs['Base Color'])
    if picture:
        whole = name == 'floor'; p = N('ShaderNodeNewGeometry') if whole else N('ShaderNodeTexCoord'); v = N('ShaderNodeMapping'); v.inputs['Scale'].default_value = (1 / scale,) * 3; L(p.outputs['Position' if whole else 'Object'], v.inputs[0]); t = N('ShaderNodeTexImage'); t.image = bpy.data.images.load(os.path.join(ROOT, 'SourceArt', 'Textures', f'T_{picture}.png'), check_existing=True); t.projection = 'BOX'; t.projection_blend = .15; L(v.outputs[0], t.inputs[0])
        b = N('ShaderNodeMix'); b.data_type = 'RGBA'; b.blend_type = 'MULTIPLY'; b.inputs[0].default_value = 1; up = N('ShaderNodeVectorMath'); up.operation = 'SCALE'; up.inputs['Scale'].default_value = 5.2; deepen = N('ShaderNodeGamma'); deepen.inputs[1].default_value = 1.7; L(t.outputs[0], deepen.inputs[0]); L(deepen.outputs[0], up.inputs[0]); L(base.outputs[2], b.inputs[6]); L(up.outputs[0], b.inputs[7]); L(b.outputs[2], s.inputs['Base Color'])
        bump = N('ShaderNodeBump'); bump.inputs['Strength'].default_value = .5; bump.inputs['Distance'].default_value = 1.2 if scale > 150 else .12; L(t.outputs[0], bump.inputs['Height']); L(bump.outputs[0], s.inputs['Normal'])
        if name == 'floor': wet = N('ShaderNodeMapRange'); wet.inputs[1].default_value = .18; wet.inputs[2].default_value = .5; wet.inputs[3].default_value = .09; wet.inputs[4].default_value = .62; L(t.outputs[0], wet.inputs[0]); L(wet.outputs[0], s.inputs['Roughness']); bump.inputs['Strength'].default_value = .16
    SKINS[name] = m; return m
def floor(): return paint('floor', .13, .4, 0, 'Concrete', 640)
def stone(): return paint('stone', .2, .85, 0, 'Concrete', 800)
def steel(): return paint('steel', .14, .5, .5, 'Metal', 500)
def light(): return paint('light', 1, glow=26)

SRC = {}
def put(name, at=(0, 0, 0), turn=0, size=(1, 1, 1), skin=None, parent=None):
    o = bpy.data.objects.new(name, SRC[name]); bpy.context.scene.collection.objects.link(o); o.location = at; o.rotation_euler = (0, 0, math.radians(turn)); o.scale = size
    o.material_slots[0].link = 'OBJECT'; o.material_slots[0].material = skin or stone()
    if parent: o.parent = parent
    return o
def box(at, size, skin=None): return put('unit', at, 0, size, skin)
def empty(parent=None, at=(0, 0, 0)):
    o = bpy.data.objects.new('joint', None); bpy.context.scene.collection.objects.link(o); o.parent = parent; o.location = at; o.rotation_mode = 'QUATERNION'; return o
def lamp(at, watts, radius=8, colour=(.92, .96, 1)):
    d = bpy.data.lights.new('lamp', 'POINT'); d.energy = watts * 9e4; d.shadow_soft_size = radius; d.color = colour; o = bpy.data.objects.new('lamp', d); bpy.context.scene.collection.objects.link(o); o.location = at; return o
def panel(at, to, size, watts):
    d = bpy.data.lights.new('sky', 'AREA'); d.energy = watts * 9e4; d.size = size; d.color = (.86, .93, 1); o = bpy.data.objects.new('sky', d); bpy.context.scene.collection.objects.link(o); o.location = at; o.rotation_euler = (Vector(to) - Vector(at)).to_track_quat('-Z', 'Y').to_euler(); return o

# ---------------------------------------------------------------- a body that plays the game's own motion capture
def quat(q): return Quaternion((q[3], q[0], q[1], q[2]))
def turn(pitch, yaw=0, roll=0): return Matrix.Rotation(math.radians(yaw), 3, 'Z') @ Matrix.Rotation(-math.radians(pitch), 3, 'Y') @ Matrix.Rotation(-math.radians(roll), 3, 'X')
class Body:
    def __init__(self, kind, cloth, scale=1.0, skin=.42):
        parts = BODIES[kind]; armour = kind in ('hunter', 'guardian'); look = {'cloth': paint('cloth%g' % cloth, cloth, .95, 0, 'Cloth', 60), 'skin': paint('skin%g' % skin, skin, .55), 'metal': paint('plate', .5, .32, .55, 'Metal', 90) if armour else paint('gear', .13, .45, .7, 'Metal', 60), 'dark': paint('dark', .025, .6)}
        self.root = empty(); self.root.scale = (scale,) * 3; self.scale = scale; self.kind = kind
        def dress(j, name, side=0):
            for mesh, surface in parts.get(name, []):
                if not side or mesh[-2:] not in ('_l', '_r') or mesh.endswith('_l' if side < 0 else '_r'): put(mesh, skin=look[surface], parent=j)
            return j
        pel = dress(empty(self.root, (0, 0, 93)), 'pelvis'); sp = dress(empty(pel, (0, 0, 6)), 'spine'); hd = dress(empty(sp, (2, 0, 56)), 'head'); self.coat = dress(empty(pel, (-6, 0, 4)), 'coat'); self.spine = sp; J = [pel, sp, hd]
        for s in (-1, 1):
            a = dress(empty(sp, (0, s * 21, 44)), 'upperarm', s); e = dress(empty(a, (0, 0, -28)), 'forearm', s); h = dress(empty(e, (0, 0, -26)), 'hand', s); t = dress(empty(pel, (0, s * 9, 0)), 'thigh', s); k = dress(empty(t, (0, 0, -44)), 'shin', s); J += [a, e, h, t, k, dress(empty(k, (0, 0, -41)), 'foot', s)]
        self.J = J; self.tail = -6.0; self.last = None
        if kind == 'keeper': put('gear_lantern_glow', skin=paint('flame', 1, glow=60), parent=sp); self.light = lamp((3, 21.6, 66), 30, 5); self.light.parent = sp
    def beacon(self, r, k):
        """For the wide shots: a flame that can be seen from far away."""
        self.light.data.energy *= k; bpy.ops.mesh.primitive_uv_sphere_add(radius=r, segments=12, ring_count=8); o = bpy.context.object; o.data.materials.append(paint('beacon', 1, glow=160)); o.parent = self.spine; o.location = (3, 21.6, 66); o.visible_shadow = False
    def pose(self, layers, at, yaw, t, extra=None, fix=None):
        """layers: (move, place in the move from 0 to 1, weight). extra: {joint: (pitch, yaw, roll)} added on top. fix: the same, in place of the move."""
        q = np.zeros((15, 4)); q[:, 3] = 1; high = 93
        for name, where, w in layers:
            m = MOVES[name]; n = len(m['q']); f = where % 1 * n if m['loop'] else clamp(where) * (n - 1); a = int(f) % n; b = (a + 1) % n if m['loop'] else min(a + 1, n - 1); s = f - int(f)
            A, C = m['q'][a], m['q'][b]; C = np.where((A * C).sum(1, keepdims=True) < 0, -C, C); to = A * (1 - s) + C * s; to = np.where((q * to).sum(1, keepdims=True) < 0, -to, to); q = q * (1 - w) + to * w; q /= np.linalg.norm(q, axis=1, keepdims=True); high = mix(high, mix(m['height'][a], m['height'][b], s), w)
        for i, j in enumerate(self.J):
            r = quat(q[i])
            if extra and i in extra: r = r @ turn(*extra[i]).to_quaternion()
            if fix and i in fix: r = turn(*fix[i]).to_quaternion()
            j.rotation_quaternion = r
        self.J[0].location = (0, 0, high); self.root.location = at; self.root.rotation_quaternion = Quaternion((0, 0, 1), math.radians(yaw))
        back = lambda i: math.degrees(math.atan2(2 * (q[i][0] * q[i][2] + q[i][3] * q[i][1]), 1 - 2 * (q[i][0] ** 2 + q[i][1] ** 2))); want = -clamp(4 + max(back(6), back(12)) * .8, 0, 52)
        dt = 0 if self.last is None else t - self.last; self.tail = want if self.last is None else mix(self.tail, want, clamp(dt * 7)); self.last = t; self.coat.rotation_quaternion = turn(self.tail + 1.5 * math.sin(t * 1.3), 0, 1.5 * math.sin(t * 2.1)).to_quaternion()

# ---------------------------------------------------------------- places
FACES, HIGHS = ['plate', 'door', 'pipes', 'duct', 'ribs', 'conduit'], ['frames', 'slots', 'louvres', 'ledge', 'mains', 'boxes']
def street(x0, x1, half=400, seed=1, storeys=4):
    """A street along x with dressed walls on both sides."""
    r = np.random.default_rng(seed); n = int((x1 - x0) / 400); box(((x0 + x1) / 2, 0, -60), (x1 - x0, half * 2 + 1600, 120), floor())
    for s in (-1, 1): box(((x0 + x1) / 2, s * (half + 400), 1700), (x1 - x0, 800, 3400))
    for i in range(n):
        x = x0 + 400 * i + 200
        for s in (-1, 1):
            put('face_' + FACES[r.integers(6)], (x, s * half, 0), -90 * s)
            for k in range(storeys): h = HIGHS[r.integers(6)]; put('high_' + h, (x, s * half, 400 + 700 * k), -90 * s); h == 'slots' and put('high_slots_glow', (x, s * half, 400 + 700 * k), -90 * s, skin=paint('window', 1, glow=3))
        if i % 3 == 1:
            for y in np.arange(-half + 200, half, 400): put('truss_piece', (x, y, 900 + 240 * (i % 2)))
def deep(seed=3, near=9000, count=60, spread=60000):
    r = np.random.default_rng(seed)
    for i in range(count):
        a = r.uniform(0, 2 * math.pi); d = near + spread * r.random() ** 1.6; w = r.uniform(1800, 5200); h = r.uniform(40000, 120000); n = 'mega_stack' if i % 2 else 'mega_tower'; at = (math.cos(a) * d, math.sin(a) * d, r.uniform(-9000, 9000)); size = (w / 1000, r.uniform(1800, 5200) / 1000, h / 10000)
        put(n, at, 0, size); put(n + '_glow', at, 0, size, paint('window', 1, glow=3))
    for i in range(9): put('mega_span', (r.uniform(-30000, 30000), 0, r.uniform(-30000, -7000) if i % 3 else r.uniform(17000, 30000)), 90 * (i % 2) + r.uniform(-9, 9), (r.uniform(1.2, 3.4), 16, r.uniform(1, 2.6)))
    for i in range(12): put('mega_shaft', (r.uniform(-24000, 24000), r.uniform(-24000, 24000), r.uniform(14000, 26000)), 0, (1.4, 1.4, 1))
def bridge(x0, x1, wide=400):
    box(((x0 + x1) / 2, 0, -50), (x1 - x0, wide, 100), floor())
    for x in range(int(x0) + 200, int(x1), 400):
        for s in (-1, 1): put('edge_lip', (x, s * wide / 2, 0), 90 * s)
def post(at, watts=60):
    box((at[0], at[1], 230), (7, 7, 460), steel()); box((at[0], at[1], 463), (46, 16, 6), steel()); b = box((at[0], at[1], 457), (40, 11, 5), light().copy()); return b, lamp((at[0], at[1], 440), watts, 12)
def dim(one, k):
    b, l = one; l.data.energy = l['full'] * k if 'full' in l else l.data.energy; b.material_slots[0].material.node_tree.nodes['Emission.001'].inputs[1].default_value = 26 * k
def full(one): one[1]['full'] = one[1].data.energy; return one
def walk(body, x, t, name='Walk', extra=None, y=0, yaw=0, z=0, also=()): body.pose([(name, x / (MOVES[name]['stride'] * body.scale), 1), *also], (x if yaw == 0 else -x, y, z), yaw, t, extra)
def shake(t, much, seed=0): return Vector([much * noise.noise(Vector((t * 1.1, seed + i * 7.3, 0))) for i in range(3)])

# ---------------------------------------------------------------- the shots. Each sets the place up and returns what happens at time t: camera, aim, lens
def shot1():      # falling past the City to one small moving light
    deep(3, 13500, 110); bridge(-9000, 9000); w = Body('wanderer', .02); k = Body('keeper', .12); k.beacon(9, 40); panel((9000, -26000, 42000), (0, 0, 0), 26000, 9000)
    def go(t): walk(k, 300 + 105 * t, t); walk(w, 120 + 105 * t, t, y=-40); u = smooth(t / 6); return (V(-3900 + 2900 * u, -6400 + 5050 * u, 7600 - 7150 * u) + shake(t, 10), V(1500 - 700 * u + 100 * t * u, 2600 * (1 - u), 1200 * (1 - u) + 100), 25)
    return 5.5, go
def shot2():      # crossing: two figures and a drop
    deep(8, 9500, 80); bridge(-9000, 9000); w = Body('wanderer', .02); k = Body('keeper', .12); k.light.data.energy *= 1.6; panel((-9000, 16000, 26000), (0, 0, 0), 16000, 4200)
    def go(t): walk(k, 230 + 115 * t, t, extra={2: (0, 12 * math.sin(t * .8), 0)}); walk(w, -40 + 118 * t, t, y=26); return (V(860 + 60 * t, -640 + 40 * t, 74) + shake(t, 5), V(120 + 118 * t, 20, 118), 34)
    return 4.0, go
def shot3():      # beside the walker
    street(-2400, 4400, 500, 5); w = Body('wanderer', .02); k = Body('keeper', .12); L = [post((x, 380), 50) for x in range(-1200, 4000, 1300)]
    def go(t): x = 124 * t; walk(w, x, t, extra={2: (0, -10 + 22 * smooth(t / 3), 0)}); walk(k, x + 175, t, y=70); return (V(x + 178, -205, 146) + shake(t, 4, 3), V(x + 6, 0, 150), 52)
    return 4.5, go
def shot4():      # the face, and the light begins to fail
    street(-2400, 2400, 500, 9); w = Body('wanderer', .02); key = lamp((170, -120, 235), 20, 26); rim = lamp((-190, 130, 250), 26, 20); L = post((-900, 300), 60)
    def go(t):
        f = 1 if t < 2 else (.25 + .75 * (noise.noise(Vector((t * 9, 0, 0))) > -.05)) if t < 3.1 else .32; key.data.energy = 58e4 * f; rim.data.energy = 170e4 * f; u = smooth((t - 1.9) / .7)
        w.pose([('Idle', t / 4.6, 1)], (0, 0, 0), 0, t, {1: (0, -8 * u, 0), 2: (2 - 5 * u, -8 - 26 * u, 0)}); return (V(92 - 5 * t, -40, 166) + shake(t, 1.6, 5), V(4, 0, 163), 62)
    return 4.5, go
def shot5():      # the lamps go out, one after another, coming closer
    street(-1200, 9000, 400, 14); L = [full(post((x, s * 290), 85)) for x, s in ((700, 1), (1500, -1), (2400, 1), (3400, -1), (4500, 1), (5800, -1), (7200, 1))]; w = Body('wanderer', .02); k = Body('keeper', .12); k.light.data.energy *= .8
    def go(t):
        for i, l in enumerate(L): off = .7 + .46 * (len(L) - 1 - i); dim(l, 1 if t < off else (.5 if noise.noise(Vector((t * 31, i, 0))) > 0 else 0) if t < off + .22 else 0)
        w.pose([('Idle', t / 4.6, 1)], (60, 60, 0), 0, t); k.pose([('Scared', t / 2, smooth(t - 1.5)), ], (0, -70, 0), 0, t) if t > 1.5 else k.pose([('Idle', t / 4.6 + .4, 1)], (0, -70, 0), 0, t); return (V(-330 + 14 * t, 0, 178) + shake(t, 3, 8), V(900, 0, 215), 27)
    return 5.0, go
def shot6():      # it steps out of the dark
    street(-1200, 5200, 400, 21); h = Body('hunter', .5, 1.28); back = lamp((980, 40, 420), 150, 50); front = lamp((-60, -170, 90), 9, 30)
    def go(t): x = 560 - 74 * t; h.pose([('Stalk', -x / (MOVES['Stalk']['stride'] * 1.28), 1)], (x, 0, 0), 180, t, {2: (-6, 9 * math.sin(t * 1.4), 7 * math.sin(t * .9))}, {3: (16 + 6 * math.sin(t * 2.3), 0, 13), 4: (22, 0, 0), 5: (10, 0, 0), 9: (10 - 6 * math.sin(t * 2.3), 0, -15), 10: (28, 0, 0), 11: (14, 0, 0)}); front.data.energy = 110e4 * smooth((t - 1) / 2); return (V(30, -62, 92) + shake(t, 3, 2), V(400, 6, 196 - 5 * t), 35)
    return 4.0, go
def shot7():      # run
    street(-3600, 2600, 400, 27); w = Body('wanderer', .02); h = Body('hunter', .5, 1.28); lamp((-2100, 0, 520), 420, 60); f = lamp((0, 0, 240), 24, 30)
    def go(t): x = -900 + 430 * t; walk(w, x, t, 'Run', y=-30); h.pose([('Run', x / (MOVES['Run']['stride'] * 1.28) + .4, 1)], (x - 620 + 34 * t, 60, 0), 0, t, {2: (10, 0, 0)}); f.location = (x + 260, -120, 230); return (V(x + 330, -64 + 20 * t, 112) + shake(t, 26, 4), V(x - 60, 0, 142), 34)
    return 4.0, go
def shot8():      # the keeper holds the light up, and it stays outside
    street(-2400, 3600, 500, 33); k = Body('keeper', .12); w = Body('wanderer', .02); h = Body('hunter', .5, 1.28); base = k.light.data.energy
    def go(t):
        u = smooth((t - .5) / 1.2); k.light.data.energy = base * (.4 + 8 * u); k.pose([('Idle', t / 4.6, 1)], (0, 0, 0), 0, t, {1: (3 * u, 0, 0), 9: (118 * u, 6, 0), 10: (22 * u, 0, 0)}); w.pose([('Sit', t * .3, 1)], (-95, -90, 0), 20, t)
        d = 330 + 150 * smooth((t - 1.5) / 2.4); h.pose([('Stalk', (d - 330) / 110, 1)], (d, 40, 0), 180, t, {1: (14 * u, 0, 0), 2: (0, 24 * u, 12 * u)}, {3: (14 + 84 * u, 20 * u, 12), 4: (22 + 60 * u, 0, 0), 9: (14, 0, -14), 10: (24, 0, 0)}); return (V(-330, -120, 176) + shake(t, 3, 6), V(150, 20, 150), 33)
    return 4.5, go
def shot9():      # one light in all of it
    deep(17, 13500, 120); bridge(-9000, 9000); box((0, 0, -20000), (900, 900, 39800)); k = Body('keeper', .12); w = Body('wanderer', .02); k.beacon(9, 40); panel((-15000, -22000, 46000), (0, 0, 0), 26000, 7000)
    def go(t): walk(k, 105 * t, t); walk(w, 105 * t - 120, t, y=-46); u = smooth(t / 7); return (V(-420 - 6800 * u ** 1.6, -330 - 6200 * u ** 1.6, 190 + 5200 * u ** 1.5) + shake(t, 6), V(105 * t + 400 * u, 0, 110 + 900 * u), 30)
    return 6.5, go
SHOTS = [shot1, shot2, shot3, shot4, shot5, shot6, shot7, shot8, shot9]
AIR = {1: (34000, .035), 2: (30000, .03), 3: (4200, .022), 4: (3000, .02), 5: (6400, .02), 6: (1700, .034), 7: (2800, .034), 8: (2600, .014), 9: (34000, .035)}      # how far one can see, and how bright the haze is

def scene(k):
    bpy.ops.wm.open_mainfile(filepath=os.path.join(ROOT, 'SourceArt', 'Models', 'Blame.blend')); SKINS.clear(); SRC.clear(); far, g = AIR[k]
    paint.__defaults__ = (*paint.__defaults__[:-2], (g * .9, g * .97, g * 1.08), far)
    for o in list(bpy.data.objects):
        if o.type == 'MESH': SRC[o.name] = o.data; o.data.materials.clear(); o.data.materials.append(None)
        bpy.data.objects.remove(o)
    m = bpy.data.meshes.new('unit'); q = [(x, y, z) for x in (-.5, .5) for y in (-.5, .5) for z in (-.5, .5)]; m.from_pydata(q, [], [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]); m.materials.append(None); SRC['unit'] = m
    S = bpy.context.scene; S.render.engine = 'CYCLES'; c = S.cycles; c.device = 'CPU'; c.samples = int(os.environ.get('SAMPLES', 5 if k in (1, 2, 9) else 8)); c.debug_bvh_type = 'DYNAMIC_BVH'; c.use_adaptive_sampling = True; c.adaptive_threshold = .08; c.use_denoising = True; c.denoiser = 'OPENIMAGEDENOISE'; c.max_bounces = 2; c.diffuse_bounces = 1; c.glossy_bounces = 1; c.caustics_reflective = c.caustics_refractive = False; c.sample_clamp_indirect = 4
    S.render.use_persistent_data = True; S.render.resolution_x, S.render.resolution_y = SIZE; S.render.image_settings.file_format = 'JPEG'; S.render.image_settings.quality = 95; S.view_settings.view_transform = 'Filmic' if 'Filmic' in [v.name for v in S.view_settings.bl_rna.properties['view_transform'].enum_items] else 'AgX'; S.view_settings.look = 'None'; S.view_settings.exposure = 1.1
    w = bpy.data.worlds.new('w'); S.world = w; w.use_nodes = True; b = next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND'); b.inputs[0].default_value = (g * .9, g * .97, g * 1.08, 1); b.inputs[1].default_value = 1
    cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); S.collection.objects.link(cam); S.camera = cam; cam.data.clip_end = 400000; cam.data.clip_start = 5; return S, cam

def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]; out = os.path.abspath(args[0]); test = '--test' in sys.argv; os.makedirs(out, exist_ok=True)
    for k in [int(a) for a in args[1:]] or range(1, len(SHOTS) + 1):
        S, cam = scene(k); length, go = SHOTS[k - 1](); n = round(length * FPS)
        if test: pass
        for f in ([int(n * .5)] if test else list(range(n)))[int(os.environ.get('EVERY', '0/1').split('/')[0])::int(os.environ.get('EVERY', '0/1').split('/')[1])]:
            path = os.path.join(out, f'{k}_{f:04d}.jpg'); at, aim, lens = go(f / FPS)
            if os.path.exists(path) and not test: continue
            # The game's axes are left-handed. The picture is flipped once so left and right are as in the game.
            cam.location = at; cam.rotation_euler = (aim - at).to_track_quat('-Z', 'Y').to_euler(); cam.data.lens = lens; S.render.filepath = path; t0 = time.time(); bpy.ops.render.render(write_still=True); print('frame', k, f, round(time.time() - t0, 2), flush=True)
if __name__ == '__main__': main()
