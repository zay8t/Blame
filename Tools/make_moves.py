"""Turns motion-capture clips into the game's animation: Source/Blame/CityMoves.h, Web/moves.js and SourceArt/Moves/moves.json (for Blender).

The clips are from the CMU Graphics Lab Motion Capture Database (mocap.cs.cmu.edu), free for any use, in Bruce Hahne's BVH conversion:
https://github.com/una-dinosauria/cmu-mocap. The data was obtained from mocap.cs.cmu.edu, created with funding from NSF EIA-0196217.
Usage: python Tools/make_moves.py [folder to keep the .bvh files in]
"""
import json, os, re, sys, urllib.request
import numpy as np

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
SOURCE = 'https://raw.githubusercontent.com/una-dinosauria/cmu-mocap/master/data/%03d/%s.bvh'
# The game's joints, their parent, and where they sit on it in cm: x forward, y right, z up. Same as CityLook.cpp and Web/city.js.
JOINTS = [('pelvis', None, (0, 0, 93)), ('spine', 0, (0, 0, 6)), ('head', 1, (2, 0, 56))]
for s, S in ((-1, 'L'), (1, 'R')):
    b = len(JOINTS); JOINTS += [('upperarm' + S, 1, (0, s * 21, 44)), ('forearm' + S, b, (0, 0, -28)), ('hand' + S, b + 1, (0, 0, -26)), ('thigh' + S, 0, (0, s * 9, 0)), ('shin' + S, b + 3, (0, 0, -44)), ('foot' + S, b + 4, (0, 0, -41))]
FROM = {'pelvis': 'Hips', 'spine': 'Spine1', 'head': 'Head', 'upperarm': 'Arm', 'forearm': 'ForeArm', 'hand': 'Hand', 'thigh': 'UpLeg', 'shin': 'Leg', 'foot': 'Foot'}
N = len(JOINTS); SOLE = 8
# name: (clip, kind, seconds from, seconds to). A cycle finds its own best single stride inside that time. A half is one step, mirrored to make the other. A hold is the quietest stretch of that length, made to loop. An act plays once.
MOVES = {
    'Idle': ('137_28', 'hold', 0, 5), 'Walk': ('136_21', 'cycle', 0, 99), 'Run': ('104_37', 'half', 0, 99), 'Sneak': ('136_09', 'cycle', 0, 99), 'Stalk': ('104_41', 'cycle', 1, 99),
    'Sit': ('82_05', 'hold', 0, 5), 'Scared': ('79_73', 'hold', 0, 3), 'Fall': ('90_18', 'act', .55, 2.3), 'GetUp': ('140_08', 'act', 1.6, 6.4), 'Look': ('139_01', 'act', 1.2, 5), 'Throw': ('124_07', 'act', 2.7, 4.4),
}
RATE = 15        # frames a second kept for holds and acts
STEPS = 24       # frames kept for one stride

def euler(a, axis):
    c, s = np.cos(a), np.sin(a); m = np.zeros((*a.shape, 3, 3)); i, j, k = {'X': (0, 1, 2), 'Y': (1, 2, 0), 'Z': (2, 0, 1)}[axis]
    m[..., i, i] = 1; m[..., j, j] = m[..., k, k] = c; m[..., k, j] = s; m[..., j, k] = -s; return m

def read(clip, folder):
    path = os.path.join(folder, clip + '.bvh')
    if not os.path.exists(path): urllib.request.urlretrieve(SOURCE % (int(clip.split('_')[0]), clip), path)
    head, motion = open(path).read().split('MOTION'); names, parent, offset, channels, stack = [], [], [], [], []
    for line in head.split('\n'):
        w = line.split()
        if not w: continue
        if w[0] in ('ROOT', 'JOINT'): parent.append(stack[-1] if stack else -1); names.append(w[1]); offset.append(None); channels.append([]); here = len(names) - 1
        elif w[0] == 'End': here = -1
        elif w[0] == '{': stack.append(here)
        elif w[0] == '}': stack.pop()
        elif w[0] == 'OFFSET' and here >= 0: offset[here] = [float(x) for x in w[1:]]
        elif w[0] == 'CHANNELS': channels[here] = w[2:]
    lines = motion.strip().split('\n'); step = float(lines[1].split()[-1]); data = np.array([[float(x) for x in l.split()] for l in lines[2:] if l.strip()]); T = len(data)
    G = np.zeros((T, len(names), 3, 3)); P = np.zeros((T, len(names), 3)); c = 0
    for j, n in enumerate(names):
        R = np.broadcast_to(np.eye(3), (T, 3, 3)); t = np.broadcast_to(np.array(offset[j], float), (T, 3)).copy()
        for ch in channels[j]:
            v = data[:, c]; c += 1
            if ch.endswith('position'): t[:, 'XYZ'.index(ch[0])] = v
            else: R = R @ euler(np.radians(v), ch[0])
        if parent[j] < 0: G[:, j], P[:, j] = R, t
        else: G[:, j] = G[:, parent[j]] @ R; P[:, j] = P[:, parent[j]] + (G[:, parent[j]] @ t[..., None])[..., 0]
    M = np.array([[0, 0, 1], [-1, 0, 0], [0, 1, 0]], float)          # their axes to the game's
    return names, M @ G @ M.T, P @ M.T, step

def smallest(a, b):
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b); v = np.cross(a, b); c = a @ b; K = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]]); return np.eye(3) + K + K @ K / (1 + c)

def retarget(clip, folder):
    """World rotation of every game joint per frame, and the height and travel of the hips in cm."""
    names, G, P, step = read(clip, folder); at = names.index; delta = G @ np.swapaxes(G[:1], -1, -2); out = np.zeros((len(G), N, 3, 3))
    for j, (name, _, _) in enumerate(JOINTS):
        side = {'L': 'Left', 'R': 'Right'}.get(name[-1]) if name[-1] in 'LR' else None; kind = name[:-1] if side else name; b = at((side or '') + FROM[kind]); A = np.eye(3)
        if side:
            child = {'upperarm': 'ForeArm', 'forearm': 'Hand', 'hand': 'Hand', 'thigh': 'Leg', 'shin': 'Foot'}.get(kind)
            if kind in ('upperarm', 'forearm', 'hand'):
                # In the T-pose the arms point sideways with the palms down. The game's rest pose has them hanging.
                s = -1 if side == 'Left' else 1; A = np.array([[1, 0, 0], [0, 0, -s], [0, s, 0]], float)
            if child and kind != 'hand':
                d = P[0, at(side + child)] - P[0, b]; A = smallest(A @ np.array([0, 0, -1.]), d) @ A
        out[:, j] = delta[:, b] @ A
    legs = np.linalg.norm(P[0, at('LeftUpLeg')] - P[0, at('LeftLeg')]) + np.linalg.norm(P[0, at('LeftLeg')] - P[0, at('LeftFoot')]); k = 85 / legs; hips = P[:, at('Hips')] * k
    return out[1:], hips[1:], step

def pose(G, base=(0, 0, 0)):
    """Joint positions for world rotations G (frames, joints, 3, 3)."""
    P = np.zeros((len(G), N, 3)); P[:, 0] = base
    for j, (_, p, off) in enumerate(JOINTS):
        if p is not None: P[:, j] = P[:, p] + (G[:, p] @ np.array(off, float)[..., None])[..., 0]
    return P

def lowest(G):
    """How far below the hips the lowest sole is."""
    P = pose(G); low = []
    for S in 'LR':
        f = [n for n, _, _ in JOINTS].index('foot' + S)
        for x in (-6, 14): low.append((P[:, f] + (G[:, f] @ np.array([x, 0, -SOLE], float)[..., None])[..., 0])[:, 2])
    return np.min(low, 0)

def quat(R):
    m = R.reshape(-1, 3, 3); q = np.zeros((len(m), 4)); t = np.trace(m, axis1=1, axis2=2); c = np.stack([m[:, 0, 0], m[:, 1, 1], m[:, 2, 2], t], 1).argmax(1)
    for n, (r, k) in enumerate(zip(m, c)):
        if k == 3: q[n] = [r[2, 1] - r[1, 2], r[0, 2] - r[2, 0], r[1, 0] - r[0, 1], 1 + t[n]]
        else: a, b, d = k, (k + 1) % 3, (k + 2) % 3; v = np.zeros(4); v[a] = 1 + r[a, a] - r[b, b] - r[d, d]; v[b] = r[b, a] + r[a, b]; v[d] = r[d, a] + r[a, d]; v[3] = r[d, b] - r[b, d]; q[n] = v
    return (q / np.linalg.norm(q, axis=1, keepdims=True)).reshape(*R.shape[:-2], 4)
def matrix(q):
    x, y, z, w = np.moveaxis(q / np.linalg.norm(q, axis=-1, keepdims=True), -1, 0)
    return np.stack([np.stack([1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], -1), np.stack([2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], -1), np.stack([2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)], -1)], -2)

def smooth(q):
    q = q.copy()
    for t in range(1, len(q)): q[t] = np.where((q[t] * q[t - 1]).sum(-1, keepdims=True) < 0, -q[t], q[t])
    return q
def sample(v, t):
    i = np.clip(np.floor(t).astype(int), 0, len(v) - 2); f = (t - i).reshape(-1, *[1] * (v.ndim - 1)); return v[i] * (1 - f) + v[i + 1] * f
def close(v, last):
    """Spreads the difference between the end and the start over a loop, so it does not jump. v has one more frame than is kept."""
    n = len(v) - 1; f = (np.arange(n) / n).reshape(-1, *[1] * (v.ndim - 1)); return v[:n] + (v[0] - last) * f

def make(name, folder):
    clip, kind, a, b = MOVES[name]; G, hips, step = retarget(clip, folder); 
    if kind == 'hold':
        n = int(b / step); stir = np.abs(np.diff(G[:, [0, 3, 6, 9, 10, 12, 13] if name != 'Sit' else [0, 1, 2]], axis=0)).sum((1, 2, 3)); total = np.cumsum(stir); quiet = total[n:] - total[:-n]; a = int(np.argmin(quiet)) * step; b = a + b
    a, b = int(a / step), min(int(b / step), len(G) - 1); G, hips = G[a:b], hips[a:b]
    yaw = np.unwrap(np.arctan2(G[:, 0, 1, 0], G[:, 0, 0, 0])); stride = 0.0; w = max(1, int(.5 / step))
    if kind in ('cycle', 'half'):
        # The way they are going, smoothed over a stride, becomes straight ahead.
        way = hips[w:] - hips[:-w]; speed = np.linalg.norm(way[:, :2], axis=1) / (w * step); steady = np.median(speed[speed > .5 * speed.max()]); m = len(way); head = np.unwrap(np.arctan2(way[:, 1], way[:, 0])); names = [n for n, _, _ in JOINTS]
        P = pose(G[:m]); d = np.stack([np.cos(head), np.sin(head)], 1); foot = ((P[:, names.index('footL'), :2] - P[:, names.index('footR'), :2]) * d).sum(1); k = max(1, int(.06 / step)); foot = np.convolve(foot, np.ones(2 * k + 1) / (2 * k + 1), 'same')
        cross = [i for i in range(1, m) if foot[i - 1] < 0 <= foot[i]]; best = None                        # the left foot passes the right: phase 0
        for i, j in zip(cross, cross[1:]):
            if not .35 / step < j - i < 2.4 / step: continue
            off = np.abs(G[i] @ np.swapaxes(G[j], -1, -2) - np.eye(3)).sum() + abs(speed[i:j].mean() - steady) / steady * 12 + abs(head[j] - head[i]) * 12
            if best is None or off < best[0]: best = (off, i, j)
        if kind == 'half':
            down = [i for i in range(1, m) if foot[i - 1] >= 0 > foot[i]]; steps = [(np.abs(G[i][0] - np.diag([1, -1, 1.]) @ G[j][0] @ np.diag([1, -1, 1.])).sum(), i, j) for i in cross for j in down if .12 / step < j - i < .8 / step]
            if steps:
                best = min(steps); _, i, j = best; F = np.diag([1, -1, 1.]); swap = [names.index(n[:-1] + {'L': 'R', 'R': 'L'}[n[-1]]) if n[-1] in 'LR' else k2 for k2, n in enumerate(names)]; turn = -(head[i:j].mean())
                near = euler(np.full(j - i, turn), 'Z')[:, None] @ G[i:j]; G = np.concatenate([near, F @ near[:, swap] @ F]); G = np.concatenate([G, G[:1]]); way1 = hips[j] - hips[i]; h0 = hips[i:j, 2]; hips = np.zeros((len(G), 3)); hips[:, 2] = [*h0, *h0, h0[0]]; hips[:, 0] = np.linspace(0, 2 * np.linalg.norm(way1[:2]), len(G)); head = np.zeros(len(G)); best = (0, 0, len(G) - 1)
        if best is None: raise SystemExit(f'{name}: no stride found in {clip} ({len(cross)} crossings)')
        _, i, j = best; stride = float(np.linalg.norm(hips[j, :2] - hips[i, :2])); turn = -(head[i] + (head[j] - head[i]) * np.arange(j - i + 1) / (j - i)); G = euler(turn, 'Z')[:, None] @ G[i:j + 1]; t = np.linspace(0, j - i, STEPS + 1)
        q = smooth(quat(G)); q = sample(q, t); last = q[-1] * np.sign((q[-1] * q[0]).sum(-1, keepdims=True)); q = close(q, last); length = (j - i) * step
    else:
        turn = -np.median(yaw) if kind != 'act' else -yaw[-1 if name == 'GetUp' else 0]; G = euler(np.full(len(G), turn), 'Z')[:, None] @ G
        n = int(len(G) * step * RATE); q = smooth(quat(G)); q = sample(q, np.linspace(0, len(G) - 1, n)); length = n / RATE
        if kind == 'hold':      # fade the end into the start
            f = min(n // 3, 20); tail = q[-f:]; tail = tail * np.sign((tail * q[:f]).sum(-1, keepdims=True)); x = (np.arange(f) / f).reshape(-1, 1, 1); q[:f] = tail * (1 - x) + q[:f] * x; q = q[:-f]; length = len(q) / RATE
    q = q / np.linalg.norm(q, axis=-1, keepdims=True); G = matrix(q); low = lowest(G); height = -low
    if name == 'Run':               # both feet leave the ground, so follow the hips of the runner
        h = sample(hips[i:j + 1, 2], np.linspace(0, j - i, STEPS + 1)[:-1]); height = np.maximum(height, h - (h + low).min())
    if kind == 'act':               # lying down, the back is lowest, not the feet
        P = pose(G); height = np.maximum(height, 13 - np.minimum(P[:, 1, 2], np.minimum(P[:, 2, 2] - 2, 0)))
    local = G.copy()
    for jn, (_, p, _) in enumerate(JOINTS):
        if p is not None: local[:, jn] = np.swapaxes(G[:, p], -1, -2) @ G[:, jn]
    q = smooth(quat(local)); q[..., :] *= np.where(q[:1, :, 3:] < 0, -1, 1)
    return dict(name=name, loop=kind != 'act', seconds=round(length, 4), stride=round(stride, 1), height=[round(float(h), 1) for h in height], q=np.round(q * 10000).astype(int), G=G)

def crouch(sneak):
    """Sneaking, stopped at the moment when both feet are on the floor."""
    G = sneak['G']; P = pose(G); feet = [n for n, _, _ in JOINTS].index; gap = np.abs(P[:, feet('footL'), 2] - P[:, feet('footR'), 2]); i = int(np.argmin(gap)); return dict(sneak, name='Crouch', seconds=2.0, stride=0.0, height=[sneak['height'][i]] * 2, q=np.repeat(sneak['q'][i:i + 1], 2, 0), G=np.repeat(G[i:i + 1], 2, 0))

def main():
    folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'SourceArt', 'Moves', 'bvh'); os.makedirs(folder, exist_ok=True); os.makedirs(os.path.join(ROOT, 'SourceArt', 'Moves'), exist_ok=True); done = [make(n, folder) for n in MOVES]; done.append(crouch(next(m for m in done if m['name'] == 'Sneak')))
    names = [n for n, _, _ in JOINTS]
    with open(os.path.join(ROOT, 'Source', 'Blame', 'CityMoves.h'), 'w') as f:
        f.write('// Made by Tools/make_moves.py from motion capture (CMU Graphics Lab, mocap.cs.cmu.edu). Edit that, not this file.\n#pragma once\n#include "CoreMinimal.h"\n\nnamespace CityMoves\n{\n')
        f.write('\t/** Order of the joints in every frame. */\n\tenum EJoint : int32 { ' + ', '.join(n[0].upper() + n[1:] for n in names) + ', JointCount };\n\tenum class EMove : uint8 { ' + ', '.join(m['name'] for m in done) + ', Count };\n\n')
        f.write('\t/** Turns are quaternions times 10000: x, y, z, w for each joint of each frame. Height is the hips above the floor. Stride is the distance one loop of a walk covers. */\n\tstruct FMove { int32 Frames; bool bLoop; float Seconds; float Stride; const float* Height; const int16* Turns; };\n\n')
        for m in done:
            f.write(f'\tstatic const float Height{m["name"]}[] = {{ ' + ', '.join(f'{h:.1f}f' for h in m['height']) + ' };\n' + f'\tstatic const int16 Turns{m["name"]}[] =\n\t{{\n' + '\n'.join('\t\t' + ', '.join(str(v) for v in frame.reshape(-1)) + ',' for frame in m['q']) + '\n\t};\n')
        f.write('\n\tstatic const FMove Moves[] =\n\t{\n' + '\n'.join(f'\t\t{{ {len(m["q"])}, {"true" if m["loop"] else "false"}, {m["seconds"]:.4f}f, {m["stride"]:.1f}f, Height{m["name"]}, Turns{m["name"]} }},' for m in done) + '\n\t};\n}\n')
    out = {m['name']: dict(loop=m['loop'], seconds=m['seconds'], stride=m['stride'], height=m['height'], q=m['q'].reshape(-1).tolist()) for m in done}
    text = json.dumps(out, separators=(',', ':'))
    open(os.path.join(ROOT, 'Web', 'moves.js'), 'w').write('// Made by Tools/make_moves.py from motion capture (CMU Graphics Lab, mocap.cs.cmu.edu). Edit that, not this file.\nconst MOVES = ' + text + ';\n')
    open(os.path.join(ROOT, 'SourceArt', 'Moves', 'moves.json'), 'w').write(text)
    for m in done: print(f'{m["name"]:8} {len(m["q"]):4} frames {m["seconds"]:6.2f} s  stride {m["stride"]:6.1f} cm  hips {min(m["height"]):.0f} to {max(m["height"]):.0f}')
    return done

if __name__ == '__main__': main()
