# Wraps the browser version (Web/) as an Android app that needs no internet.
# Run:  python Tools/make_apk.py <output.apk> <keystore>
# Needs Java, Node's npm, and on Ubuntu:  apt install aapt apksigner zipalign dalvik-exchange libandroid-23-java
# A keystore is made if the file does not exist. Keep it, and keep it out of git: a phone only updates an app signed with the same key.
import os, re, shutil, subprocess, sys, tempfile, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SDK = '/usr/lib/android-sdk/platforms/android-23/android.jar'
OUT, KEY = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
HERE = os.path.join(ROOT, 'Android')


def run(*a, **k):
    r = subprocess.run(a, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, **k)
    if r.returncode: sys.exit(' '.join(a[:3]) + ' failed:\n' + r.stdout[-3000:])
    return r.stdout


with tempfile.TemporaryDirectory() as T:
    web = os.path.join(T, 'assets', 'web'); shutil.copytree(os.path.join(ROOT, 'Web'), web)
    # The two things the page normally fetches from the internet: three.js and its font.
    for pack in ('three@0.160.0', '@fontsource/barlow-condensed@5'):
        run('npm', 'pack', pack, '--silent', cwd=T)
    for f in [f for f in os.listdir(T) if f.endswith('.tgz')]:
        d = os.path.join(T, 'three' if f.startswith('three') else 'font'); os.makedirs(d); run('tar', 'xzf', os.path.join(T, f), '-C', d)
    shutil.copy(os.path.join(T, 'three/package/build/three.min.js'), web)
    faces = ''
    for w in (400, 500, 700):
        shutil.copy(os.path.join(T, f'font/package/files/barlow-condensed-latin-{w}-normal.woff2'), os.path.join(web, f'barlow-{w}.woff2'))
        faces += f"@font-face{{font-family:'Barlow Condensed';font-weight:{w};src:url(barlow-{w}.woff2) format('woff2')}}"
    p = os.path.join(web, 'index.html'); s = open(p, encoding='utf-8').read()
    s, a = re.subn(r'<link rel="stylesheet" href="https://fonts[^>]*>', f'<style>{faces}</style>', s)
    s, b = re.subn(r'<script src="https://cdn[^"]*three\.min\.js"></script>', '<script src="three.min.js"></script>', s)
    # An app cannot serve parts of a file, which video players ask for, so the film is loaded whole.
    s, c = re.subn(r'(<video id="film"[^>]*?) src="film\.mp4"', r'\1', s)
    s = s.replace('<script src="game.js"></script>', '''<script>fetch('film.mp4').then(r => r.ok ? r.blob() : 0).then(b => { if (b) document.getElementById('film').src = URL.createObjectURL(new Blob([b], { type: 'video/mp4' })); });</script>\n<script src="game.js"></script>''')
    if (a, b, c) != (1, 1, 1) or re.search(r'(src|href)="https?:', s): sys.exit(f'index.html has changed, so this script needs an update: {a} {b} {c}')
    open(p, 'w', encoding='utf-8').write(s)

    classes = os.path.join(T, 'classes'); os.makedirs(classes)
    java = [os.path.join(d, f) for d, _, fs in os.walk(os.path.join(HERE, 'src')) for f in fs]
    run('javac', '--release', '8', '-Xlint:-options', '-cp', SDK, '-d', classes, *java)
    run('dalvik-exchange', '--dex', '--min-sdk-version=24', '--output=' + os.path.join(T, 'classes.dex'), classes)
    raw, flat = os.path.join(T, 'raw.apk'), os.path.join(T, 'flat.apk'); now = time.gmtime()
    run('aapt', 'package', '-f', '-M', os.path.join(HERE, 'AndroidManifest.xml'), '-S', os.path.join(HERE, 'res'), '-A', os.path.join(T, 'assets'), '-I', SDK, '-F', raw, '-0', 'arsc', '-0', 'mp4',
        '--version-code', str(int(time.time()) // 60), '--version-name', time.strftime('%Y.%m.%d', now))
    run('aapt', 'add', raw, 'classes.dex', cwd=T); run('zipalign', '-f', '-p', '4', raw, flat)
    if not os.path.exists(KEY):
        run('keytool', '-genkeypair', '-keystore', KEY, '-storepass', 'testkey', '-keypass', 'testkey', '-alias', 'test', '-keyalg', 'RSA', '-keysize', '2048', '-validity', '10000', '-dname', 'CN=Test build')
    run('apksigner', 'sign', '--ks', KEY, '--ks-pass', 'pass:testkey', '--ks-key-alias', 'test', '--min-sdk-version', '24', '--out', OUT, flat)
    print(run('apksigner', 'verify', '--verbose', '--min-sdk-version', '24', OUT)[:700]); print(OUT, os.path.getsize(OUT) // 1024, 'KB')
