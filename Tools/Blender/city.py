"""The skin of the City: pieces that hang on the plain walls, floor edges and low blocks. make_models.py calls city().

A wall piece is 400 wide with the wall at x = 0, facing +x. Pieces at walking height (face_) are 400 tall and stay under 18 cm deep, because the walls the player bumps into stay plain.
Pieces above (high_) are 700 tall and start at z = 0; the game puts them at 400 and up. All designs are original. Centimetres, x forward, y right, z up.
"""
import math
from mathutils import Vector
from shapes import *

W, LOW, HIGH = 400, 400, 700
FACES = ('plate', 'door', 'pipes', 'duct', 'ribs', 'conduit')
HIGHS = ('frames', 'slots', 'louvres', 'ledge', 'mains', 'boxes')

def rng(seed):
    s = [seed]
    def roll(a, b): s[0] = (s[0] * 1103515245 + 12345) & 0x7fffffff; return a + (b - a) * (s[0] >> 8) / (0x7fffffff >> 8)
    return roll
def B(x0, x1, y0, y1, z0, z1, bevel=1.5):
    """A box from its sides. Small bevels are left off: there are thousands of these pieces on screen."""
    return block(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), (x1 - x0, y1 - y0, z1 - z0), bevel=bevel if bevel > 2.5 else 0)
def Z(*box): return B(*box[:6], 0)
def bolts(x, points, r=2.4): return [block((x + .8, y, z), (1.6, r * 1.7, r * 1.7), bevel=0) for y, z in points]
def path(points, r):
    """A pipe through points, with round elbows."""
    out = []
    for a, b in zip(points, points[1:]): out.append(tube(a, b, r, r))
    return out + [block(p, (r * 2.3,) * 3, bevel=r * .5) for p in points[1:-1]]
def hang(a, b, sag, r, n=5):
    a, b = Vector(a), Vector(b); pts = [a.lerp(b, i / n) - Vector((0, 0, sag * 4 * (i / n) * (1 - i / n))) for i in range(n + 1)]; return [tube(p, q, r, r) for p, q in zip(pts, pts[1:])]
def plinth(gap=None):
    sides = [(-200, 200)] if gap is None else [(-200, -gap), (gap, 200)]
    return [q for a, b in sides for q in (B(-2, 12, a, b, 0, 26, 3), B(-2, 6, a, b, 26, 34, 2))]

def faces():
    build('face_plate', plinth() + [B(-2, 7, -192, -4, 44, 232, 4), B(-2, 7, 4, 192, 44, 180, 4), B(-2, 5, 4, 192, 188, 392, 4), B(-2, 5, -192, -4, 240, 392, 4), B(5, 11, 26, 120, 206, 262, 2), B(10, 13, 34, 112, 214, 220, .6), B(10, 13, 34, 112, 228, 234, .6), B(10, 13, 34, 112, 242, 248, .6), B(5, 10, -170, -90, 290, 372, 2)]
          + bolts(6, [(y, z) for y in (-182, -14) for z in (56, 138, 220)] + [(y, z) for y in (14, 182) for z in (56, 168)]) + [tube((14, 0, 0), (14, 0, 400), 3, 3), *[B(-2, 17, -5, 5, z, z + 6, 1) for z in (90, 210, 330)]])
    # A shut door nobody has a key to.
    build('face_door', plinth(112) + [B(-2, 17, -128, -98, 0, 318, 4), B(-2, 17, 98, 128, 0, 318, 4), B(-2, 18, -140, 140, 300, 340, 5), B(-2, 5, -98, 98, 0, 300, 1), B(3, 10, -92, -2, 8, 294, 3), B(3, 10, 2, 92, 8, 294, 3)] + mirror([B(8, 14, 12, 82, z, z + 12, 2) for z in (54, 134, 214)] + [B(9, 13, 20, 30, 66, 214, 1), tube((10, 20, 164), (10, 20, 188), 2, 2)])
          + [tube((8, 0, 172), (17, 0, 172), 19, 16), tube((15, 0, 172), (18, 0, 172), 9, 7), B(14, 17, -22, 22, 170, 174, .6), B(-2, 8, -186, -140, 120, 176, 2), B(7, 11, -178, -148, 146, 168, 1), *[tube((9, -174 + 11 * k, 130), (11.5, -174 + 11 * k, 130), 2.6, 2.4) for k in range(3)], B(4, 14, -60, 60, 350, 382, 2), B(-2, 5, -192, 192, 392, 400, 1)])
    build('face_pipes', plinth() + [q for y, r in ((-160, 9), (-128, 6), (-108, 6), (118, 8), (150, 8)) for q in (tube((9, y, 0), (9, y, 400), r, r), *[tube((9, y, z), (9, y, z + 5), r + 2.4, r + 2.4) for z in (70, 238)])] + path([(9, 118, 300), (9, 20, 300), (9, 20, 120), (9, -60, 120), (9, -60, 0)], 5)
          + [B(-2, 4, -178, -90, z, z + 9, 1) for z in (150, 330)] + [B(-2, 4, 100, 168, z, z + 9, 1) for z in (150, 330)] + [tube((9, 20, 210), (16, 20, 210), 3, 3)] + [tube((16, 20 + 13 * math.cos(a), 210 + 13 * math.sin(a)), (16, 20 + 13 * math.cos(a + .9), 210 + 13 * math.sin(a + .9)), 1.5, 1.5) for a in [k * .8976 for k in range(7)]] + [tube((16, 20 - 12 * math.cos(a), 210 - 12 * math.sin(a)), (16, 20 + 12 * math.cos(a), 210 + 12 * math.sin(a)), 1, 1) for a in (0, 1.57)] + [B(-2, 8, 40, 92, 60, 120, 2), B(7, 10, 48, 84, 84, 112, 1)])
    build('face_duct', plinth() + [B(-2, 17, -200, 200, 250, 322, 3), *[B(-2, 18, y, y + 8, 246, 326, 1.5) for y in (-196, -64, 60, 188)], B(-2, 14, -44, 44, 40, 196, 3), *[block((14, 0, 58 + 13 * k), (3, 76, 9), (0, 32, 0), 0) for k in range(10)], B(-2, 16, -26, 26, 196, 250, 2), B(-2, 5, -192, -58, 44, 236, 3), B(-2, 5, 58, 192, 44, 236, 3), B(4, 9, 92, 160, 150, 206, 2)] + bolts(4, [(y, z) for y in (-182, -68, 68, 182) for z in (56, 224)]) + hang((8, -200, 350), (8, 200, 356), 14, 2) + hang((8, -200, 362), (8, 200, 362), 22, 1.6))
    build('face_ribs', plinth() + [q for y in (-168, -84, 0, 84, 168) for q in (B(-2, 15, y - 13, y + 13, 0, 372, 5), B(-2, 17, y - 17, y + 17, 0, 44, 4))] + [B(-2, 17, -200, 200, 366, 400, 5), B(-2, 4, -200, 200, 190, 204, 2)] + [tube((-1, y, z), (3, y, z), 5, 4) for y in (-126, -42, 42, 126) for z in (110, 300)] + hang((7, -70, 340), (7, 70, 330), 60, 1.8) + [B(-2, 6, 24, 62, 90, 160, 2)])
    build('face_conduit', plinth() + [B(-2, 9, -200, 200, z, z + 22, 2) for z in (286, 336)] + [tube((11, -200, z), (11, 200, z), 3.4, 3.4) for z in (291, 299, 341, 349)] + [B(-2, 15, -150, -60, 70, 220, 3), B(14, 17, -142, -68, 78, 212, 2), B(16, 18, -80, -75, 130, 156, .6)] + path([(8, -124, 220), (8, -124, 288)], 4) + path([(8, -90, 220), (8, -90, 340)], 4) + [B(-2, 5, 10, 192, 46, 270, 4), *[B(4, 9, 26 + 40 * k, 52 + 40 * k, 64, 250, 2) for k in range(4)]] + hang((9, -60, 150), (9, 20, 60), 26, 2.2) + bolts(4, [(18, 58), (184, 58), (18, 258), (184, 258)]))

def highs():
    r = rng(5)
    build('high_frames', [Z(-2, 46, y - 16, y + 16, 0, HIGH, 5) for y in (-184, 0, 184)] + [Z(-2, 34, -200, 200, z, z + 34, 4) for z in (40, 330, 640)] + [Z(-2, 12, y0, y0 + 148, z, z + 230, 4) for y0 in (-162, 14) for z in (86, 382)] + [Z(10, 22, -120, -58, 140, 250, 3), tube((20, 92, 370), (20, 92, 640), 9, 9), tube((20, 116, 370), (20, 116, 640), 6, 6)])
    # Slots cut deep into the wall. A few of them are lit; the light is its own piece.
    holes = [(-150 + 75 * c, 70 + 150 * k) for k in range(4) for c in range(5)]
    build('high_slots', [Z(-2, 30, -200, 200, z, z + 62, 4) for z in (0, 148, 298, 448, 598)] + [Z(-2, 24, -200 + 75 * k, -174 + 75 * k, 50, 610, 3) for k in range(6)] + [Z(-2, 36, -200, 200, 660, HIGH, 5)])
    build('high_slots_glow', [Z(1, 3, y - 20, y + 16, z + 6, z + 60, 0) for k, (y, z) in enumerate(holes) if k in (3, 11, 17)])
    build('high_louvres', [Z(-2, 44, -186, 186, 60, 90, 4), Z(-2, 44, -186, 186, 560, 590, 4)] + [Z(-2, 44, y - 9, y + 9, 60, 590, 3) for y in (-180, 0, 180)] + [block((22, y, 124 + 49 * k), (5, 164, 44), (0, 38, 0), 0) for y in (-90, 90) for k in range(9)] + [Z(-2, 18, -200, 200, 610, HIGH, 4), Z(-2, 20, -200, 200, 0, 46, 4)])
    rail = [q for z in (76, 104) for q in (tube((104, -196, z + 200), (104, 196, z + 200), 2.4, 2.4),)] + [tube((104, y, 210), (104, y, 304), 2.8, 2.8) for y in (-196, -98, 0, 98, 196)]
    build('high_ledge', [Z(-2, 112, -200, 200, 190, 212, 3), Z(96, 114, -200, 200, 182, 222, 3)] + [limb((2, y, 90), (92, y, 188), 7, 7) for y in (-150, 0, 150)] + rail + [Z(-2, 14, -60, 60, 212, 440, 4), Z(12, 20, -48, 48, 218, 428, 3), Z(-2, 30, -80, 80, 440, 462, 4)] + [tube((20, y, 462), (20, y, HIGH), 4, 4) for y in (120, 152)] + [tube((20, 120, 480 + 32 * k), (20, 152, 480 + 32 * k), 2, 2) for k in range(7)] + [Z(-2, 22, -190, -100, 260, 400, 4), Z(-2, 16, -200, 200, 600, HIGH, 4)])
    build('high_mains', [tube((40, -110, 0), (40, -110, HIGH), 44, 44), *[tube((40, -110, z), (40, -110, z + 16), 50, 50) for z in (60, 300, 540)], *[Z(-2, 40, -164, -56, z + 2, z + 14, 2) for z in (60, 300, 540)], tube((22, 10, 0), (22, 10, HIGH), 18, 18), tube((22, 54, 0), (22, 54, 420), 14, 14)] + path([(22, 54, 420), (22, 150, 420), (22, 150, HIGH)], 14) + [Z(-2, 30, -20, 84, z, z + 10, 2) for z in (150, 360)] + [Z(-2, 40, 100, 190, 60, 330, 5), Z(38, 46, 112, 178, 80, 180, 3), Z(38, 46, 112, 178, 200, 310, 3)])
    build('high_boxes', [Z(-2, r(30, 90), y, y + w, z, z + h, 5) for y, w, z, h in ((-190, 150, 40, 210), (-30, 100, 90, 130), (90, 100, 10, 260), (-190, 90, 280, 170), (-80, 200, 300, 120), (130, 60, 300, 330), (-190, 130, 480, 190), (-40, 140, 450, 210))]
          + path([(20, -40, 0), (20, -40, 260), (20, 70, 260), (20, 70, 300)], 7) + hang((40, -60, 480), (40, 110, 470), 60, 3) + hang((50, -110, 640), (50, 140, 610), 90, 3) + [Z(-2, 10, -200, 200, 680, HIGH, 3)])
    build('high_top', [Z(-2, 50, -200, 200, 0, 34, 5), Z(-2, 34, -200, 200, -40, 2, 4), *[Z(-2, 44, y - 10, y + 10, -84, -30, 3) for y in (-170, -56, 58, 170)], *[tube((22, y, 30), (22, y, 60 + 90 * abs(math.sin(y))), 3, 2) for y in (-140, 30, 110)]])

def ground():
    # The lip of a floor over nothing, seen from below: a kerb, a beam and what is left of the reinforcement. The drop is towards +x and the floor's edge is at x = 0.
    r = rng(77); bars = []
    for k in range(9):
        y = -180 + 45 * k + r(-10, 10); z = r(-80, -20); out = r(18, 70); bars += [tube((-4, y, z), (out, y + r(-8, 8), z + r(-6, 4)), 1.3, 1.3), tube((out, y, z), (out + r(4, 24), y + r(-16, 16), z - r(10, 60)), 1.3, 1)]
    build('edge_lip', [B(-22, 3, -200, 200, -2, 9, 3), B(-6, 8, -200, 200, -40, -14, 3), B(-6, 5, -200, 200, -100, -60, 3), *[B(-6, 14, y - 11, y + 11, -100, 6, 3) for y in (-188, 188)]] + bars + [tube((-12, y, 6), (-12, y, 96), 2.6, 2.6) for y in (-188, 188)] + hang((-12, -188, 92), (-12, 188, 92), 44, 1.1, 9))
    # Dressing for the low blocks people hide behind: 330 square, 150 tall.
    c = 165
    build('cover_skin', [q for a in range(4) for s in [(lambda x, y, a=a: (x, y) if a == 0 else (-y, x) if a == 1 else (-x, -y) if a == 2 else (y, -x))] for p in (((c, -110), (7, 88, 96)), ((c, 0), (9, 112, 118)), ((c, 110), (7, 88, 96))) for q in [block((*s(*p[0]), 72), (p[1][0], p[1][1], p[1][2]) if a % 2 == 0 else (p[1][1], p[1][0], p[1][2]), bevel=3)]]
          + [B(-172, 172, -172, 172, 140, 153, 4), B(-170, 170, -170, 170, 0, 14, 3)] + [block((x, y, 75), (16, 16, 150), bevel=3) for x in (-162, 162) for y in (-162, 162)] + [B(-120, -20, -100, 60, 153, 160, 2), tube((70, 60, 153), (70, 60, 162), 34, 30), B(40, 120, -130, -40, 153, 157, 1.5)] + [tube((60 + 22 * k, -160, 70), (60 + 22 * k, -174, 70), 6, 6) for k in (-1, 0, 1)])
    # Steel across the streets, one tile long, along y.
    zig = [q for k in range(4) for q in (tube((-26, -200 + 100 * k, 4), (-26, -150 + 100 * k, 74), 3.2, 3.2), tube((-26, -150 + 100 * k, 74), (-26, -100 + 100 * k, 4), 3.2, 3.2))]
    build('truss_piece', [B(x - 6, x + 6, -200, 200, z, z + 9, 1.5) for x in (-26, 26) for z in (0, 70)] + zig + [tube((-26 + 52 * (k % 2), -200 + 50 * k, 4), (26 - 52 * (k % 2), -150 + 50 * k, 4), 2.6, 2.6) for k in range(8)] + [tube((26, q[1].y, q[1].z), (26, q[2].y, q[2].z), 3.2, 3.2) for q in zig] + [tube((0, -200, 88), (0, 200, 88), 9, 9), *hang((14, -200, 0), (14, 200, 0), 26, 2)])

def megas():
    """The large ones. They fill 1000 x 1000 x 10000 around the origin and get stretched to any size."""
    for name, seed in (('mega_tower', 11), ('mega_stack', 47)):
        r, parts, glow, z = rng(seed), [], [], -5000
        while z < 4990:                                    # storeys of different widths, some leaning out over the last
            h = min(r(420, 1300), 5000 - z); w, d = r(620, 930), r(620, 930); cx, cy = r(-24, 24), r(-24, 24); parts.append(block((cx, cy, z + h / 2), (w, d, h), bevel=0))
            parts.append(block((0, 0, z + h - 18), (min(1000, w + 80), min(1000, d + 80), 36), bevel=0)); parts.append(block((0, 0, z + h - 60), (min(1000, w + 40), min(1000, d + 40), 22), bevel=0))
            for k in range(1, int(h / 300)): parts.append(block((cx, cy, z + 300 * k), (w + 22, d + 22, 18), bevel=0))          # floors
            for side in (-1, 1):
                for k in range(int(r(2, 5))):              # ribs up the faces
                    y = r(-.44, .44) * d; parts.append(block((cx + side * w / 2, cy + y, z + h / 2), (r(30, 84), r(16, 52), h), bevel=0)); x = r(-.44, .44) * w; parts.append(block((cx + x, cy + side * d / 2, z + h / 2), (r(16, 52), r(30, 84), h), bevel=0))
                for k in range(int(r(0, 3))):              # rooms hung on the outside
                    q = r(.2, .8) * h; t = r(80, 260); parts.append(block((side * 445, r(-300, 300), z + q), (108, r(90, 300), t), bevel=0)); parts.append(block((r(-300, 300), side * 445, z + r(.2, .8) * h), (r(90, 300), 108, t * .7), bevel=0))
                for k in range(3):                         # windows still lit
                    zz = z + 150 * int(r(0, h / 150)) + 60
                    if r(0, 1) < .55: glow.append(block((cx + side * (w / 2 + 2), cy + r(-.42, .42) * d, zz), (8, r(9, 30), r(16, 26)), bevel=0))
                    if r(0, 1) < .55: glow.append(block((cx + r(-.42, .42) * w, cy + side * (d / 2 + 2), zz), (r(9, 30), 8, r(16, 26)), bevel=0))
            z += h
        build(name, parts + [tube((x, y, -5000), (x, y, 5000), 20, 20) for x, y in ((478, 300), (478, 350), (-478, -280), (330, -478), (-300, 478))] + [tube((x, y, a), (x, y, b), 34, 34) for x, y, a, b in ((462, -180, -5000, 600), (-462, 160, -1400, 5000), (-120, -462, -3000, 3600))]); build(name + '_glow', glow)
    build('mega_span', [block((0, 0, 330), (1000, 10000, 240), bevel=0), block((0, 0, -440), (620, 10000, 110), bevel=0)] + [block((s * 460, 0, 474), (50, 10000, 52), bevel=0) for s in (-1, 1)] + [tube((s * 330, 0 - 5000, 170), (s * 330, 5000, 170), 40, 40) for s in (-1, 1)]
          + [tube((s * 300, y, -400), (s * 300, y + 500 * k, 220), 30, 30) for s in (-1, 1) for y in range(-4500, 4501, 1000) for k in (-1, 1)] + [block((0, y, -40), (720, 90, 700), bevel=0) for y in range(-5000 + 55, 5001, 1978)] + [block((s * 498, -4875 + 250 * k, 330), (26, 60, 300), bevel=0) for s in (-1, 1) for k in range(40)] + [block((s * 380, y, -250), (300, 420, 260), bevel=0) for s, y in ((1, -3200), (-1, -700), (1, 1500), (-1, 3900))])
    build('mega_shaft', [tube((0, 0, -4300), (0, 0, 5000), 290, 320)] + [tube((0, 0, z), (0, 0, z + 80), 420 + 70 * (k % 3 == 0), 420 + 70 * (k % 3 == 0)) for k, z in enumerate(range(-4200, 4900, 350))] + [tube((390 * math.cos(a), 390 * math.sin(a), -4600 + 500 * (i % 3)), (390 * math.cos(a), 390 * math.sin(a), 5000), 30, 30) for i, a in enumerate([k * .628 for k in range(10)])]
          + [tube((0, 0, -5000), (0, 0, -4300), 120, 260)] + [block((410 * math.cos(a), 410 * math.sin(a), z), (150, 150, 260), (0, 0, math.degrees(a)), 0) for a, z in ((.3, -2600), (2.2, -900), (4, 1200), (5.4, 3300), (1.3, 2500))])

def city():
    faces(); highs(); ground(); megas()
