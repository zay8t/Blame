# Draws the tiling greyscale textures in SourceArt/Textures. Needs numpy and Pillow.
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
N = 1024
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'SourceArt', 'Textures')
rng = np.random.default_rng(47)

def noise(scale, seed):
    """Tiling smooth noise, 0 to 1."""
    r = np.random.default_rng(seed)
    f = np.fft.fft2(r.standard_normal((N, N)))
    k = np.hypot(np.fft.fftfreq(N)[:, None], np.fft.fftfreq(N)[None, :]) * N
    x = np.real(np.fft.ifft2(f * np.exp(-(k / scale) ** 2)))
    return (x - x.min()) / (x.max() - x.min())

def ink(draw_fn, blur=0.6):
    """Draws dark lines on a canvas that wraps at the edges."""
    im = Image.new('L', (N, N), 0)
    d = ImageDraw.Draw(im)
    draw_fn(lambda a, b, v, w: [d.line([a[0]+x, a[1]+y, b[0]+x, b[1]+y], fill=v, width=w) for x in (-N, 0, N) for y in (-N, 0, N)])
    return np.asarray(im.filter(ImageFilter.GaussianBlur(blur)), float) / 255

def hatch(count, length, angle, spread, value):
    def f(line):
        for _ in range(count):
            x, y = rng.uniform(0, N, 2)
            a = np.radians(rng.normal(angle, spread))
            l = rng.uniform(0.3, 1) * length
            line((x, y), (x + np.cos(a) * l, y + np.sin(a) * l), int(rng.uniform(0.3, 1) * value), 1)
    return f

def save(name, v):
    v = np.clip(v, 0, 1)
    Image.fromarray((v * 255).astype(np.uint8)).convert('RGB').save(os.path.join(OUT, name + '.png'))

def concrete():
    v = 0.62 + 0.26 * (noise(6, 1) - 0.5) + 0.2 * (noise(40, 2) - 0.5) + 0.1 * (noise(300, 3) - 0.5)
    streak = np.real(np.fft.ifft2(np.fft.fft2(noise(200, 4)) * np.exp(-(np.fft.fftfreq(N)[:, None] * N / 3) ** 2)))
    streak = (streak - streak.min()) / (streak.max() - streak.min())
    v -= 0.3 * np.clip(streak - 0.55, 0, 1) * 2
    def seams(line):
        for y in (0, 512):
            line((0, y), (N, y), 235, 5)
        for x, a, b in ((0, 0, 512), (512, 0, 512), (256, 512, N), (768, 512, N)):
            line((x, a), (x, b), 235, 5)
    v *= 1 - 0.7 * ink(seams, 1.2)
    v *= 1 - 0.5 * ink(hatch(900, 90, 90, 5, 200))
    def holes(line):
        for x in (64, 448, 576, 960):
            for y in (64, 448, 576, 960):
                line((x - 5, y), (x + 5, y), 255, 11)
    return v * (1 - 0.7 * ink(holes, 1.5))

def metal():
    v = 0.6 + 0.12 * (noise(10, 5) - 0.5) + 0.1 * (noise(400, 6) - 0.5)
    def panels(line):
        for y in (0, 200, 512, 830):
            line((0, y), (N, y), 240, 4)
        for x, a, b in ((0, 0, N), (340, 0, 200), (700, 200, 512), (256, 512, 830), (610, 830, N)):
            line((x, a), (x, b), 240, 4)
    v *= 1 - 0.75 * ink(panels, 0.9)
    v *= 1 - 0.45 * ink(hatch(700, 160, 0, 3, 200))
    v += 0.22 * ink(hatch(160, 120, 20, 40, 220))
    def rivets(line):
        for y in (22, 178, 222, 490, 534, 808, 852, 1002):
            for x in range(24, N, 61):
                line((x - 3, y), (x + 3, y), 230, 7)
    return v * (1 - 0.6 * ink(rivets, 1.0))

def cloth():
    v = 0.66 + 0.35 * (noise(5, 7) - 0.5) + 0.12 * (noise(350, 8) - 0.5)
    v *= 1 - 0.55 * ink(hatch(1300, 150, 90, 9, 210))
    return v * (1 - 0.35 * ink(hatch(260, 240, 78, 10, 230), 2.0))

def panel():
    """The Capitol: rows of dead office windows in a tiled wall."""
    v = 0.66 + 0.16 * (noise(8, 11) - 0.5) + 0.08 * (noise(300, 12) - 0.5)
    im = Image.new('L', (N, N), 0); d = ImageDraw.Draw(im)
    lit = Image.new('L', (N, N), 0); e = ImageDraw.Draw(lit)
    for y in range(0, N, 256):
        for x in range(0, N, 128):
            d.rectangle([x + 18, y + 40, x + 110, y + 190], fill=230)
            if rng.random() < .3:
                e.rectangle([x + 22, y + 44, x + 106, y + rng.integers(90, 186)], fill=255)
            d.line([x + 64, y + 40, x + 64, y + 190], fill=90, width=4)
    v *= 1 - 0.72 * np.asarray(im.filter(ImageFilter.GaussianBlur(.8)), float) / 255
    v += 0.16 * np.asarray(lit.filter(ImageFilter.GaussianBlur(1)), float) / 255
    def tiles(line):
        for y in range(0, N, 64):
            line((0, y), (N, y), 150, 2)
        for x in range(0, N, 128):
            line((x, 0), (x, N), 190, 3)
    v *= 1 - 0.5 * ink(tiles, .7)
    return v * (1 - 0.45 * ink(hatch(700, 130, 90, 4, 200)))

def plate():
    """The Electro-Fishers: patched corrugated sheet."""
    x = np.arange(N)[None, :] / N
    v = 0.6 + 0.11 * np.sin(2 * np.pi * x * 32) + 0.3 * (noise(7, 13) - 0.5) + 0.14 * (noise(60, 14) - 0.5)
    im = Image.new('L', (N, N), 128); d = ImageDraw.Draw(im)
    for _ in range(26):
        px, py, w, h = rng.integers(0, 800), rng.integers(0, 800), rng.integers(90, 224), rng.integers(70, 200)
        d.rectangle([px, py, px + w, py + h], fill=int(rng.integers(70, 190)), outline=20, width=4)
    v += 0.45 * (np.asarray(im.filter(ImageFilter.GaussianBlur(.7)), float) / 255 - .5)
    def joins(line):
        for y in (0, 341, 683):
            line((0, y), (N, y), 240, 5)
    v *= 1 - 0.65 * ink(joins, 1)
    return v * (1 - 0.5 * ink(hatch(900, 140, 88, 6, 210)))

def growth():
    """Transformation: walls overgrown with ribs, as if the City had grown a throat."""
    y = np.arange(N)[:, None] / N
    warp = (noise(5, 15) - .5) * 1.1 + (noise(14, 16) - .5) * .25
    ribs = np.abs(np.sin(np.pi * (y * 9 + warp * 2)))
    v = 0.3 + 0.42 * ribs ** .7 + 0.2 * (noise(30, 17) - 0.5)
    v *= 0.75 + 0.5 * np.abs(np.sin(2 * np.pi * (np.arange(N)[None, :] / N * 3 + warp)))
    return v * (1 - 0.4 * ink(hatch(1100, 80, 0, 14, 210)))

if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    save('T_Concrete', concrete())
    save('T_Metal', metal())
    save('T_Cloth', cloth())
    save('T_Panel', panel())
    save('T_Plate', plate())
    save('T_Growth', growth())
