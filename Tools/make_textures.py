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

def cloud(slope, seed, tall=1.0):
    """Tiling natural noise with no size of its own, around 0. tall above 1 stretches it into streaks that run down."""
    r = np.random.default_rng(seed)
    f = np.fft.fft2(r.standard_normal((N, N)))
    k = np.hypot(np.fft.fftfreq(N)[:, None] * N * tall, np.fft.fftfreq(N)[None, :] * N)
    k[0, 0] = np.inf
    x = np.real(np.fft.ifft2(f * k ** -slope * np.exp(-(k / 420) ** 2)))
    return x / x.std()

def pores(seed, count, size, value):
    """Small round holes, as air bubbles leave in concrete."""
    r = np.random.default_rng(seed)
    im = Image.new('L', (N * 2, N * 2), 0)
    d = ImageDraw.Draw(im)
    for _ in range(count):
        x, y = r.uniform(0, N * 2, 2)
        q = r.uniform(0.6, 1) ** 3 * size
        for i in (-N * 2, 0, N * 2):
            for j in (-N * 2, 0, N * 2):
                d.ellipse([x + i - q, y + j - q, x + i + q, y + j + q], fill=int(r.uniform(0.4, 1) * value))
    return np.asarray(im.resize((N, N), Image.LANCZOS), float) / 255

def cast(seed):
    """Plain cast concrete: quiet mottling, faint stains that run down, fine grain and a few pores. Walls build on this."""
    v = 0.6 + 0.021 * cloud(1.5, seed) + 0.012 * cloud(0.5, seed + 1) - 0.02 * np.clip(cloud(1.3, seed + 2, 14) - 0.6, 0, 2.5)
    return v * (1 - 0.32 * pores(seed + 3, 420, 4.5, 230))

def grain():
    """Seen only from close up, four times smaller than the walls. It has no seams, so it never looks like a second wall."""
    v = 0.6 + 0.02 * cloud(1.0, 61) + 0.026 * cloud(0.25, 62)
    return v * (1 - 0.3 * pores(63, 500, 6, 220))

def concrete():
    v = cast(1)
    # Each pour dried to a slightly different grey.
    tone = np.zeros((N, N))
    for y, x0, x1, t in ((0, 0, 512, .012), (0, 512, N, -.014), (512, 256, 768, .016), (512, 768, N, -.01), (512, 0, 256, -.01)):
        tone[y:y + 512, x0:x1] = t
    v += tone
    def seams(line):
        for y in (0, 512):
            line((0, y), (N, y), 235, 4)
        for x, a, b in ((0, 0, 512), (512, 0, 512), (256, 512, N), (768, 512, N)):
            line((x, a), (x, b), 235, 4)
    v *= 1 - 0.55 * ink(seams, 1.1)
    im = Image.new('L', (N, N), 0)
    d = ImageDraw.Draw(im)
    for x in (64, 448, 576, 960):
        for y in (64, 448, 576, 960):
            d.ellipse([x - 6, y - 6, x + 6, y + 6], fill=235)
    return v * (1 - 0.55 * np.asarray(im.filter(ImageFilter.GaussianBlur(1)), float) / 255)

def metal():
    v = 0.6 + 0.012 * cloud(1.4, 5) + 0.1 * (noise(400, 6) - 0.5)
    def panels(line):
        for y in (0, 200, 512, 830):
            line((0, y), (N, y), 240, 4)
        for x, a, b in ((0, 0, N), (340, 0, 200), (700, 200, 512), (256, 512, 830), (610, 830, N)):
            line((x, a), (x, b), 240, 4)
    v *= 1 - 0.75 * ink(panels, 0.9)
    v *= 1 - 0.2 * ink(hatch(260, 160, 0, 3, 200))
    v += 0.12 * ink(hatch(60, 90, 20, 40, 220))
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
    v = cast(11) + 0.04
    def tiles(line):
        for y in range(0, N, 64):
            line((0, y), (N, y), 150, 2)
        for x in range(0, N, 128):
            line((x, 0), (x, N), 190, 3)
    v *= 1 - 0.3 * ink(tiles, .7)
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
    return v

def plate():
    """The Electro-Fishers: corrugated sheet with a few patches."""
    r = np.random.default_rng(13)
    x = np.arange(N)[None, :] / N
    v = 0.6 + 0.045 * np.sin(2 * np.pi * x * 32) + 0.02 * cloud(1.5, 14) - 0.03 * np.clip(cloud(1.2, 15, 12) - 0.5, 0, 2.5)
    im = Image.new('L', (N, N), 128); d = ImageDraw.Draw(im)
    for px, py in ((90, 60), (640, 130), (330, 420), (770, 500), (120, 740), (560, 760)):
        w, h = r.integers(110, 200), r.integers(100, 170)
        d.rectangle([px, py, px + w, py + h], fill=int(r.integers(112, 144)), outline=70, width=3)
    v += 0.45 * (np.asarray(im.filter(ImageFilter.GaussianBlur(.7)), float) / 255 - .5)
    def joins(line):
        for y in (0, 341, 683):
            line((0, y), (N, y), 240, 4)
    return v * (1 - 0.5 * ink(joins, 1))

def growth():
    """Transformation: concrete the City has started to grow again. Straight shallow ribs, close together, dark with damp."""
    x = np.arange(N)[None, :] / N
    rib = np.abs(np.sin(np.pi * x * 16)) ** .6
    v = cast(21) - 0.05 + 0.1 * (rib - rib.mean()) - 0.03 * np.clip(cloud(1.4, 25, 5) - 0.3, 0, 2.5)
    def rings(line):
        for y in (0, 256, 512, 768):
            line((0, y), (N, y), 220, 4)
    return v * (1 - 0.4 * ink(rings, 1.4))

if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    save('T_Concrete', concrete())
    save('T_Metal', metal())
    save('T_Cloth', cloth())
    save('T_Panel', panel())
    save('T_Plate', plate())
    save('T_Growth', growth())
    save('T_Grain', grain())
