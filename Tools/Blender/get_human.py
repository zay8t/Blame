"""Makes Tools/Blender/human.npz: the real human bodies that the characters are modelled on.

The mesh, shapes and bone weights come from MakeHuman (makehumancommunity.org), whose assets are CC0, so free for any use.
You only need this to change the bodies:  git clone https://github.com/makehumancommunity/makehuman  then  python get_human.py makehuman
"""
import json, os, sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
FACE = {'head/head-fat-decr': .55, 'head/head-rectangular': .3, 'cheek/l-cheek-bones-incr': .7, 'cheek/r-cheek-bones-incr': .7, 'cheek/l-cheek-inner-decr': .6, 'cheek/r-cheek-inner-decr': .6,
        'chin/chin-width-decr': .2, 'chin/chin-prominent-incr': .3, 'eyes/l-eye-height2-decr': .45, 'eyes/r-eye-height2-decr': .45, 'eyes/l-eye-bag-incr': .45, 'eyes/r-eye-bag-incr': .45}
BODIES = {
    'man': {**FACE, 'macrodetails/caucasian-male-young': .5, 'macrodetails/asian-male-young': .5, 'macrodetails/universal-male-young-averagemuscle-minweight': .5, 'macrodetails/universal-male-young-averagemuscle-averageweight': .5},
    'woman': {**{k: v * .5 for k, v in FACE.items()}, 'macrodetails/asian-female-young': .5, 'macrodetails/african-female-young': .5, 'macrodetails/universal-female-young-averagemuscle-minweight': .4, 'macrodetails/universal-female-young-averagemuscle-averageweight': .6},
    'old': {'head/head-fat-decr': .7, 'cheek/l-cheek-inner-decr': .8, 'cheek/r-cheek-inner-decr': .8, 'macrodetails/african-male-old': .5, 'macrodetails/caucasian-male-old': .5, 'macrodetails/universal-male-old-averagemuscle-minweight': 1},
    'child': {'macrodetails/asian-female-child': .5, 'macrodetails/caucasian-female-child': .5, 'macrodetails/universal-female-child-averagemuscle-averageweight': 1},
}

def main(source):
    data = os.path.join(source, 'makehuman', 'data')
    points, faces, group, keep = [], [], '', ('body', 'helper-l-eye', 'helper-r-eye')
    for line in open(os.path.join(data, '3dobjs', 'base.obj')):
        w = line.split()
        if not w: continue
        if w[0] == 'v': points.append([float(x) for x in w[1:4]])
        elif w[0] == 'g': group = w[1]
        elif w[0] == 'f' and group in keep: faces.append(([int(x.split('/')[0]) - 1 for x in w[1:5]], keep.index(group)))
    points = np.array(points)
    out = {'faces': np.array([f + [f[2]] * (4 - len(f)) for f, _ in faces], np.uint16), 'eye': np.array([g > 0 for _, g in faces])}
    for name, mix in BODIES.items():
        p = points.copy()
        for target, amount in mix.items():
            for line in open(os.path.join(data, 'targets', target + '.target')):
                w = line.split()
                if len(w) == 4 and w[0][0] != '#': p[int(w[0])] += amount * np.array([float(x) for x in w[1:]])
        out[name] = p.astype(np.float32)
    rig = json.load(open(os.path.join(data, 'rigs', 'default.mhskel'))); weights = json.load(open(os.path.join(data, 'rigs', 'default_weights.mhw')))['weights']
    names = sorted(rig['bones']); parent = [names.index(rig['bones'][n]['parent']) if rig['bones'][n]['parent'] else -1 for n in names]
    best = np.zeros((len(points), 4)); which = np.zeros((len(points), 4), np.uint8)
    for b, n in enumerate(names):
        for v, w in weights.get(n, []):
            k = best[v].argmin()
            if w > best[v][k]: best[v][k], which[v][k] = w, b
    out.update(names=np.array(names), parent=np.array(parent), weight=(best / np.maximum(best.sum(1, keepdims=True), 1e-6)).astype(np.float16), bone=which)
    for end in ('head', 'tail'):
        for body in BODIES:
            out[f'{body}_{end}'] = np.array([out[body][rig['joints'][rig['bones'][n][end]]].mean(0) for n in names], np.float32)
    # Points past the body and eyes are only guides for joints, and have done their work.
    used = out['faces'].max() + 1
    for k in (*BODIES, 'weight', 'bone'): out[k] = out[k][:used]
    np.savez_compressed(os.path.join(HERE, 'human.npz'), **out)

main(sys.argv[1])
