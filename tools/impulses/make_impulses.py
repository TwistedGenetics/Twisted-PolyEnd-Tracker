#!/usr/bin/env python3
"""Twisted (TG-154): the impulse responses for Convolution Reverb and Long Reverb. Every one is calculated here, from a model of a
room, a plate, a spring or a circuit and seeded noise: nothing is recorded or taken from anywhere, so they are free to use and to pass on.
  python3 tools/impulses/make_impulses.py <out folder>     the same files every time
16 bit, 44.1 kHz, at most 232 KB (what the Tracker's effects can hold). Convolution Reverb uses the first 0.56 s of a file, Long Reverb the
first 1.1 or 2.2 s: the names marked (Long) are meant for it, though both play every file."""
import os
import struct
import sys
import zlib

import numpy as np

SR = 44100
LIMIT = 232 * 1024 - 44


def rng(name):
    return np.random.default_rng(zlib.crc32(name.encode()))


def bands(x, edges, gains):
    """gain per frequency band, blended smoothly between the band centres"""
    f = np.fft.rfftfreq(len(x), 1 / SR)
    g = np.interp(np.log2(np.maximum(f, 10)), np.log2(edges), gains)
    return np.fft.irfft(np.fft.rfft(x) * 10 ** (g / 20), len(x))


def tail(r, n, rt, bright=0.0, density=None, width=1.0):
    """diffuse noise whose decay time differs with frequency. rt: seconds at 125, 500, 2k, 8k Hz"""
    t = np.arange(n) / SR
    out = np.zeros((2, n))
    centres = [60, 125, 250, 500, 1000, 2000, 4000, 8000, 16000]
    times = np.interp(np.log2(centres), np.log2([125, 500, 2000, 8000]), rt)
    f = np.fft.rfftfreq(n, 1 / SR)
    lf = np.log2(np.maximum(f, 20))
    common = r.standard_normal(n)
    for c in range(2):
        x = width * r.standard_normal(n) + (1 - width) * common
        if density:  # sparse at first, as echoes are
            x *= r.random(n) < np.clip(density * (0.02 + t * 8), 0, 1)
        X = np.fft.rfft(x)
        for fc, T in zip(centres, times):
            w = np.clip(1 - np.abs(lf - np.log2(fc)), 0, 1)
            if fc == 60:
                w = np.where(lf < np.log2(fc), 1, w)
            if fc == 16000:
                w = np.where(lf > np.log2(fc), 1, w)
            out[c] += np.fft.irfft(X * w, n) * 10 ** (-3 * t / T) * 2 ** (bright * np.log2(fc / 1000))
    return out


def room(r, size, absorb, n, damp=0.35, order=14, spread=0.17):
    """image sources of a box: size in metres, absorption 0..1, two ears"""
    L = np.array(size, float)
    src, ear = L * (0.31, 0.42, 0.45), L * (0.68, 0.57, 0.5)
    out = np.zeros((2, n + 64))
    k = np.arange(-order, order + 1)
    for c in range(2):
        e = ear + (0, spread * (c * 2 - 1) / 2, 0)
        for q in np.ndindex(2, 2, 2):
            axes = [(1 - 2 * q[a]) * src[a] + 2 * k * L[a] - e[a] for a in range(3)]
            hits = [np.abs(k - q[a]) + np.abs(k) for a in range(3)]
            d = np.sqrt(axes[0][:, None, None] ** 2 + axes[1][None, :, None] ** 2 + axes[2][None, None, :] ** 2)
            b = hits[0][:, None, None] + hits[1][None, :, None] + hits[2][None, None, :]
            t = d / 343 * SR
            use = t < n
            a = ((1 - absorb) ** 0.5) ** b / np.maximum(d, 0.5)
            # rough walls: each reflection a little early or late, later ones more
            jit = r.normal(0, 1, d.shape) * np.minimum(b, 12) * 1.5
            pos = np.clip(t + np.where(b > 1, jit, 0), 0, n)
            i = pos.astype(int)
            fr = pos - i
            sg = np.where(r.random(d.shape) < 0.5, -1, 1) ** (b > 3)
            np.add.at(out[c], i[use], (a * sg * (1 - fr))[use])
            np.add.at(out[c], i[use] + 1, (a * sg * fr)[use])
    out = out[:, :n]
    y = np.zeros_like(out)  # walls take the top away, more with every reflection: blend to darker copies over time
    t = np.arange(n) / n
    dark = np.array([bands(x, [100, 1000, 4000, 16000], [0, -3 * damp * 10, -8 * damp * 10, -14 * damp * 10]) for x in out])
    y = out * (1 - t ** 0.5) + dark * t ** 0.5
    return y


def plate(r, n, rt, low=90, size=1.0, bright=0.0, count=2600):
    """modes of a steel plate: evenly spread over frequency, the high ones die sooner; high sounds arrive first"""
    t = np.arange(n) / SR
    out = np.zeros((2, n))
    f = low + (15000 - low) * np.sort(r.random(count)) ** 1.0
    T = rt * (0.35 + 0.65 / (1 + (f / 3500) ** 1.3))
    delay = 0.035 * size / np.sqrt(f / 200)  # bending waves: speed goes with the root of the frequency
    ph = r.uniform(0, 2 * np.pi, (2, count))
    a = r.normal(0, 1, (2, count)) * (f / 1000) ** bright
    for i in range(0, count, 50):
        s = slice(i, i + 50)
        env = np.where(t[None] >= delay[s, None], 10 ** (-3 * np.maximum(t[None] - delay[s, None], 0) / T[s, None]), 0)
        for c in range(2):
            out[c] += np.sum(a[c, s, None] * env * np.sin(2 * np.pi * f[s, None] * t[None] + ph[c, s, None]), axis=0)
    return out


def spring(r, n, delays, fc, decay, chirp=1.0, echoes=9):
    """each spring: echoes that are drawn out into chirps, the more often they have been through it; nothing above fc"""
    N = 2 * n
    f = np.fft.rfftfreq(N, 1 / SR)
    out = np.zeros((2, n))
    for s, D in enumerate(delays):
        x = np.minimum(f / fc, 0.985)
        gd = D * (1 + chirp * 0.55 * (1 / np.sqrt(1 - x ** 2) - 1))
        phase = 2 * np.pi * np.cumsum(gd) * (f[1] - f[0])
        amp = 1 / (1 + (f / (fc * 0.93)) ** 24) * (f / (f + 90)) ** 2
        for e in range(1, echoes + 1):
            h = np.fft.irfft(amp ** (0.6 + 0.25 * e) * np.exp(-1j * phase * (2 * e - 1) / 2), N)[:n]
            g = decay ** (e - 1) * (-1) ** (e * s)
            pan = 0.5 + 0.35 * (-1) ** (s + e)
            out[0] += g * pan * h
            out[1] += g * (1 - pan) * h
    return out


def gate(x, hold, release, curve=0.0):
    n = x.shape[1]
    t = np.arange(n) / SR
    lift = np.exp(curve * t / hold)
    e = np.where(t < hold, lift, lift[min(int(hold * SR), n - 1)] * np.exp(-(t - hold) / release * 5))
    return x * e


def flat(x, rt):  # takes a decay out again
    return x * 10 ** (3 * np.arange(x.shape[1]) / SR / rt)


def echoes(n, times, gains, pans):
    out = np.zeros((2, n))
    for t, g, p in zip(times, gains, pans):
        i = int(t * SR)
        if i < n:
            out[0, i] += g * (1 - p)
            out[1, i] += g * p
    return out


def conv(a, b):
    n = a.shape[1]
    N = 2 * n
    return np.array([np.fft.irfft(np.fft.rfft(a[c], N) * np.fft.rfft(b[c], N), N)[:n] for c in range(2)])


def ring(r, n, freqs, T):  # resonances
    t = np.arange(n) / SR
    out = np.zeros((2, n))
    for f in freqs:
        for c in range(2):
            out[c] += r.uniform(0.5, 1) * np.sin(2 * np.pi * f * (1 + 0.0006 * (c * 2 - 1)) * t + r.uniform(0, 6)) * 10 ** (-3 * t / (T * (1 + 200 / f) / 1.2))
    return out


def eq(x, *p):
    return np.array([bands(c, *p) for c in x])


def early(r, n, x, level, size):
    return x * 0.8 + level * room(r, size, 0.35, n, order=6) * np.abs(x).max() * 1.2


S, M, L = 24000, 48000, 59000  # samples: 0.54 s, 1.09 s, 1.34 s (a stereo file can hold no more)
X = 97020  # 2.2 s, one side


def library():
    """folder, name -> samples [sides][n]"""
    lib = {}

    def add(folder, name, fn):
        lib[folder, name] = fn(rng(name))

    f = "01 Rooms"
    add(f, "Tiled Bathroom", lambda r: room(r, (2.4, 1.9, 2.3), 0.10, S, 0.10))
    add(f, "Bedroom Studio", lambda r: room(r, (3.8, 3.1, 2.4), 0.45, S, 0.45))
    add(f, "Vocal Booth", lambda r: room(r, (1.7, 1.5, 2.2), 0.62, 9000, 0.6))
    add(f, "Drum Room", lambda r: room(r, (6.2, 5.1, 3.2), 0.24, S, 0.25))
    add(f, "Wooden Room", lambda r: eq(room(r, (5.0, 4.2, 2.8), 0.30, S, 0.4), [60, 250, 1000, 5000], [0, 3, 0, -5]))
    add(f, "Brick Cellar", lambda r: eq(room(r, (7.5, 4.0, 2.2), 0.16, S, 0.45), [50, 150, 1000, 6000], [3, 4, 0, -4]))
    add(f, "Stairwell", lambda r: room(r, (3.0, 2.6, 11.0), 0.09, S, 0.15))
    add(f, "Pirate Radio Kitchen", lambda r: eq(room(r, (3.3, 2.5, 2.4), 0.22, S, 0.15), [80, 300, 2500, 9000], [-8, 0, 3, -3]))

    f = "02 Halls (Long)"
    add(f, "Small Hall", lambda r: early(r, L, tail(r, L, (1.3, 1.2, 1.0, 0.6), density=0.6), 0.5, (14, 10, 7)))
    add(f, "Concert Hall", lambda r: early(r, L, tail(r, L, (2.2, 2.0, 1.6, 0.8), -0.1, density=0.5), 0.35, (28, 19, 13)))
    add(f, "Stone Chapel", lambda r: early(r, L, tail(r, L, (1.9, 2.1, 1.7, 0.9), 0.0, density=0.8), 0.6, (18, 9, 12)))
    add(f, "Dark Cathedral", lambda r: early(r, X, tail(r, X, (4.2, 3.6, 2.1, 0.8), -0.25, density=0.4), 0.2, (45, 24, 22))[:1])
    # hard floor under a tin roof: a flutter that rings between them, and little bass left
    add(f, "Rave Warehouse", lambda r: eq(conv(echoes(L, [0.0467 * k for k in range(14)], [0.74 ** k for k in range(14)], [.5 + .32 * (-1) ** k for k in range(14)]),
                                              early(r, L, tail(r, L, (0.9, 1.1, 1.3, 0.8), 0.15, density=0.12), 0.9, (38, 24, 8))), [50, 200, 1200, 3000, 9000], [-8, -3, 3, 4, -4]))
    add(f, "Bright Hall", lambda r: tail(r, L, (1.4, 1.6, 1.6, 1.2), 0.15, density=0.9))
    add(f, "Swimming Baths", lambda r: early(r, L, tail(r, L, (1.6, 2.2, 2.3, 1.1), 0.1, density=0.35), 0.9, (25, 12, 6)))

    f = "03 Plates"
    add(f, "Short Plate", lambda r: plate(r, S, 0.7))
    add(f, "Snare Plate", lambda r: plate(r, S, 0.9, low=250, bright=0.25))
    add(f, "Dark Plate", lambda r: eq(plate(r, S, 1.0, low=70, bright=-0.2), [100, 1000, 3000, 9000], [2, 0, -5, -14]))
    add(f, "Classic Plate (Long)", lambda r: plate(r, L, 1.8, count=3200))
    add(f, "Big Plate (Long)", lambda r: plate(r, L, 2.8, low=60, size=1.6, count=3200))
    add(f, "Thin Sheet (Long)", lambda r: plate(r, L, 1.5, low=400, size=0.5, bright=0.4, count=900))

    f = "04 Springs"
    add(f, "Guitar Amp Spring", lambda r: spring(r, S, (0.033, 0.041), 4200, 0.72))
    add(f, "Three Springs", lambda r: spring(r, S, (0.029, 0.037, 0.043), 5200, 0.68, 0.8))
    add(f, "Dub Spring (Long)", lambda r: spring(r, M, (0.041, 0.055), 3600, 0.82, 1.3, 14))
    add(f, "Broken Spring (Long)", lambda r: spring(r, M, (0.067,), 2600, 0.80, 2.6, 10))
    add(f, "Wet Siren Spring (Long)", lambda r: eq(spring(r, M, (0.036, 0.047, 0.052), 4600, 0.84, 1.1, 16), [100, 400, 1500, 5000], [-10, -2, 4, 0]))

    f = "05 Gated and Reverse"
    dense = lambda r, n: flat(tail(r, n, (1.0, 1.0, 1.0, 0.8), 0.1), 1.0)
    add(f, "Gated 120 ms", lambda r: gate(dense(r, 9000), 0.12, 0.03)[:, :9000])
    add(f, "Gated 200 ms", lambda r: gate(dense(r, 12000), 0.2, 0.04))
    add(f, "Gated 350 ms", lambda r: gate(dense(r, S), 0.35, 0.06))
    add(f, "Big Snare Gate", lambda r: eq(gate(dense(r, S), 0.28, 0.05, -0.8), [80, 250, 2500, 9000], [0, 4, 2, -3]))
    add(f, "Rising Gate", lambda r: gate(dense(r, S), 0.3, 0.02, 1.6))
    add(f, "Reverse 250 ms", lambda r: gate(dense(r, 13000), 0.25, 0.01, 3.2))
    add(f, "Reverse 500 ms", lambda r: gate(dense(r, S), 0.5, 0.01, 4.0))

    f = "06 Dub"
    space = lambda r, n, rt: eq(tail(r, n, rt, -0.3, density=0.5), [60, 200, 1500, 6000], [-6, 2, 0, -16])
    add(f, "Dub Chamber (Long)", lambda r: space(r, L, (2.0, 2.2, 1.4, 0.4)))
    add(f, "Sound System Yard (Long)", lambda r: conv(echoes(L, (0, .031, .074, .118, .187, .243, .318), (1, .7, .6, .5, .42, .33, .25), (.5, .2, .8, .3, .75, .4, .6)), space(r, L, (0.7, 0.6, 0.4, 0.2))))
    add(f, "Tape Echo 3 Heads (Long)", lambda r: sum(eq(echoes(L, (.13 * k, ), (.72 ** k, ), (.5 + .3 * (-1) ** k, )), [80, 300, 3000, 7000], [-1.5 * k, 0, -1.2 * k, -5 * k]) for k in range(1, 10)))
    add(f, "Spring in a Tunnel (Long)", lambda r: conv(spring(r, L, (0.038, 0.05), 3800, 0.7), tail(r, L, (1.6, 1.4, 0.9, 0.4), -0.2)))
    add(f, "Dub Techno Haze (Long)", lambda r: space(r, X, (3.0, 3.2, 2.2, 0.6))[:1] * np.minimum(1, np.arange(X) / 6000))
    add(f, "Bin Room", lambda r: eq(room(r, (4.4, 3.6, 2.5), 0.12, S, 0.3), [40, 90, 400, 3000], [2, 3, 0, -7]))

    f = "07 Boxes and Speakers"
    def box(r, n, freqs, T, e):
        return eq(ring(r, n, freqs, T) * 0.5 + echoes(n, (0.0002,), (6,), (.5,)) + room(r, (0.5, 0.35, 0.3), 0.5, n, 0.3, 8) * 0.3, *e)
    add(f, "Phone Line", lambda r: box(r, 4000, (420, 1100, 2300), 0.02, ([100, 320, 1000, 2800, 4200, 9000], [-60, -6, 2, 4, -18, -60])))
    add(f, "Pocket Radio", lambda r: box(r, 5000, (380, 760, 1900), 0.03, ([80, 350, 900, 3000, 6000, 12000], [-50, -4, 5, 3, -10, -45])))
    add(f, "Car Boot", lambda r: box(r, 12000, (47, 63, 88, 140), 0.18, ([30, 60, 250, 1500, 6000], [0, 9, 0, -12, -30])))
    add(f, "Guitar Cabinet", lambda r: box(r, 5000, (110, 390, 2700), 0.02, ([50, 110, 400, 2500, 4500, 8000], [-22, -4, -6, 7, -5, -38])))
    add(f, "Bass Bin", lambda r: box(r, 9000, (52, 78, 120), 0.09, ([25, 50, 120, 500, 2000], [-10, 6, 4, -14, -45])))
    add(f, "Cardboard Tube", lambda r: box(r, 9000, [171 * k for k in range(1, 14)], 0.09, ([60, 200, 2000, 9000], [-16, -2, 2, -10])))

    f = "08 Experimental"
    add(f, "Minor Chord Strings (Long)", lambda r: ring(r, L, [110 * 2 ** (s / 12) * k for s in (0, 3, 7, 12) for k in range(1, 9)], 1.6))
    add(f, "Metal Pipe", lambda r: ring(r, S, [97 * k * (1 + 0.004 * k * k) for k in range(1, 26)], 0.6) + 2 * echoes(S, (0.0003,), (3,), (.5,)))
    add(f, "Glass Bowl (Long)", lambda r: ring(r, L, [523 * k for k in (1, 2.32, 4.25, 6.63, 9.38)] + [527, 1219], 2.4))
    add(f, "Shattered", lambda r: sum(np.roll(np.pad(ring(r, 3000, r.uniform(1500, 9000, 4), 0.05), ((0, 0), (0, S - 3000))), int(p), axis=1) * 0.9 ** k for k, p in enumerate(np.sort(r.uniform(0, 19000, 26)))))
    add(f, "Insects at Night (Long)", lambda r: tail(r, L, (0.5, 0.9, 1.6, 2.0), 0.3) * (0.5 + 0.5 * np.sin(2 * np.pi * 23 * np.arange(L) / SR) ** 9))
    add(f, "Falling Down a Well (Long)", lambda r: conv(echoes(L, [0.21 * (1 - 0.78 ** k) / 0.22 for k in range(14)], [0.86 ** k for k in range(14)], [.5 + .3 * (-1) ** k for k in range(14)]), eq(tail(r, L, (0.5, 0.4, 0.3, 0.1)), [60, 250, 2000, 6000], [0, 4, -2, -15])))
    add(f, "Slow Bloom (Long)", lambda r: tail(r, X, (2.6, 2.8, 2.4, 1.4))[:1] * np.sin(np.pi * np.arange(X) / X) ** 2)
    add(f, "Sampler Loop Room", lambda r: np.tile(room(r, (4.4, 3.4, 2.5), 0.3, 2400, 0.2), 10)[:, :S] * 0.8 ** (np.arange(S) // 2400))
    return lib


def finish(x):
    """starts at once, ends in silence, no DC, both sides at their own level under one peak of -1 dBFS"""
    x = np.atleast_2d(x).copy()
    peak = np.abs(x).max()
    first = min(int(np.argmax(np.abs(c) > peak * 0.003)) for c in x)
    x = x[:, max(0, first - 8):]
    x = np.array([bands(c, [10, 20, 35, 60], [-60, -30, -6, 0]) for c in np.pad(x, ((0, 0), (0, 4096)))])[:, :x.shape[1]]
    n = x.shape[1]
    f = min(n // 5, 4000)
    x[:, -f:] *= 0.5 + 0.5 * np.cos(np.pi * np.arange(1, f + 1) / f)
    x[:, :8] *= np.arange(8) / 8
    w = np.minimum(1, np.arange(n) / 8) * np.minimum(1, np.arange(n)[::-1] / f)
    x -= x.mean(1, keepdims=True) * w / w.mean()
    x *= 10 ** (-1 / 20) / np.abs(x).max()
    return np.round(x * 32767).astype("<i2")


def wav(x):
    data = x.T.tobytes()
    assert len(data) <= LIMIT, len(data)
    ch = x.shape[0]
    return b"RIFF" + struct.pack("<I", 36 + len(data)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, ch, SR, SR * 2 * ch, 2 * ch, 16) + b"data" + struct.pack("<I", len(data)) + data


if __name__ == "__main__":
    out = sys.argv[1]
    total = 0
    for (folder, name), x in library().items():
        os.makedirs(os.path.join(out, folder), exist_ok=True)
        d = wav(finish(x))
        open(os.path.join(out, folder, name + ".wav"), "wb").write(d)
        total += len(d)
        print(f"{folder}/{name}: {len(d) // 1024} KB", flush=True)
    print(f"{total / 1e6:.1f} MB")
