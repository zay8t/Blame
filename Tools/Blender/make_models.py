"""Builds every character, enemy and the emitter as Blender models.

Run it in Blender (Scripting tab, Run Script), or with:  pip install bpy  then  python Tools/Blender/make_models.py
Add --pack to write only the browser's copy, --kit to rebuild only the City pieces, or --people to rebuild only the figures (people.py), and leave the rest of Blame.blend alone.
It writes SourceArt/Models/: Blame.blend to edit by hand, one .fbx per part for Unreal, and models.json for the browser version.

Each body part is its own mesh with its pivot on the joint, so the game's animation code can move it.
Coordinates here are the game's: centimetres, x forward, y right, z up. All designs are original.
To replace a part, model over it in Blame.blend, keep its name and pivot, and run export_only() from this file.
"""
import base64, json, math, os, struct, sys
import bpy, bmesh
from mathutils import Euler, Matrix, Vector, noise

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from shapes import *
import people as figures, city as skin
from people import BODIES
from human import shade

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
OUT = os.path.join(ROOT, 'SourceArt', 'Models')

# ---------------------------------------------------------------- the models
THIGH = SHIN = 44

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
    # Points along x. The hand closes round the handle at (-14, 0, 0), so the body sits above it.
    coils = [tube((x, 0, 9), (x + 1.5, 0, 9), 3.5 - .1 * k, 3.5 - .1 * k) for k, x in enumerate((9, 12.4, 15.8, 19.2, 22.6))]
    build('emitter', [block((-14, 0, -.6), (4.4, 2.9, 11.5), (0, 14, 0), 1.2), block((-8, 0, -1.4), (1, 1.6, 4), (0, -14, 0), .3), block((-6.5, 0, -4.4), (12, 2, 1), (0, 0, 0), .3),
        block((-6, 0, 9), (27, 5, 7.6), bevel=1.2), block((-17, 0, 8.4), (8, 6.2, 9.4), (0, -4, 0), 1.6), limb((-20, 0, 9.4), (-23.5, 0, 9.4), 2.7, 2.2), block((-3, 0, 13.6), (22, 1.8, 1.8), bevel=.5),
        limb((6, 0, 9), (31, 0, 9), 2, 1.6), *coils, block((16.5, 0, 5.2), (19, 2.2, 1.7), bevel=.5), block((17, 0, 12.9), (17, 1.8, 1.3), bevel=.4), tube((27.5, 0, 9), (32.5, 0, 9), 2.9, 2.5), block((1, 0, 4.2), (9, 3.4, 4), (0, 0, 0), .8)]
        + mirror([block((-5, 2.7, 9.6), (15, .8, 3.2), bevel=.2), block((-17, 3.2, 8.6), (4.6, .9, 5), bevel=.3), *[block((-11 + 2.2 * k, 2.6, 6.6), (1.1, .7, 1.8), bevel=.15) for k in range(6)], limb((-13, 2.9, 11.6), (7, 2.5, 12.4), .55, .55), limb((7, 2.5, 12.4), (10, 1.4, 11), .55, .55)]))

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

def kit():
    """The things to find in the City and what fills its rooms. The skin of its walls is in city.py. The large pieces fill a 1000 x 1000 x 10000 box around the origin, so the game can stretch them like a plain block."""
    skin.city()
    # An arch across the whole City. The legs stand outside the map, y -5000 to 5000. z runs from -5000 at the feet to 5000.
    curve = [Vector((0, -4600 * math.cos(math.pi * i / 14), -1500 + 5900 * math.sin(math.pi * i / 14))) for i in range(15)]
    ribs = []
    for i in range(14):
        a, b = curve[i], curve[i + 1]; ribs.append(block((a + b) / 2, (1000, (b - a).length * 1.3, 620), (math.degrees(math.atan2(b.z - a.z, b.y - a.y)), 0, 0), 0)); ribs.append(block(a, (700, 260, 900), (math.degrees(math.atan2(b.z - a.z, b.y - a.y)), 0, 0), 0))
    build('mega_rib', ribs + [block((0, s * 4650, -3250), (1000, 640, 3500), bevel=0) for s in (-1, 1)] + [block((x, s * 4650, -3250), (120, 700, 3500), bevel=0) for s in (-1, 1) for x in (-380, 0, 380)])
    # Furniture of the machine: a pump and a fan.
    build('prop_machine', [block((-4, 0, 14), (62, 170, 28), bevel=2), tube((-4, -62, 74), (-4, 30, 74), 38, 38), tube((-4, -70, 74), (-4, -62, 74), 44, 44), tube((-4, 30, 74), (-4, 38, 74), 44, 44), block((-6, 62, 62), (52, 42, 96), bevel=2), block((22, 62, 84), (4, 30, 30), bevel=.6), limb((-4, -20, 110), (-4, -20, 210), 9, 9), limb((-4, -20, 210), (-34, -20, 224), 9, 9), limb((-6, 62, 108), (-6, 62, 150), 6, 6), limb((-6, 62, 150), (-34, 62, 162), 6, 6)]
          + [tube((-4, -46 + 22 * k, 74), (-4, -43 + 22 * k, 74), 41, 41) for k in range(4)] + [block((-4, y, 34), (54, 10, 34), bevel=1) for y in (-52, 20)])
    build('prop_fan', [block((-22, 0, 150), (24, 190, 14), bevel=1), block((-22, 0, 330), (24, 190, 14), bevel=1), block((-22, -90, 240), (24, 14, 180), bevel=1), block((-22, 90, 240), (24, 14, 180), bevel=1), tube((-30, 0, 240), (-8, 0, 240), 15, 13)]
          + [block((-20, 42 * math.cos(a), 240 + 42 * math.sin(a)), (3, 62, 24), (math.degrees(a), 22, 0), .4) for a in [k * 1.0472 for k in range(6)]] + [tube((-9, y, 158), (-9, y, 322), 1.5, 1.5) for y in range(-75, 76, 25)])
    # Things to find.
    build('find_cell', [tube((0, 0, 0), (0, 0, 8), 26, 26), tube((0, 0, 8), (0, 0, 62), 9, 7), tube((0, 0, 62), (0, 0, 68), 17, 17)] + [tube((15 * math.cos(a), 15 * math.sin(a), 66), (15 * math.cos(a), 15 * math.sin(a), 108), 1.6, 1.6) for a in (.5, 2.6, 4.7)] + [tube((0, 0, 106), (0, 0, 111), 17, 17)])
    build('find_core', [tube((0, 0, 71), (0, 0, 104), 9.5, 9.5)])
    build('find_record', [block((0, 0, 84), (14, 74, 168), (0, -7, 0), 2.5), block((0, 0, 7), (54, 96, 14), bevel=2)] + [block((-9.6 - .123 * (z - 84), -24 + w / 2, z), (1.6, w, 3), (0, -7, 0), 0) for z, w in ((146, 44), (137, 30), (128, 48), (119, 38), (110, 20), (96, 46), (87, 34))])
    build('sentry_base', [tube((0, 0, 0), (0, 0, 14), 48, 40), tube((0, 0, 14), (0, 0, 236), 9, 6), tube((0, 0, 120), (0, 0, 132), 14, 14), block((0, 0, 236), (22, 22, 14), bevel=2)] + [tube((44 * math.cos(a), 44 * math.sin(a), 0), (8 * math.cos(a), 8 * math.sin(a), 96), 4.5, 3) for a in (.52, 2.62, 4.71)] + [tube((11, 4 * k, 14), (9, 4 * k, 230), 1.6, 1.6) for k in (-1, 1)])
    build('sentry_head', [tube((-26, 0, 0), (20, 0, 0), 23, 27), tube((20, 0, 0), (30, 0, 0), 20, 17), tube((-44, 0, 0), (-26, 0, 0), 9, 20), block((-14, 0, 30), (44, 9, 26), (0, 14, 0), 1.5), block((26, 0, 21), (26, 50, 5), (0, -12, 0), 1)] + mirror([block((-6, 27, 2), (34, 7, 24), (0, 0, -6), 1.4), tube((-20, 24, -8), (-34, 14, -20), 2.4, 2.4)]))

    # The blind one: a horn on a neck, made to be spoken into.
    bell = [(-34, 9), (-14, 12), (6, 17), (24, 26), (38, 38), (48, 54)]
    build('listener_horn', [tube((x0, 0, 236), (x1, 0, 236 + 0), r0, r1) for (x0, r0), (x1, r1) in zip(bell, bell[1:])] + [tube((48, 0, 236), (51, 0, 236), 57, 57)]
          + [block((8 + 36 * .5, 40 * math.cos(a), 236 + 40 * math.sin(a)), (56, 2.4, 5), (math.degrees(a), 0, 0), .4) for a in [k * .7854 for k in range(8)]] + mirror([tube((-30, 14, 236), (-6, 30, 262), 2, 2), block((-22, 22, 214), (30, 6, 30), (0, 0, 10), 1.5)]) + [block((-40, 0, 252), (26, 10, 44), (0, -24, 0), 1.5)])
    build('listener_core', [tube((50, 0, 236), (52.5, 0, 236), 49, 49), limb((-20, 0, 176), (-24, 0, 226), 13, 9), ball((-6, 0, 180), (30, 34, 11)), limb((-24, 0, 226), (-18, 0, 238), 9, 8)] + [tube((-24 - .08 * (z - 186), 0, z), (-24 - .08 * (z - 186), 0, z + 3), 15, 15) for z in range(186, 226, 9)] + mirror([ball((18, 34, 180), (9, 9, 9)), ball((-26, 34, 180), (9, 9, 9)), limb((-26, 6, 200), (-8, 30, 182), 2, 2)]))
    # The mason: a building machine that hangs from a cable. An original design: a drum in a cage, with three long arms.
    build('mason_body', [tube((0, 0, -60), (0, 0, 60), 120, 120), tube((0, 0, 60), (0, 0, 96), 120, 60), tube((0, 0, 96), (0, 0, 190), 22, 16), tube((0, 0, -86), (0, 0, -60), 84, 120)] + [tube((0, 0, z), (0, 0, z + 12), 132, 132) for z in (-50, -6, 38)]
          + [block((150 * math.cos(a), 150 * math.sin(a), 0), (18, 44, 150), (0, 0, math.degrees(a)), 3) for a in [k * math.pi / 3 for k in range(6)]] + [tube((165 * math.cos(a), 165 * math.sin(a), 74), (18 * math.cos(a), 18 * math.sin(a), 180), 4, 4) for a in [k * math.pi / 3 for k in range(6)]]
          + [block((0, s * 176, 14), (110, 46, 70), bevel=4) for s in (-1, 1)] + [tube((60, s * 176, 30), (120, s * 200, 120), 6, 6) for s in (-1, 1)])
    build('mason_arm', [ball((96, 0, 0), (26, 26, 26)), limb((96, 0, 0), (196, 0, -210), 17, 13), limb((100, 16, -10), (188, 16, -196), 5, 5), ball((196, 0, -210), (20, 20, 20)), limb((196, 0, -210), (44, 0, -440), 12, 7), limb((186, -14, -224), (66, -12, -404), 3.5, 3.5), tube((44, 0, -440), (22, 0, -474), 9, 3.5), tube((92, -30, 0), (92, 30, 0), 12, 12)])
    # The porter: it walks over the whole City with a block of streets on its back. An original design, in real size: 25600 across. The origin is at the height of its hips.
    r, load, glow = skin.rng(23), [], []
    for k in range(26):      # the streets it carries
        w, d, h = r(700, 1700), r(700, 1900), r(900, 5200) * (1 - .35 * (k % 3 == 0)); x, y = r(-3000, 3000), r(-6200, 6200); load.append(block((x, y, 1900 + h / 2), (w, d, h), bevel=0)); load.append(block((x, y, 1900 + h * .7), (w + 130, d + 130, 60), bevel=0))
        for s in (-1, 1):
            if r(0, 1) < .8: glow.append(block((x + s * (w / 2 + 6), y + r(-.4, .4) * d, 1900 + r(.15, .9) * h), (12, r(60, 150), r(70, 110)), bevel=0))
    build('porter_body', load + [block((0, 0, 1700), (7600, 14200, 420), bevel=0), block((0, 0, 1250), (6400, 12600, 520), bevel=0), tube((-4300, 0, 300), (4300, 0, 300), 900, 900)]
          + [q for s in (-1, 1) for q in (block((s * 3400, 0, 700), (1300, 24600, 700), bevel=0), block((s * 3400, 0, 1150), (700, 25400, 240), bevel=0), tube((s * 2500, -12200, 250), (s * 2500, 12200, 250), 130, 130))]
          + [block((0, y, 520), (8200, 300, 900), bevel=0) for y in range(-11000, 11001, 2200)] + [tube((s * 3400, t * 12900, 0), (s * 3400, t * 12100, 0), 900, 900) for s in (-1, 1) for t in (-1, 1)]
          + [block((s * 3400, t * 11600, 950), (1900, 1500, 1500), bevel=0) for s in (-1, 1) for t in (-1, 1)] + [tube((s * 3000, y, 1500), (s * 3000, y + 2400, 200), 90, 90) for s in (-1, 1) for y in range(-10800, 8401, 2400)]
          + [tube((s * 4300, y, 0), (s * 4300, y, 900), 300, 200) for s in (-1, 1) for y in (-8000, -4000, 4000, 8000)])
    build('porter_glow', glow + [tube((s * 4300, y, -30), (s * 4300, y, 0), 260, 260) for s in (-1, 1) for y in (-8000, -4000, 4000, 8000)] + [tube((s * 4300, 0, 300), (s * 4340, 0, 300), 620, 620) for s in (-1, 1)])
    build('porter_thigh', [tube((0, 0, 700), (0, 0, -8600), 520, 340), block((0, 0, -2400), (1250, 760, 2600), bevel=0), block((0, 0, -5600), (980, 640, 1800), bevel=0), tube((-560, 0, -600), (-420, 0, -8200), 110, 90), tube((560, 0, -600), (420, 0, -8200), 110, 90)] + [tube((0, 0, z), (0, 0, z - 160), 640, 640) for z in (-900, -4100, -7000)])
    build('porter_shin', [tube((0, -620, 0), (0, 620, 0), 620, 620), tube((0, 0, 0), (0, 0, -8700), 400, 280), block((330, 0, -3600), (240, 420, 5600), bevel=0), tube((-420, 0, -900), (-300, 0, -7600), 90, 80), tube((0, 0, -8300), (0, 0, -9000), 420, 900)] + [tube((0, 0, z), (0, 0, z - 140), 480, 480) for z in (-2000, -5000, -7600)])
    # The moth: a small machine that lives around lamps. An original design: a lens for a face, a ribbed tail and slatted wings.
    build('moth_core', [ball((2, 0, 0), (8, 5, 5)), tube((8, 0, 0), (12, 0, 0), 4.4, 3.4), tube((12, 0, 0), (12.8, 0, 0), 2.6, 2.6)] + [tube((-6 - 4 * k, 0, -.5 * k), (-9 - 4 * k, 0, -.5 * k), 4 - .7 * k, 3.6 - .7 * k) for k in range(4)] + mirror([limb((9, 2, 3), (17, 7, 9), .4, .25), limb((3, 3, -4), (6, 7, -10), .5, .3), limb((-2, 3, -4), (-5, 7, -10), .5, .3)]))
    for side, s in (('l', -1), ('r', 1)):
        build('moth_wing_' + side, [limb((4, s * 3, 1), (7, s * 34, 2), .9, .4), limb((0, s * 3, 1), (-15, s * 24, 1), .7, .3)] + [block((3 - 2.2 * k, s * (10 + 5.5 * k), 1.2), (17 - 1.6 * k, 4.6, .5), (0, 0, s * -8 * k), .1) for k in range(5)])
    # A listening horn on a lamp post: a wide mouth towards the street, a tube down the post and an ear cup. x points away from the post.
    flare = [(8, 6), (18, 8), (28, 12), (38, 19), (46, 29), (50, 36)]
    build('horn_body', [tube((a[0], 0, 214), (b[0], 0, 214), a[1], b[1]) for a, b in zip(flare, flare[1:])] + [tube((50, 0, 214), (52, 0, 214), 37, 37), tube((-10, 0, 214), (9, 0, 214), 11, 11), block((0, 0, 214), (20, 20, 34), bevel=1), limb((10, 0, 206), (12, 0, 168), 4, 4), limb((12, 0, 168), (16, 0, 156), 4, 4), tube((14, 0, 154), (26, 0, 154), 6, 11), tube((26, 0, 154), (28, 0, 154), 12, 12)] + [block((0, 0, z), (19, 19, 5), bevel=.5) for z in (176, 160)])
    # The dark inside of its mouth, and of the ear cup.
    build('horn_throat', [tube((50, 0, 214), (53, 0, 214), 32, 32), tube((26, 0, 154), (29, 0, 154), 9.5, 9.5)])
    # A tram of three cars that hangs from a rail. It runs along y. Original, in real size.
    cars, lit = [], []
    for y in (-2560, 0, 2560):
        cars += [block((0, y, 0), (420, 2360, 470), bevel=30), block((0, y, 250), (300, 2100, 60), bevel=0), block((0, y, -250), (260, 1900, 50), bevel=0), block((0, y, 30), (436, 2100, 210), bevel=0)]
        cars += [block((0, y + s * 800, 340), (120, 150, 130), bevel=0) for s in (-1, 1)] + [block((0, y + 1280, 0), (300, 220, 330), bevel=0)] * (y < 2560)
        lit += [block((s * 220, y - 910 + 260 * k, 35), (8, 190, 130), bevel=0) for s in (-1, 1) for k in range(8) if (k * 7 + y // 640 + s) % 11] + [block((0, y, -278), (70, 1700, 8), bevel=0)]
    build('tram_body', cars); build('tram_glow', lit + [block((s * 120, t * 3744, -90), (80, 10, 60), bevel=0) for s in (-1, 1) for t in (-1, 1)])
    # A bell on a lamp post: a bracket, the bell itself from its pivot down, and the crank that winds it. x points away from the post.
    build('bell_mount', [block((0, 0, 262), (20, 20, 26), bevel=1), block((20, 0, 270), (44, 7, 7), bevel=1), limb((6, 0, 236), (30, 0, 266), 2, 2), block((34, 0, 264), (7, 14, 14), bevel=1), block((8, 0, 118), (18, 24, 40), bevel=1.5)] + [block((0, 0, z), (18, 18, 5), bevel=.5) for z in (134, 102)])
    shape = [(0, 6), (-4, 11), (-10, 14), (-24, 16), (-36, 20), (-43, 25), (-46, 25.5)]
    build('bell_body', [tube((0, 0, 2), (0, 0, -3), 4, 4)] + [tube((0, 0, a[0]), (0, 0, b[0]), a[1], b[1]) for a, b in zip(shape, shape[1:])] + [tube((0, 0, -31), (0, 0, -33), 19.6, 20.6), ball((0, 0, -50), (5, 5, 6))])
    build('bell_crank', [tube((-2, 0, 0), (5, 0, 0), 4, 4), block((3, 0, 11), (3, 4, 24), bevel=.5), tube((3, 0, 21), (17, 0, 21), 2, 2)])
    # A switch, a vent and the keeper's lantern.
    build('switch_base', [block((26, 0, 9), (74, 120, 18), bevel=2), block((34, 0, 92), (34, 96, 150), bevel=2.5), block((15, 0, 112), (8, 26, 92), bevel=1), tube((0, -15, 112), (0, 15, 112), 9, 9), block((34, 0, 172), (44, 108, 10), bevel=1.5)] + mirror([block((15.5, 34, 128), (4, 20, 34), bevel=.6), block((15.5, 34, 84), (4, 20, 26), bevel=.6), tube((40, 38, 170), (40, 38, 420), 7, 7), block((8, 13, 112), (24, 4, 30), bevel=.8)]))
    build('switch_lever', [tube((0, 0, 0), (0, 0, 74), 3.4, 2.6), tube((0, -13, 74), (0, 13, 74), 4.2, 4.2), tube((0, -7, 0), (0, 7, 0), 7, 7)])
    build('vent_grate', [block((0, s * 150, 3), (320, 20, 10), bevel=1.5) for s in (-1, 1)] + [block((s * 150, 0, 3), (20, 320, 10), bevel=1.5) for s in (-1, 1)] + [block((0, y, 1), (290, 9, 8), bevel=0) for y in range(-126, 127, 28)] + [block((x, 0, -1), (9, 290, 5), bevel=0) for x in (-70, 0, 70)])
    # More furniture: a tank, a bench, castings, a row of ears on the wall, a console.
    build('prop_tank', [tube((14, 0, 26), (14, 0, 232), 58, 58), tube((14, 0, 232), (14, 0, 250), 58, 34), tube((14, 0, 0), (14, 0, 26), 44, 58), tube((14, 0, 250), (14, 0, 292), 10, 10), tube((14, 0, 292), (-34, 0, 292), 9, 9), block((72, 0, 150), (6, 8, 120), bevel=1), tube((74, 0, 74), (84, 0, 74), 15, 15)] + [tube((14, 0, z), (14, 0, z + 6), 60, 60) for z in (70, 128, 186)])
    build('prop_bench', [block((6, 0, 44), (46, 176, 6), bevel=1.5), block((-15, 0, 76), (5, 176, 34), (0, -8, 0), 1.2)] + mirror([block((6, 66, 20), (38, 8, 42), bevel=1)]) + [block((-28, 0, 232), (6, 150, 34), bevel=1), tube((-26, -60, 215), (-26, -60, 130), 2, 2), tube((-26, 60, 215), (-26, 60, 130), 2, 2)])
    build('prop_ingots', [block((2 + 8 * (k % 2), -52 + 52 * (k % 3) + 14 * (k // 3), 14 + 26 * (k // 3)), (62, 40, 24), (0, 0, (k * 37) % 11 - 5), 3) for k in range(8)] + [tube((36, -78, 0), (30, -78, 190), 3, 3), tube((30, -78, 190), (-30, -78, 200), 3, 3)])
    build('prop_ears', [tube((-34, y, z), (-6, y, z), 5, r) for y, z, r in ((-50, 150, 24), (6, 196, 34), (58, 132, 20), (-12, 98, 16), (48, 236, 15), (-56, 232, 18))] + [tube((-34, y, z), (-32, y, z), 9, 9) for y, z in ((-50, 150), (6, 196), (58, 132))] + [tube((-30, 0, 20), (-30, 0, 290), 4, 4), tube((-30, -56, 40), (-30, -56, 260), 2.5, 2.5)])
    build('prop_console', [block((-6, 0, 42), (52, 168, 84), bevel=3), block((4, 0, 92), (60, 172, 8), (0, 18, 0), 1.5), block((-28, 0, 150), (8, 160, 96), (0, -6, 0), 1.5)] + [block((8 + 6 * (k % 2), -66 + 19 * k, 95 - 2 * (k % 2)), (9, 8, 9), (0, 18, 0), .8) for k in range(8)] + [tube((-24, -54 + 36 * k, 160), (-21, -54 + 36 * k, 160), 12, 12) for k in range(4)])

def pack(o):
    """Positions, normals and texture coordinates as small integers, for the browser."""
    m = o.data; seen, verts, index = {}, [], []
    uv = m.uv_layers.active.data; normals = m.corner_normals; grey = m.color_attributes.get('Grey'); dark = [round(g.color_srgb[0] * 255) for g in grey.data] if grey else None
    size = max(max(abs(c) for c in v.co) for v in m.vertices) or 1
    for loop in m.loops:
        p = m.vertices[loop.vertex_index].co; n = normals[loop.index].vector; t = uv[loop.index].uv
        # Browser axes: x right, y up, z back.
        key = (*(round(c / size * 32767) for c in (p.y, p.z, -p.x)), *(round(c * 127) for c in (n.y, n.z, -n.x)), *((0, 0) if size > 2000 else (round(c * 1024) for c in t)))      # the large pieces take their texture from the world
        if dark: key += (dark[loop.vertex_index],)
        if key not in seen:
            seen[key] = len(verts); verts.append(key)
        index.append(seen[key])
    # x,y,z mapped to y,z,-x keeps handedness, because the game's own axes are left-handed: flip the winding.
    index = [i for k in range(0, len(index), 3) for i in (index[k], index[k + 2], index[k + 1])]
    assert len(verts) < 65536, f'{o.name} has {len(verts)} points, more than the browser can index'
    b = lambda fmt, data: base64.b64encode(struct.pack('<%d%s' % (len(data), fmt), *data)).decode()
    return {'s': round(size, 4), 'p': b('h', [c for v in verts for c in v[:3]]), 'n': b('b', [c for v in verts for c in v[3:6]]), 't': b('h', [c for v in verts for c in v[6:8]]), 'i': b('H', index), **({'c': b('B', [v[8] for v in verts])} if dark else {})}

def shading(names):
    """Dark corners and worn edges for the hard pieces. Reach grows with the piece."""
    for n in names:
        o = bpy.data.objects[n]
        if o.type != 'MESH' or n.endswith('_glow') or len(o.data.vertices) > 40000: continue
        size = max(o.dimensions) or max(max(abs(c) for c in v.co) for v in o.data.vertices); shade(o, reach=max(6, min(size * .22, 900)), rays=28, wear=.0 if n.startswith('mega_') else .22, floor=.2)

WORN = {m for b in BODIES.values() for items in b.values() for m, _ in items}
def slim(o):
    """A lighter copy of a body part for the browser. Unreal gets the full one."""
    n = len(o.data.polygons)
    if o.name not in WORN or n < 1400: return o
    c = o.copy(); c.data = o.data.copy(); bpy.context.scene.collection.objects.link(c); keep = min(n, 900 + n * (.42 if o.name.startswith(('face_', 'hand')) else .26)); modify(c, 'DECIMATE', ratio=keep / n); return c

def export_only(skip=(), fbx=True):
    os.makedirs(OUT, exist_ok=True)
    parts = [o for o in bpy.data.objects if o.type == 'MESH']; packed = {}
    for o in sorted(parts, key=lambda o: o.name):
        c = slim(o); packed[o.name] = pack(c)
        if c is not o: m = c.data; bpy.data.objects.remove(c); bpy.data.meshes.remove(m)
    with open(os.path.join(OUT, 'models.json'), 'w') as f:
        json.dump({'bodies': BODIES, 'parts': packed}, f, separators=(',', ':'))
    for o in parts:
        if o.name in skip or not fbx or o.name.endswith('_far'):      # only the browser uses these
            continue
        c = o.copy(); c.data = o.data.copy(); bpy.context.scene.collection.objects.link(c)
        # Unreal mirrors y and multiplies metres by 100 when it imports.
        c.data.transform(Matrix.Diagonal((.01, -.01, .01, 1))); c.data.flip_normals(); c.location = (0, 0, 0)
        bpy.ops.object.select_all(action='DESELECT'); c.select_set(True); bpy.context.view_layer.objects.active = c
        bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, 'SM_' + o.name + '.fbx'), use_selection=True, object_types={'MESH'}, mesh_smooth_type='FACE', colors_type='SRGB', add_leaf_bones=False, bake_anim=False)
        m = c.data; bpy.data.objects.remove(c); bpy.data.meshes.remove(m)

def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    if '--pack' in sys.argv:      # only models.json, from Blame.blend as it is
        bpy.ops.wm.open_mainfile(filepath=os.path.join(OUT, 'Blame.blend')); return export_only(fbx=False)
    if '--people' in sys.argv:
        bpy.ops.wm.open_mainfile(filepath=os.path.join(OUT, 'Blame.blend')); worn = {m for b in BODIES.values() for items in b.values() for m, _ in items} | {'gear_lantern_glow', 'emitter'}
        for o in list(bpy.data.objects):
            if o.name in worn: bpy.data.meshes.remove(o.data)
        was = set(bpy.data.objects.keys()); figures.people(); weapon(); shading(['emitter']); export_only(was)
    elif '--kit' in sys.argv:
        # Rebuilds only the pieces from kit() and keeps everything else in Blame.blend as it is, hand edits included.
        bpy.ops.wm.open_mainfile(filepath=os.path.join(OUT, 'Blame.blend')); was = set(bpy.data.objects.keys())
        for o in list(bpy.data.objects):
            if o.name.startswith(('mega_', 'find_', 'sentry_', 'listener_', 'moth_', 'mason_', 'porter_', 'horn_', 'tram_', 'bell_', 'switch_', 'vent_', 'face_plate', 'face_door', 'face_pipes', 'face_duct', 'face_ribs', 'face_conduit', 'high_', 'edge_', 'cover_', 'truss_')) or o.name in ('prop_machine', 'prop_fan', 'prop_tank', 'prop_bench', 'prop_ingots', 'prop_ears', 'prop_console'):
                was.discard(o.name); bpy.data.meshes.remove(o.data)
        kit(); shading([o.name for o in bpy.data.objects if o.name not in was]); export_only(was)
    else:
        figures.people(); done = set(bpy.data.objects.keys()); machines(); weapon(); props(); kit(); shading([o.name for o in bpy.data.objects if o.name not in done])
        export_only()
    # Spread the parts out so the file is easy to browse. Positions are ignored by the export.
    big = [o for o in bpy.data.objects if o.name.startswith('mega_')]
    for i, o in enumerate(sorted((o for o in bpy.data.objects if o not in big), key=lambda o: o.name)):
        o.location = ((i % 8) * 160, (i // 8) * 160, 0)
    for i, o in enumerate(big):
        o.location = (-8000, (i - 2) * 12000, 5000)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'Blame.blend'), compress=True)
    for o in bpy.data.objects:
        print('%-16s %5d triangles' % (o.name, len(o.data.polygons)))

if __name__ == '__main__':
    main()
