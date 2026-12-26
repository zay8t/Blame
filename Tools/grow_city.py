# Builds the full-size maps in Source/Blame/CityMaps.h from the hand-drawn sections in Tools/core_maps.txt.
# Run:  python Tools/grow_city.py     then  python Tools/check_levels.py  and  python Tools/export_web.py
#
# Each hand-drawn section keeps its layout and sits in the middle of the City, with side rooms added to it.
# Between the sections stand the districts below. PLAN says which, and where.
# Running this again overwrites CityMaps.h, so change the plan or the seed here if you want to keep hand edits out of danger.
import os, random, re
from collections import deque

HERE = os.path.dirname(os.path.abspath(__file__))
W, C, CORE = 61, 30, 21
PAD = (W - CORE) // 2
SOLID = set('@# ab')
PAIRS = ('12', '34', '56', '78')

# After which hand-drawn row (counted from 0) each group of districts goes. 'pocket' is a place to rest.
PLAN = {
    1: {47: ['hall', 'maze', 'pocket', 'chasm', 'pocket'], 58: ['blocks', 'pocket', 'well']},
    2: {34: ['stacks', 'nest', 'pocket'], 47: ['gates', 'lanes', 'pocket', 'well']},
    3: {39: ['chasm', 'blocks', 'pocket'], 52: ['hall', 'pocket', 'gates', 'pocket', 'platforms']},
    4: {14: ['lanes', 'stacks', 'pocket'], 36: ['maze', 'pocket'], 48: ['chasm', 'blocks', 'pocket']},
    5: {19: ['well', 'hall'], 31: ['nest', 'pocket', 'chasm'], 44: ['blocks', 'pocket', 'gates', 'pocket']},
    6: {27: ['maze', 'pocket', 'hall', 'pocket'], 38: ['lanes', 'pocket', 'well', 'pocket', 'chasm']},
    7: {21: ['ledges', 'pocket', 'chasm', 'pocket'], 38: ['ledges', 'pocket', 'well', 'pocket', 'ledges']},
    8: {22: ['basin', 'pocket', 'stacks', 'pocket'], 38: ['well', 'pocket', 'basin', 'pocket', 'platforms']},
    9: {21: ['furnace', 'pocket', 'blocks', 'pocket'], 37: ['furnace', 'well', 'pocket', 'furnace']},
    10: {21: ['platforms', 'pocket', 'nest', 'pocket'], 36: ['lanes', 'pocket', 'platforms', 'pocket', 'hall']},
    11: {20: ['choir', 'pocket', 'stacks', 'pocket'], 36: ['maze', 'choir', 'pocket', 'choir']},
    12: {21: ['engine', 'pocket', 'platforms'], 37: ['gates', 'pocket', 'choir', 'pocket'], 52: ['furnace', 'pocket', 'engine']},
}


def grid(h, fill='.', edge='@'):
    return [[edge] + [fill] * (W - 2) + [edge] for _ in range(h)]


def rect(g, r0, c0, h, w, ch):
    for r in range(r0, r0 + h):
        for c in range(c0, c0 + w):
            if 0 <= r < len(g) and 0 < c < W - 1:
                g[r][c] = ch


def floor(g):
    return [(r, c) for r, row in enumerate(g) for c, x in enumerate(row) if x == '.']


def reach(g, start, shut='', unit=False):
    """Every tile that can be walked to without cutting a wall."""
    bad = set('@# cd' + shut + ('hHnlC' if unit else ''))
    seen, todo = {start}, deque([start])
    while todo:
        r, c = todo.popleft()
        for n in ((r + 1, c), (r - 1, c), (r, c + 1), (r, c - 1)):
            if 0 <= n[0] < len(g) and 0 <= n[1] < W and n not in seen and g[n[0]][n[1]] not in bad:
                seen.add(n)
                todo.append(n)
    return seen


def scatter(g, rng, cover=0.05, silicon=0, sentries=0, patrols=0, lamp=9, cell=True, record=True, listeners=0):
    """Low blocks, lamps, enemies and things to find. Listeners are the blind ones."""
    h = len(g)
    door = {(r, c) for r in (0, 1, h - 2, h - 1) for c in range(C - 2, C + 3)}
    # Ledges stay clear, or a low block could close a bridge.
    def roomy(r, c):
        return all(0 <= r + y < h and 0 < c + x < W - 1 and g[r + y][c + x] not in SOLID for y in (-1, 0, 1) for x in (-1, 0, 1))
    for r, c in floor(g):
        if (r, c) not in door and roomy(r, c) and rng.random() < cover:
            g[r][c] = 'c'
    for r in range(3, h - 1, lamp):
        for c in range(6 + (r // lamp % 2) * 6, W - 3, 13):
            near = [(abs(y - r) + abs(x - c), y, x) for y, x in floor(g) if abs(y - r) < 4 and abs(x - c) < 5 and (y, x) not in door]
            if near:
                g[min(near)[1]][min(near)[2]] = 'L'
    base = reach(g, (0, C), 'a') & reach(g, (0, C), 'b')
    def spot(test=lambda r, c: True):
        options = [p for p in floor(g) if p in base and p not in door and test(*p)]
        return rng.choice(options) if options else None
    def put(ch, test=lambda r, c: True):
        at = spot(test)
        if not at:
            raise ValueError('no room for ' + ch)
        g[at[0]][at[1]] = ch
        return at
    if record:
        put('i', lambda r, c: abs(c - C) > 9 and r > 4)
    if cell:
        put('g', lambda r, c: abs(c - C) > 14 and r > 3)
    for _ in range(silicon):
        put('s', lambda r, c: 3 < r and (abs(c - C) > 4 or r > 8))
    for _ in range(sentries):
        put('w', lambda r, c: r > 7 and abs(c - C) > 3)
    for _ in range(listeners):
        put('e', lambda r, c: r > 7)
    for a, b in PAIRS[:patrols]:
        first = put(a, lambda r, c: r > 6)
        put(b, lambda r, c: r > 4 and 9 < abs(r - first[0]) + abs(c - first[1]) < 46)


# ---------------------------------------------------------------- districts

def hall(rng):
    """Rows of columns, with pits between them."""
    g = grid(28)
    for r in range(4, 25, 6):
        for c in range(5, W - 5, 8):
            rect(g, r, c, 2, 2, '#')
    for c0 in (9, 41):
        rect(g, 9, c0, 9, 11, ' ')
        rect(g, 13, c0, 1, 11, '.')
    scatter(g, rng, 0.06, 2, 2, 4)
    return g


def maze(rng):
    """Corridors three tiles wide. The walls can be cut."""
    rows, cols = 7, 15
    g = grid(rows * 4 - 1, '#')
    open_ = lambda r, c: rect(g, r * 4, 1 + c * 4, 3, 3, '.')
    def join(a, b):
        r, c = min(a, b)
        rect(g, r * 4 + 3 if a[0] != b[0] else r * 4, 1 + c * 4 if a[0] != b[0] else 4 + c * 4, 1 if a[0] != b[0] else 3, 3 if a[0] != b[0] else 1, '.')
    seen, stack = {(0, 7)}, [(0, 7)]
    while stack:
        r, c = stack[-1]
        ways = [(r + y, c + x) for y, x in ((1, 0), (-1, 0), (0, 1), (0, -1)) if 0 <= r + y < rows and 0 <= c + x < cols and (r + y, c + x) not in seen]
        if not ways:
            stack.pop()
            continue
        n = rng.choice(ways)
        join((r, c), n)
        seen.add(n)
        stack.append(n)
    for r in range(rows):
        for c in range(cols):
            open_(r, c)
            if r + 1 < rows and rng.random() < 0.22:
                join((r, c), (r + 1, c))
            if c + 1 < cols and rng.random() < 0.16:
                join((r, c), (r, c + 1))
    scatter(g, rng, 0.16, 4, 1, 4, 8)
    return g


def chasm(rng):
    """No walls and no ground: long bridges, islands, and a way across that is never straight."""
    h = 32
    g = grid(h, ' ', ' ')
    lines = [8, 19, 30, 41, 52]
    rect(g, 0, 8, 2, 45, '.')
    rect(g, h - 2, 8, 2, 45, '.')
    whole = set(rng.sample([0, 1, 3, 4], 2))
    for i, c in enumerate(lines):
        rect(g, 2, c, h - 4, 1, '.')
        if i not in whole:
            gap = rng.choice((5, 12, 19, 26))
            rect(g, gap, c, 3, 1, ' ')
    for r in (9, 16, 23):
        for i in range(4):
            if rng.random() < 0.8:
                rect(g, r, lines[i], 1, 12, '.')
        for c in lines:
            if rng.random() < 0.75:
                rect(g, r - 1 - (c % 2), c - 2, 3 + (c % 2), 5, '.')
    scatter(g, rng, 0.12, 1, 2, 3, 7)
    return g


def stacks(rng):
    """Shelving that nobody has read in an age."""
    g = grid(27)
    for r in range(3, 25, 3):
        c = rng.randint(2, 5)
        while c < W - 4:
            n = rng.randint(5, 10)
            rect(g, r, c, 1, min(n, W - 3 - c), '#')
            c += n + 2
    scatter(g, rng, 0.05, 5, 1, 4, 6)
    return g


def well(rng):
    """One enormous shaft. A ledge runs around it and four spans meet in the middle."""
    h, mid = 37, 18
    g = grid(h, '#')
    for r in range(h):
        for c in range(1, W - 1):
            d = ((r - mid) ** 2 + (c - C) ** 2) ** 0.5
            if d < 14.2:
                g[r][c] = ' '
            elif d < 18.5:
                g[r][c] = '.'
            if d < 3.4 or (d < 15 and (r == mid or c == C) and not (c == C and r < mid)):
                g[r][c] = '.'
    for side in (4, W - 11):                       # rooms cut into the rock beside the ledge
        for r in (3, 15, 27):
            rect(g, r, side, 6, 7, '.')
        rect(g, 3, side + 3, 30, 1, '.')
        rect(g, mid, min(side + 3, C - 18) if side < C else C + 17, 1, 11, '.')
    scatter(g, rng, 0.07, 3, 2, 4, 9, record=False)
    g[mid][C] = 'L'
    g[mid + 1][C + 1] = 'i'
    return g


def gates(rng):
    """Chambers divided by walls that shift."""
    g = grid(27)
    for r in (6, 13, 20):
        rect(g, r, 1, 1, W - 2, '#')
        doors = rng.sample(range(5, W - 5, 6), 6)
        for i, c in enumerate(doors):
            g[r][c] = 'ab'[i % 2]
    for r in (2, 9, 16, 23):
        for c in range(9, W - 6, 10):
            if abs(c - C) > 3:
                rect(g, r, c, 3, 1, '#')
    g[1][C + 5] = 'T'
    scatter(g, rng, 0.06, 2, 1, 4, 7)
    return g


def nest(rng):
    """Small cells. Something sleeps in most of them."""
    g = grid(26)
    rooms = [(r, c) for r in (2, 10, 18) for c in range(3, W - 8, 8) if not (abs(c + 3 - C) < 4 and r == 10)]
    for r, c in rooms:
        rect(g, r, c, 6, 7, '#')
        rect(g, r + 1, c + 1, 4, 5, '.')
        y, x = rng.choice(((r, c + 3), (r + 5, c + 3)))
        g[y][x] = '.'
        if rng.random() < 0.4:
            g[r + 2][c + rng.choice((0, 6))] = '.'
    scatter(g, rng, 0.05, 8, 1, 3, 8)
    return g


def lanes(rng):
    """Long parallel walls, and eyes at the far end."""
    g = grid(31)
    for i, c in enumerate(range(6, W - 4, 6)):
        rect(g, 2, c, 27, 1, '#')
        for r in rng.sample(range(4 + i % 2 * 3, 27, 6), 2):
            rect(g, r, c, 2, 1, '.')
    rect(g, 0, C - 1, 4, 3, '.')
    scatter(g, rng, 0.1, 2, 3, 4, 8)
    return g


def blocks(rng):
    """Streets between dead buildings. Some can be entered."""
    g = grid(31)
    for r in range(2, 28, 9):
        for c in range(3, W - 9, 11):
            h, w = rng.randint(5, 7), rng.randint(6, 8)
            rect(g, r, c, h, w, '#')
            if rng.random() < 0.6:
                rect(g, r + 1, c + 1, h - 2, w - 2, '.')
                g[r + rng.choice((0, h - 1))][c + w // 2] = '.'
                if rng.random() < 0.5:
                    g[r + h // 2][c + rng.choice((0, w - 1))] = '.'
    scatter(g, rng, 0.05, 4, 2, 4, 8)
    return g


def ledges(rng):
    """The outside of the City: decks in open air, thin bridges, and blocks that stop the wind."""
    h = 34
    g = grid(h, ' ', ' ')
    rect(g, 0, 8, 2, 45, '.')
    rect(g, h - 2, 8, 2, 45, '.')
    decks = [0, 7, 15, 23, h - 2]
    for r in decks[1:4]:
        rect(g, r, 5, 4, 51, '.')
        for c in rng.sample(range(10, 48, 6), 2):
            rect(g, r, c, 4, 4, ' ')
        for c in rng.sample(range(7, 54, 3), 6):
            rect(g, r + 1, c, 2, 1, '#')            # shelter
    for top, low in zip(decks, decks[1:]):
        for c in rng.sample(range(9, 52, 7), 4):
            rect(g, top, c, low - top + 1, 1, '.')
            if low - top > 5 and rng.random() < 0.7:
                g[(top + low) // 2 + 1][c + rng.choice((-1, 1))] = '#'
    scatter(g, rng, 0.05, 0, 2, 3, 7)
    return g


def basin(rng):
    """Settling tanks. Broad, low and full of water when the tide is in."""
    g = grid(30)
    for r in range(3, 26, 8):
        for c in range(4, W - 9, 11):
            if abs(c + 3 - C) > 4:
                kind = rng.random()
                rect(g, r, c, 5, 7, '#')
                rect(g, r + 1, c + 1, 3, 5, ' ' if kind < 0.45 else '.')
                if kind >= 0.45:
                    g[r + rng.choice((0, 4))][c + 3] = '.'
    scatter(g, rng, 0.09, 4, 2, 4, 8)
    return g


def furnace(rng):
    """Machines in rows. The floor between them breathes fire on a rhythm."""
    g = grid(31)
    for r in (3, 11, 19):
        for c in range(4, W - 9, 9):
            if abs(c + 2 - C) > 3:
                rect(g, r, c, rng.randint(4, 6), rng.randint(5, 7), '#')
    for r in (9, 17, 26):
        rect(g, r, 1, 1, W - 2, 'v')                # a whole row: it must be timed
        for c in rng.sample(range(3, W - 3), 5):
            g[r][c] = '#'
    for r, c in rng.sample([p for p in floor(g) if p[0] > 3], 34):
        g[r][c] = 'v'
    scatter(g, rng, 0.05, 2, 1, 4, 8)
    return g


def platforms(rng):
    """Where something used to stop for passengers. Trenches with no floor, crossed by a few footbridges."""
    g = grid(30)
    for c in (8, 19, 39, 50):
        rect(g, 3, c, 24, 3, ' ')
        for r in rng.sample(range(5, 26, 4), 3):
            rect(g, r, c, 1, 3, '.')
    for c in (14, 26, 34, 46):
        for r in range(4, 26, 5):
            rect(g, r, c, 2, 1, '#')
    scatter(g, rng, 0.08, 1, 3, 4, 6)
    return g


def choir(rng):
    """Rings of wall around an empty middle, built to carry sound."""
    h, mid = 35, 17
    g = grid(h)
    for ring in (6, 10.5, 15):
        gaps = [rng.random() * 6.283 for _ in range(4)]
        for r in range(1, h - 1):
            for c in range(1, W - 1):
                y, x = r - mid, (c - C) * 0.6
                d, a = (y * y + x * x) ** 0.5, __import__('math').atan2(y, x) % 6.283
                if abs(d - ring) < 0.5 and all(min(abs(a - k), 6.283 - abs(a - k)) * ring > 1.7 for k in gaps):
                    g[r][c] = '#'
    scatter(g, rng, 0.05, 0, 0, 0, 8, listeners=6)
    return g


def engine(rng):
    """One wheel of the machine that gives the orders. A drum, a ring of nothing, and spokes across it."""
    h, mid = 37, 18
    g = grid(h)
    turn = rng.random()
    for r in range(1, h - 1):
        for c in range(1, W - 1):
            y, x = r - mid, (c - C) * 0.75
            d, a = (y * y + x * x) ** 0.5, __import__('math').atan2(y, x) + turn
            if 6.5 < d < 11.5 and abs((a * 6 / 6.283) % 1 - 0.5) * 6.283 / 6 * d < d * 0.523 - 1.0:
                g[r][c] = ' '
            elif 14 < d < 16.5 and (a * 14 / 6.283) % 1 < 0.45:
                g[r][c] = '#'
            elif d < 2.5:
                g[r][c] = '#'
    scatter(g, rng, 0.06, 0, 3, 4, 8, listeners=2)
    spots = [(r, c) for r, c in floor(g) if (r, c) in reach(g, (0, C)) and abs(c - C) > 15 and 6 < r < h - 5]
    r, c = rng.choice(spots)
    g[r][c] = 'k'
    return g


def pocket(rng):
    """A human pocket in the middle. Enemies go around it."""
    g = grid(9)
    rect(g, 1, C - 9, 7, 19, '@')
    rect(g, 2, C - 8, 5, 17, 'h')
    for r in (1, 7):
        g[r][C] = '.'
    g[4][C] = 'H'
    g[3][C - 5] = g[5][C + 5] = 'l'
    g[3 + rng.choice((0, 2))][C + rng.choice((3, 7))] = 'n'
    scatter(g, rng, 0.08, 0, 0, 0, 6, False, False)
    return g


def wall_row():
    row = ['@'] * W
    row[C - 1:C + 2] = '...'
    return row


def good(g):
    """The way through is open, whichever walls are shut, and enemies can walk it too."""
    h = len(g)
    for shut in 'ab':
        seen, units = reach(g, (0, C), shut), reach(g, (0, C), shut, True)
        if (h - 1, C) not in seen or (h - 1, C) not in units:
            return False
        for r, row in enumerate(g):
            for c, x in enumerate(row):
                if (x in 'igHnk' and (r, c) not in seen) or (x in '12345678swe' and (r, c) not in units):
                    return False
    return True


def district(name, seed):
    for attempt in range(400):
        rng = random.Random(f'{seed}-{attempt}')
        try:
            g = globals()[name](rng)
        except ValueError:
            continue
        if good(g):
            return g
    raise SystemExit(f'{name}: no layout works')


# ---------------------------------------------------------------- the hand-drawn sections

def widen(rows, act):
    """Puts a hand-drawn act in the middle of the wide City and cuts side rooms into the rock beside it."""
    g = [list((('@' if '@' in r else ' ') * PAD) + r + (('@' if '@' in r else ' ') * PAD)) for r in rows]
    passable = lambda r: sum(x not in '@# abd' for x in rows[r])
    barrier = [('@' not in r) or passable(i) <= 1 or bool(set('abdhHE') & set(r)) or '@###@' in r for i, r in enumerate(rows)]
    r = 0
    while r < len(rows):
        if barrier[r]:
            r += 1
            continue
        first = r
        while r < len(rows) and not barrier[r]:
            r += 1
        n = r - first
        if n < 5 or (act == 1 and first < 27):      # the first steps stay simple
            continue
        for side in (0, 1):
            col = 1 if side == 0 else CORE - 2
            doors = [y for y in range(first, r) if rows[y][col] == '.' and rows[y][0 if side == 0 else CORE - 1] == '@']
            if not doors:
                continue
            rng = random.Random(f'wing-{act}-{first}-{side}')
            left = 2 if side == 0 else PAD + CORE + 1
            width = PAD - 3
            for y in range(first, r):
                for x in range(left, left + width):
                    g[y][x] = '.'
            for y in range(first + 2, r - 1, 4):
                for x in range(left + 3, left + width - 2, 5):
                    g[y][x] = '#'
                    if rng.random() < 0.6:
                        g[y][x + 1] = '#'
            for y in {doors[0], doors[-1]}:
                for x in ((PAD - 1, PAD) if side == 0 else (PAD + CORE - 1, PAD + CORE)):
                    g[y][x] = '.'
            inside = [(y, x) for y in range(first, r) for x in range(left, left + width) if g[y][x] == '.' and y not in (doors[0], doors[-1])]
            rng.shuffle(inside)
            quiet = act == 2 and first < 14         # a cutscene looks for the first sleeper here
            for ch in 'Lg' + ('' if quiet else 'ss') + 'cccc' + ('w' if n > 8 else ''):
                if inside:
                    y, x = inside.pop()
                    g[y][x] = ch
    return g


def hollow(g):
    """Rock that nobody can touch becomes empty air, so walls stand free and the City shows behind them."""
    deep = lambda r, c: all(g[y][x] == '@' for y in range(max(0, r - 2), min(len(g), r + 3)) for x in range(max(0, c - 2), min(W, c + 3)))
    cut = [(r, c) for r in range(len(g)) for c in range(W) if g[r][c] == '@' and deep(r, c)]
    for r, c in cut:
        g[r][c] = ' '
    return g


# The endless descent joins these at random. Start and End hold the first and last room of a floor.
# Hunt is a short hall. Crossing its middle lets the hunter out, back at the start.
DEEP = ['hall', 'maze', 'chasm', 'stacks', 'well', 'gates', 'nest', 'lanes', 'blocks', 'ledges', 'basin', 'furnace', 'platforms', 'choir']


def room(mark, h):
    g = grid(h)
    for r in range(h - 1):
        g[r] = ['@'] * W
        if r:
            g[r][C - 7:C + 8] = '.' * 15
    g[0][C] = '.' if mark == 'E' else '@'
    if mark in 'SE':
        g[h // 2][C] = mark
    g[h // 2][C - 4] = 'L'
    if mark == 'S':
        g[h - 2][C - 7:C + 8] = 'T' * 15
        g[2][C] = 'X'
    if mark == 'R':
        g[0] = ['@'] * W
        g[0][C - 1:C + 2] = '...'
        g[h // 2][C - 7:C + 8] = 'R' * 15
    g[h - 1] = ['@'] * W if mark == 'E' else wall_row()
    return g


def deep_parts():
    """Every part is checked by itself, and all of them join at the door in the middle."""
    parts = {'Start': [room('S', 8)], 'End': [room('E', 9)], 'Hunt': [room('R', 5)], 'Shelter': [], 'Part': []}
    parts['Shelter'] = [district('pocket', f'deep-{k}') + [wall_row()] for k in range(4)]
    parts['Part'] = [district(name, f'deep-{name}-{k}') + [wall_row()] for name in DEEP for k in range(2)]
    out = []
    for kind, group in parts.items():
        for k, g in enumerate(group):
            g = [['.' if x == 'i' else x for x in r] for r in g]
            # The neighbours are not known yet, so the rock next to them stays.
            g = hollow([['.'] * W] + g + [['.'] * W])[1:-1]
            out += [f'\tstatic const TCHAR* const Deep{kind}{k}[] =', '\t{'] + ['\t\tTEXT("' + ''.join(r) + '"),' for r in g] + ['\t};', '']
    out += ['\t/** Pieces of a floor in the endless descent. */', '\tstruct FStretch { const TCHAR* const* Lines; int32 Height; };']
    for kind, group in parts.items():
        out += [f'\tstatic const FStretch Deep{kind}s[] =', '\t{'] + [f'\t\t{{ Deep{kind}{k}, UE_ARRAY_COUNT(Deep{kind}{k}) }},' for k in range(len(group))] + ['\t};']
    print('endless descent', len(parts['Part']), 'stretches,', len(parts['Shelter']), 'shelters')
    return out + ['']


def main():
    text = open(os.path.join(HERE, 'core_maps.txt'), encoding='utf-8').read()
    cores = {int(n): body.strip('\n').split('\n') for n, body in re.findall(r'^== (\d+)\n(.*?)(?=^== |\Z)', text, re.S | re.M)}
    out = ['// Made by Tools/grow_city.py from Tools/core_maps.txt. CityActs.h explains the letters.',
           '// It can be edited by hand, but running the tool again overwrites it.', '#pragma once', '#include "CoreMinimal.h"', '',
           'namespace CityActs', '{', f'\tstatic constexpr int32 Width = {W};', '']
    for act, rows in cores.items():
        assert all(len(r) == CORE for r in rows), f'act {act}: a line is not {CORE} characters'
        wide, done = widen(rows, act), []
        for i, row in enumerate(wide):
            done.append(row)
            for k, name in enumerate(PLAN[act].get(i, [])):
                g = district(name, f'{act}-{i}-{k}')
                if act == 1:                        # the first act has half as many patrols and no sentries before its first long rest
                    g = [['.' if x in '5678' or (x == 'w' and k < 2 and i < 50) else x for x in r] for r in g]
                done += g + [wall_row()]
        out += [f'\tstatic const TCHAR* const Map{act}[] =', '\t{'] + ['\t\tTEXT("' + ''.join(r) + '"),' for r in hollow(done)] + ['\t};', '']
        print('act', act, len(done), 'rows,', len(done) * 4, 'm long')
    out += deep_parts()
    with open(os.path.join(HERE, '..', 'Source', 'Blame', 'CityMaps.h'), 'w', encoding='utf-8') as f:
        f.write('\n'.join(out) + '}\n')


if __name__ == '__main__':
    main()
