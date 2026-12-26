# Composes the four pieces in SourceArt/Music. Needs numpy. Replace the .wav files with a composer's work at any time.
import os, wave
import numpy as np
R = 22050
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'SourceArt', 'Music')
rng = np.random.default_rng(9)
hz = lambda n: 440 * 2 ** ((n - 69) / 12)          # from a MIDI note number

def tone(note, secs, attack, release, bright=.3, drift=.15):
    """A bowed, slightly unsteady tone."""
    t = np.arange(int(secs * R)) / R; f = hz(note); out = np.zeros_like(t)
    for d in (-.0021, 0, .0017):
        ph = 2 * np.pi * f * (1 + d) * t + drift * np.sin(2 * np.pi * rng.uniform(.1, .3) * t)
        for k in range(1, 7):
            out += np.sin(k * ph + rng.uniform(0, 6)) * bright ** (k - 1) / k ** .6
    env = np.minimum(1, t / attack) * np.minimum(1, (secs - t) / release)
    return out / 3 * np.sin(np.clip(env, 0, 1) * np.pi / 2) ** 2

def bell(note, secs):
    t = np.arange(int(secs * R)) / R; f = hz(note)
    return sum(a * np.sin(2 * np.pi * f * m * t) * np.exp(-t * d) for m, a, d in ((1, 1, 1.1), (2.01, .4, 2), (2.76, .3, 2.8), (5.4, .12, 5))) * np.minimum(1, t / .004)

def hall(x, secs=4.5, wet=.5):
    """Convolves with decaying noise: a very large concrete room."""
    n = int(secs * R); ir = rng.standard_normal(n) * np.exp(-np.arange(n) / R * 6.9 / secs); ir = np.convolve(ir, np.ones(9) / 9, 'same')
    size = len(x) + n; y = np.fft.irfft(np.fft.rfft(x, size) * np.fft.rfft(ir, size), size)
    y *= np.abs(x).max() / (np.abs(y).max() + 1e-9); out = np.zeros(size); out[:len(x)] = x * (1 - wet); return out + y * wet

def put(track, at, sound, gain):
    i = int(at * R); n = min(len(sound), len(track) - i)
    if n > 0:
        track[i:i + n] += sound[:n] * gain

def save(name, x, loop):
    if loop:                                       # fold the tail onto the start, so it repeats without a seam
        body = x[:loop].copy(); tail = x[loop:]; body[:len(tail)] += tail[:loop]; x = body
    else:
        x[-R * 3:] *= np.linspace(1, 0, R * 3)
    x = np.tanh(x / np.abs(x).max() * 1.15) * .8
    with wave.open(os.path.join(OUT, name + '.wav'), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(R); w.writeframes((x * 32000).astype('<i2').tobytes())
    print(name, round(len(x) / R, 1), 's')

def title():
    x = np.zeros(48 * R)
    for i, chord in enumerate(((38, 45, 57, 60), (34, 46, 53, 62), (36, 43, 55, 63), (38, 45, 52, 57))):
        for j, n in enumerate(chord):
            put(x, i * 12 + j * .8, tone(n, 13.5, 4, 5), .5 if j else .8)
    for at, n in ((5, 81), (9, 77), (17, 74), (22, 81), (30, 75), (34, 79), (41, 76)):
        put(x, at, bell(n, 6), .16)
    save('title', hall(x), 48 * R)

def chase():
    beat = 60 / 132; bars = 12; x = np.zeros(int(bars * 4 * beat * R))
    for b in range(bars * 4):
        t = np.arange(int(.32 * R)) / R
        put(x, b * beat, np.sin(2 * np.pi * (46 * t + 5 * (1 - np.exp(-t * 34)))) * np.exp(-t * 9), 1.0 if b % 4 == 0 else .62)
        for s in (0, .5):
            n = rng.standard_normal(int(.06 * R)); n = np.diff(n, prepend=0) * np.exp(-np.arange(len(n)) / R * 80); put(x, (b + s) * beat, n, .09 if s else .05)
        for s, note in ((0, 38), (.25, 38), (.5, 39 if b % 8 > 5 else 38), (.75, 45 if b % 4 == 3 else 38)):
            t2 = np.arange(int(beat * .24 * R)) / R; put(x, (b + s) * beat, np.sign(np.sin(2 * np.pi * hz(note) * t2)) * np.exp(-t2 * 13) * .5 + np.sin(2 * np.pi * hz(note) * t2) * np.exp(-t2 * 9), .3)
    for i in range(3):
        for n in (62, 63, 69):
            put(x, i * 16 * beat + 4 * beat, tone(n + (i == 2), 10 * beat, 3 * beat, 2 * beat, .55, .5), .13)
    save('chase', hall(x, 1.6, .2), int(bars * 4 * beat * R))

def ending():
    x = np.zeros(74 * R)
    for i, chord in enumerate(((38, 57, 62, 65), (43, 55, 62, 67), (46, 53, 62, 65), (41, 57, 60, 65), (43, 58, 62, 67), (45, 57, 61, 64), (38, 57, 62, 66))):
        for j, n in enumerate(chord):
            put(x, i * 9 + j * .5, tone(n, 11.5 if i < 6 else 16, 3, 4.5, .26), .42 if j else .8)
    for at, n in ((4, 77), (8, 74), (13, 79), (17, 74), (22, 77), (26, 81), (31, 77), (35, 72), (40, 79), (44, 82), (49, 81), (53, 76), (57, 78), (61, 81), (65, 86)):
        put(x, at, bell(n, 6), .2)
    save('ending', hall(x), 0)

def shelter():
    """For the places where people live. Warm, low and close, with long gaps."""
    x = np.zeros(40 * R)
    for i, chord in enumerate(((41, 53, 60, 65), (38, 53, 57, 65), (46, 53, 58, 62), (36, 52, 60, 64))):
        for j, n in enumerate(chord):
            put(x, i * 10 + j * .6, tone(n, 10.5, 3.5, 4.5, .16, .08), .4 if j else .7)
    for at, n in ((3, 77), (5.5, 72), (14, 69), (24.5, 74), (26, 77), (35, 76)):
        put(x, at, bell(n, 5), .1)
    save('shelter', hall(x, 2.2, .35), 40 * R)

if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    title(); chase(); ending(); shelter()
