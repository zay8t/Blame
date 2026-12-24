# Copies levels, dialogue and textures from the Unreal project into Web/, so both versions stay the same.
# Run after editing Source/Blame/CityActs.h:  python Tools/export_web.py     (needs Pillow)
import base64, io, json, os, re
from PIL import Image
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
src = open(os.path.join(ROOT, 'Source', 'Blame', 'CityActs.h'), encoding='utf-8').read()
maps = {n: re.findall(r'TEXT\("(.*?)"\)', b) for n, b in re.findall(r'const Map(\d)\[\] =\s*\{(.*?)\};', src, re.S)}
people = {n: re.findall(r'\{ TEXT\("([^"]*)"\), TEXT\("([^"]*)"\) \}', b) for n, b in re.findall(r'const FPerson People(\d)\[\] =\s*\{(.*?)\n\t\};', src, re.S)}
acts = []
row = r'\{ TEXT\("(.*?)"\), TEXT\("(.*?)"\), TEXT\("(.*?)"\), Map(\d),.*?EPartner::(\w+), (\w+), (\w+), (\w+), TEXT\("(.*?)"\) \}'
for name, intro, outro, n, partner, from_start, dies, scan, line in re.findall(row, src[src.index('FAct All[]'):], re.S):
    acts.append(dict(name=name, intro=intro, outro=outro, partner=partner, fromStart=from_start == 'true', dies=dies == 'true',
                     scan=scan == 'true', partnerLine=line, people=people[n], map=maps[n]))
assert len(acts) == 6
with open(os.path.join(ROOT, 'Web', 'levels.js'), 'w', encoding='utf-8') as f:
    f.write('// Made by Tools/export_web.py from Source/Blame/CityActs.h. Edit that file, not this one.\nconst ACTS = ' + json.dumps(acts, indent=1) + ';\n')
with open(os.path.join(ROOT, 'Web', 'textures.js'), 'w') as f:
    f.write('// Made by Tools/export_web.py from SourceArt/Textures.\nconst TEXTURES = {\n')
    for t in ('Concrete', 'Metal', 'Cloth'):
        b = io.BytesIO()
        Image.open(os.path.join(ROOT, 'SourceArt', 'Textures', f'T_{t}.png')).convert('L').resize((512, 512), Image.LANCZOS).save(b, 'JPEG', quality=72)
        f.write(f" {t.lower()}: 'data:image/jpeg;base64,{base64.b64encode(b.getvalue()).decode()}',\n")
    f.write('};\n')
