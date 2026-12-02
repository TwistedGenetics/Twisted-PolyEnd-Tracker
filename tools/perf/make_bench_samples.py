#!/usr/bin/env python3
"""Twisted Performance Recovery Programme - deterministic benchmark samples.

Writes the WAV files the B01-B16 benchmark projects use, byte-identical on every
machine (fixed formulas, fixed pseudo-random seed, standard-library only), plus
MANIFEST.sha256. Copy the output folder to /PerfBench/Samples on the SD card.

    python3 tools/perf/make_bench_samples.py <output folder>

The generated audio is test material only (tones, noise bursts, sweeps).
"""
import hashlib
import math
import os
import struct
import sys
import wave

RATE = 44100


class Lcg:
    """Small fixed PRNG so the noise is the same everywhere."""

    def __init__(self, seed):
        self.state = seed & 0xFFFFFFFF

    def next(self):
        self.state = (1664525 * self.state + 1013904223) & 0xFFFFFFFF
        return self.state

    def bipolar(self):
        return (self.next() / 0x80000000) - 1.0


def write_wav(path, frames_l, frames_r=None):
    channels = 1 if frames_r is None else 2
    with wave.open(path, "wb") as w:
        w.setnchannels(channels)
        w.setsampwidth(2)
        w.setframerate(RATE)
        data = bytearray()
        for i in range(len(frames_l)):
            data += struct.pack("<h", clip(frames_l[i]))
            if frames_r is not None:
                data += struct.pack("<h", clip(frames_r[i]))
        w.writeframes(bytes(data))


def clip(x):
    return max(-32767, min(32767, int(round(x * 32767))))


def tone(seconds, freq, decay=0.0, harmonics=1, seed=None, noise=0.0):
    n = int(seconds * RATE)
    rng = Lcg(seed) if seed is not None else None
    out = []
    for i in range(n):
        t = i / RATE
        env = math.exp(-decay * t) if decay > 0 else 1.0
        v = 0.0
        for h in range(1, harmonics + 1):
            v += math.sin(2 * math.pi * freq * h * t) / h
        v = v / max(1, harmonics) * 0.8
        if rng is not None:
            v += noise * rng.bipolar()
        out.append(v * env * 0.7)
    return out


def sweep(seconds, f0, f1, seed):
    n = int(seconds * RATE)
    rng = Lcg(seed)
    out_l, out_r = [], []
    phase = 0.0
    for i in range(n):
        f = f0 * (f1 / f0) ** (i / n)
        phase += 2 * math.pi * f / RATE
        bed = 0.15 * rng.bipolar()
        out_l.append(0.5 * math.sin(phase) + bed)
        out_r.append(0.5 * math.sin(phase * 1.003) - bed)
    return out_l, out_r


def break_loop(bars, bpm, seed):
    """A drum-like loop: kick / snare / hat bursts on a 16-step grid."""
    step = 60.0 / bpm / 4
    n = int(bars * 16 * step * RATE)
    rng = Lcg(seed)
    out = [0.0] * n
    for s in range(bars * 16):
        start = int(s * step * RATE)
        kind = s % 16
        if kind in (0, 10):
            seg = tone(0.25, 55, decay=14)
        elif kind in (4, 12):
            seg = tone(0.18, 190, decay=20, seed=rng.next(), noise=0.6)
        else:
            seg = tone(0.05, 8000, decay=60, seed=rng.next(), noise=0.9)
        for i, v in enumerate(seg):
            if start + i < n:
                out[start + i] += v
    return out


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    files = []

    def add(name, left, right=None):
        path = os.path.join(out, name)
        write_wav(path, left, right)
        files.append(name)

    notes = [55.0, 65.41, 73.42, 82.41, 98.0, 110.0, 130.81, 146.83]
    # Resident (RAM) samples
    for i, f in enumerate(notes):
        add(f"R_MONO_{i + 1:02d}.wav", tone(0.5, f, decay=4, harmonics=4))
    for i, f in enumerate(notes):
        l = tone(2.0, f, decay=1, harmonics=6)
        r = tone(2.0, f * 1.005, decay=1, harmonics=6)
        add(f"R_STEREO_{i + 1:02d}.wav", l, r)
    add("R_BREAK_170.wav", break_loop(2, 170, seed=170))
    # Streaming samples: 60 s stereo each (load with Mem: [S] in the sample importer)
    for i in range(8):
        l, r = sweep(60.0, 40.0 * (i + 1), 4000.0 + 500 * i, seed=1000 + i)
        add(f"S_STEREO_{i + 1:02d}.wav", l, r)

    # Loopback / dropout test: 60 s, 1 kHz sine at -12 dBFS, both channels, phase
    # continuous, so any gap or repeat in a recording of the output can be found
    n = 60 * RATE
    sine = [0.25 * math.sin(2 * math.pi * 1000.0 * i / RATE) for i in range(n)]
    add("S_SINE_1K.wav", sine, sine)

    with open(os.path.join(out, "MANIFEST.sha256"), "w") as m:
        for name in files:
            with open(os.path.join(out, name), "rb") as fh:
                m.write(f"{hashlib.sha256(fh.read()).hexdigest()}  {name}\n")
    print(f"wrote {len(files)} files and MANIFEST.sha256 to {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
