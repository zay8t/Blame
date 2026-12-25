# Copies levels, cutscenes, dialogue, models, voices and textures from the Unreal project into Web/, so both versions stay the same.
# Run after editing Source/Blame/CityActs.h:  python Tools/export_web.py     (needs Pillow and ffmpeg)
import base64, io, json, os, re, subprocess
from PIL import Image
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
src = open(os.path.join(ROOT, 'Source', 'Blame', 'CityActs.h'), encoding='utf-8').read()
maps = {n: re.findall(r'TEXT\("(.*?)"\)', b) for n, b in re.findall(r'const Map(\d)\[\] =\s*\{(.*?)\};', src, re.S)}
people = {n: re.findall(r'\{ TEXT\("([^"]*)"\), TEXT\("([^"]*)"\) \}', b) for n, b in re.findall(r'const FPerson People(\d)\[\] =\s*\{(.*?)\n\t\};', src, re.S)}
num = r'\{ ([^}]*) \}'
shots = {}
for n, b in re.findall(r'const FShot Shots(\d)\[\] =\s*\{(.*?)\n\t\};', src, re.S):
    shots[n] = [dict(scene=k.lower(), line=l, t=float(s), a=a, a0=v(p), a1=v(q), b=b2, b0=v(r), b1=v(w)) for v in [lambda x: [float(c.rstrip('f')) for c in x.split(',')]]
                for k, l, s, a, p, q, b2, r, w in re.findall(r"EScene::(\w+), TEXT\(\"([^\"]*)\"\), ([\d.]+)f, TEXT\('(.)'\), " + num + ', ' + num + r", TEXT\('(.)'\), " + num + ', ' + num, b)]
acts = []
row = r'\{ TEXT\("(.*?)"\), TEXT\("(.*?)"\), TEXT\("(.*?)"\), Map(\d),.*?EPartner::(\w+), (\w+), (\w+), (\w+), TEXT\("(.*?)"\), Shots.*?\{ TEXT\("(\w+)"\), ([\d.]+)f, ([\d.]+)f, ([\d.]+)f, ([\d.]+)f, TEXT\("([^"]*)"\) \}'
for name, intro, outro, n, partner, from_start, dies, scan, line, walls, haze, thick, lamps, stone, props in re.findall(row, src[src.index('FAct All[]'):], re.S):
    acts.append(dict(name=name, intro=intro, outro=outro, partner=partner, fromStart=from_start == 'true', dies=dies == 'true',
                     scan=scan == 'true', partnerLine=line, people=people[n], shots=shots[n], look=dict(walls=walls.lower(), haze=float(haze), thick=float(thick), lamps=float(lamps), stone=float(stone), props=props.split()), map=maps[n]))
assert len(acts) == 6 and all(a['shots'] for a in acts)
with open(os.path.join(ROOT, 'Web', 'levels.js'), 'w', encoding='utf-8') as f:
    f.write('// Made by Tools/export_web.py from Source/Blame/CityActs.h. Edit that file, not this one.\nconst ACTS = ' + json.dumps(acts, indent=1) + ';\nconst CREDITS = ' + json.dumps(re.findall(r'TEXT\("([^"]*)"\)', src[src.index('Credits[] ='):])) + ';\n')
with open(os.path.join(ROOT, 'Web', 'textures.js'), 'w') as f:
    f.write('// Made by Tools/export_web.py from SourceArt/Textures.\nconst TEXTURES = {\n')
    for t in ('Concrete', 'Metal', 'Cloth', 'Panel', 'Plate', 'Growth'):
        b = io.BytesIO()
        Image.open(os.path.join(ROOT, 'SourceArt', 'Textures', f'T_{t}.png')).convert('L').resize((512, 512), Image.LANCZOS).save(b, 'JPEG', quality=72)
        f.write(f" {t.lower()}: 'data:image/jpeg;base64,{base64.b64encode(b.getvalue()).decode()}',\n")
    f.write('};\n')

with open(os.path.join(ROOT, 'SourceArt', 'Models', 'models.json')) as f, open(os.path.join(ROOT, 'Web', 'models.js'), 'w') as g:
    g.write('// Made by Tools/Blender/make_models.py and Tools/export_web.py. Edit SourceArt/Models/Blame.blend, not this file.\nconst MODELS = ' + f.read() + ';\n')

def clips(folder, rate):
    """Every .wav in a SourceArt folder as small mp3 data."""
    path, out = os.path.join(ROOT, 'SourceArt', folder), {}
    for name in sorted(os.listdir(path)) if os.path.isdir(path) else []:
        if name.endswith('.wav'):
            out[name[:-4]] = base64.b64encode(subprocess.run(['ffmpeg', '-v', 'error', '-i', os.path.join(path, name), '-ac', '1', '-ar', '22050', '-b:a', rate, '-f', 'mp3', '-'], capture_output=True, check=True).stdout).decode()
    return out
with open(os.path.join(ROOT, 'Web', 'voices.js'), 'w') as f:
    f.write('// Made by Tools/export_web.py from SourceArt/Voices, SourceArt/Sounds and SourceArt/Music.\nwindow.CLIPS = ' + json.dumps(dict(voices=clips('Voices', '32k'), sounds=clips('Sounds', '64k'), music=clips('Music', '56k')), separators=(',', ':')) + ';\n')

# The same list of body parts, as a header for Unreal.
bodies = json.load(open(os.path.join(ROOT, 'SourceArt', 'Models', 'models.json')))['bodies']
with open(os.path.join(ROOT, 'Source', 'Blame', 'CityModels.h'), 'w') as f:
    f.write('// Made by Tools/export_web.py from the BODIES list in Tools/Blender/make_models.py. Edit that, not this file.\n#pragma once\n#include "CoreMinimal.h"\n\nnamespace CityModels\n{\n'
            '\tenum class EJoint : uint8 { Pelvis, Spine, Head, Coat, Upperarm, Forearm, Thigh, Shin };\n\n'
            '\t/** Surface: c cloth, s skin, m metal, d dark. */\n\tstruct FWorn { const TCHAR* Body; EJoint Joint; const TCHAR* Mesh; TCHAR Surface; };\n\n\tstatic const FWorn Worn[] =\n\t{\n')
    for body, joints in bodies.items():
        for joint, worn in joints.items():
            for mesh, surface in worn:
                f.write(f"\t\t{{ TEXT(\"{body}\"), EJoint::{joint.capitalize()}, TEXT(\"{mesh}\"), TEXT('{surface[0]}') }},\n")
    f.write('\t};\n}\n')
