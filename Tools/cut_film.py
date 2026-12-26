"""Joins the frames from Tools/Blender/make_film.py into the film, with a title and a soundtrack made here.

python Tools/cut_film.py <folder of frames>     writes Web/film.mp4 and Content/Movies/TheLastLamp.mp4. Needs ffmpeg, numpy and Pillow.
"""
import os, shutil, subprocess, sys, wave
import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); FPS, RATE = 24, 44100
folder = os.path.abspath(sys.argv[1]); names = sorted(n for n in os.listdir(folder) if n.endswith('.jpg') and n[1] == '_'); counts = {}
for n in names: counts[int(n[0])] = counts.get(int(n[0]), 0) + 1
W, H = Image.open(os.path.join(folder, names[0])).size; WIDE, TALL = 1280, round(H * 1280 / W / 2) * 2
TITLE, TAIL = 3.0, 3.5; starts, t = {}, TITLE
for k in sorted(counts): starts[k] = t; t += counts[k] / FPS
LENGTH = t + TAIL; print('shots start at', {k: round(v, 2) for k, v in starts.items()}, 'length', round(LENGTH, 1))

# ---------------------------------------------------------------- sound
rng = np.random.default_rng(7); N = int(LENGTH * RATE); mix = np.zeros((N + RATE * 8, 2)); T = np.arange(N) / RATE
def low(x, hz, order=2):
    f = np.fft.rfft(x); q = np.fft.rfftfreq(len(x), 1 / RATE); return np.fft.irfft(f / (1 + (q / hz) ** (2 * order)), len(x))
def high(x, hz): return x - low(x, hz)
def add(sound, at, loud=1.0, pan=0.0):
    i = max(0, int(at * RATE))
    if i >= len(mix): return      # that shot is not in this cut
    sound = sound[:len(mix) - i]; a = (pan + 1) * np.pi / 4; mix[i:i + len(sound), 0] += sound * loud * np.cos(a); mix[i:i + len(sound), 1] += sound * loud * np.sin(a)
def noise(s): return rng.standard_normal(int(s * RATE))
def fade(x, a, b): n = len(x); e = np.minimum(1, np.minimum(np.arange(n) / max(1, a * RATE), (n - np.arange(n)) / max(1, b * RATE))); return x * e
def boom(s=3.5, hz=38): u = np.arange(int(s * RATE)) / RATE; return np.sin(2 * np.pi * (hz * u + 14 * (1 - np.exp(-u * 9)))) * np.exp(-u * 1.7) + low(noise(s), 160) * np.exp(-u * 5) * 2.2
def step(hard=1.0): u = np.arange(int(.22 * RATE)) / RATE; return (low(noise(.22), 420) * np.exp(-u * 38) * 2.6 + high(low(noise(.22), 2600), 900) * np.exp(-u * 70) * .35) * hard
def clank(s=1.6, base=170):
    u = np.arange(int(s * RATE)) / RATE; return sum(np.sin(2 * np.pi * base * r * u + p) * np.exp(-u * d) * g for r, d, g, p in ((1, 5, .5, 0), (2.76, 7, .4, 1), (5.4, 11, .3, 2), (8.93, 16, .22, 3))) + high(noise(s), 1500) * np.exp(-u * 60) * .5
def tick(): u = np.arange(int(.5 * RATE)) / RATE; return np.sin(2 * np.pi * 2100 * u) * np.exp(-u * 50) * .3 + low(noise(.5), 900) * np.exp(-u * 45) * 1.4
def at(k, u): return starts[k] + u if k in starts else LENGTH + 9
# The place itself: a drone that breathes, and air.
drone = sum(np.sin(2 * np.pi * f * T + p) * g for f, p, g in ((41.2, 0, .5), (41.7, 1, .4), (61.9, 2, .22), (82.6, 3, .1))) * (.7 + .3 * np.sin(2 * np.pi * T / 11)); add(fade(drone, 3, 4) * .16, 0); wind = low(noise(LENGTH), 300, 1) - low(noise(LENGTH), 60, 1); add(fade(wind[:N], 2, 4) * (.6 + .4 * np.sin(T * .7)) * .16, 0, 1, -.3)
add(boom(5), .5, .5)
for k, every, loud, pan, hard in ((1, .56, .05, .1, 1), (2, .62, .16, 0, 1), (3, .59, .3, .1, 1), (6, .98, .42, 0, 2), (9, .6, .13, 0, 1)):
    if k in starts:
        for i in range(int(counts[k] / FPS / every)): add(step(hard) if k != 6 else np.pad(step(2), (0, RATE)) + np.pad(clank(.9, 95) * .25, (0, RATE + int(.22 * RATE) - int(.9 * RATE))), at(k, .2 + i * every), loud * (1 - .6 * i * every / counts[k] * FPS if k == 9 else 1), pan)
if 7 in starts:
    for i in range(int(counts[7] / FPS / .33)): add(step(1.2), at(7, .1 + i * .33), .38, -.1); add(step(2), at(7, .2 + i * .4), .12 + .016 * i, .3)
for u in (2.0, 2.25, 2.6, 2.95): add(tick(), at(4, u), .35, .3)
for i in range(7): add(clank(1.8, 120 + 9 * i) * .5 + np.pad(boom(1.6, 46), (0, int(1.8 * RATE) - int(1.6 * RATE))) * .8, at(5, .7 + .46 * i), .12 + .075 * i, (-1) ** i * .4)      # each lamp going out
growl = low(noise(4.4), 130) * (1 + np.sin(np.arange(int(4.4 * RATE)) / RATE * 2 * np.pi * 23)) * 2; add(fade(growl, 1.5, .6), at(6, 0), .5)
if 7 in starts:
    u = np.arange(int(7.6 * RATE)) / RATE; pulse = np.sin(2 * np.pi * 52 * u) * np.exp(-((u * 2.6) % 1) * 5) + .5 * np.sin(2 * np.pi * 55 * u); add(fade(pulse, 3.6, .5), at(6, .2), .4)
u = np.arange(int(5 * RATE)) / RATE; glow = sum(np.sin(2 * np.pi * f * u) * g for f, g in ((220, .3), (330, .22), (440, .16), (554.4, .12), (659.3, .1))) * (1 - np.exp(-u * 2)) * np.exp(-u * .45); add(glow, at(8, .6), .3); add(clank(2.5, 85), at(8, 2.4), .16, .3)
for i, f in enumerate((220, 261.6, 329.6, 293.7, 220)):      # five slow notes over the last shot
    u = np.arange(int(4.5 * RATE)) / RATE; add((np.sin(2 * np.pi * f * u) + .3 * np.sin(4 * np.pi * f * u) * np.exp(-u * 2)) * np.exp(-u * 1.1) * (1 - np.exp(-u * 60)), at(9, .2 + 1.5 * i), .17, (-1) ** i * .25)
add(boom(5, 34), LENGTH - TAIL, .4)
# A room far larger than the shot: four seconds of tail.
u = np.arange(4 * RATE) / RATE; dry = mix[:N].copy(); size = N + 4 * RATE
for c in (0, 1):
    tail = low(rng.standard_normal(len(u)), 2400, 1) * np.exp(-u * 1.5); tail /= np.sqrt((tail ** 2).sum()); mix[:N, c] = dry[:, c] + .55 * np.fft.irfft(np.fft.rfft(dry[:, c], size) * np.fft.rfft(tail, size), size)[:N]
out = mix[:N]; out = np.tanh(out / np.abs(out).max() * 1.5) * .85; out[-RATE:] *= np.linspace(1, 0, RATE)[:, None]
sound = os.path.join(folder, 'sound.wav'); w = wave.open(sound, 'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(RATE); w.writeframes((out * 32767).astype('<i2').tobytes()); w.close()

# ---------------------------------------------------------------- picture
def font(px):
    for p in ('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 'C:/Windows/Fonts/segoeui.ttf', '/System/Library/Fonts/Helvetica.ttc'):
        if os.path.exists(p): return ImageFont.truetype(p, px)
    return ImageFont.load_default(px)
def card(text, k):
    im = Image.new('RGB', (WIDE, TALL)); d = ImageDraw.Draw(im); f = font(34); s = '   '.join(' '.join(x) for x in text.split()); b = d.textbbox((0, 0), s, font=f); v = int(214 * k); d.text(((WIDE - b[2]) / 2, (TALL - b[3]) / 2), s, font=f, fill=(v, v, min(255, int(v * 1.03)))); return im
target = os.path.join(ROOT, 'Web', 'film.mp4'); y, x = np.mgrid[0:TALL, 0:WIDE]; edge = (1 - .42 * np.clip(((x / WIDE - .5) ** 2 * 1.5 + (y / TALL - .5) ** 2 * 1.2) / .5, 0, 1) ** 1.2)[..., None]
ff = subprocess.Popen(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{WIDE}x{TALL}', '-r', str(FPS), '-i', '-', '-i', sound, '-c:v', 'libx264', '-preset', 'slow', '-crf', '21', '-pix_fmt', 'yuv420p', '-c:a', 'aac', '-b:a', '160k', '-movflags', '+faststart', '-shortest', target], stdin=subprocess.PIPE)
def send(im, k=1.0, grain=2.2):
    a = np.asarray(im, float) * k; a = a * edge + rng.standard_normal((TALL, WIDE, 1)) * grain * (k if k < 1 else 1); ff.stdin.write(np.clip(a, 0, 255).astype('uint8').tobytes())
clamp = lambda v: max(0.0, min(1.0, v))
for f in range(int(TITLE * FPS)): u = f / FPS; send(card('THE LAST LAMP', clamp((u - .5) / .8) * clamp((TITLE - .1 - u) / .6)))
for i, n in enumerate(names):
    im = Image.open(os.path.join(folder, n)).convert('RGB').resize((WIDE, TALL), Image.LANCZOS); send(im, clamp((i + 1) / 30) * clamp((len(names) - i) / 40))
for f in range(int(TAIL * FPS)): u = f / FPS; send(card('One light is enough.', clamp((u - .3) / .7) * clamp((TAIL - .2 - u) / .8)))
ff.stdin.close(); assert ff.wait() == 0
other = os.path.join(ROOT, 'Content', 'Movies', 'TheLastLamp.mp4'); os.makedirs(os.path.dirname(other), exist_ok=True); shutil.copyfile(target, other); print(os.path.getsize(target) // 1024, 'KB')
