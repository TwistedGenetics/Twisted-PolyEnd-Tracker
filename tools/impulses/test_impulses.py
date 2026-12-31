#!/usr/bin/env python3
"""Twisted (TG-154): checks the impulse responses in tools/impulses/Impulse Responses: format, size, level, ends, that no two are alike, that
rooms and halls decay as they should and gates close, and that they are what make_impulses.py makes."""
import os
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import make_impulses as M  # noqa: E402

failed = 0


def check(name, ok, detail=""):
    global failed
    failed += not ok
    print(("ok    " if ok else "FAIL  ") + name + (f"  ({detail})" if detail else ""))


def read(path):
    d = open(path, "rb").read()
    fmt = struct.unpack_from("<HHIIHH", d, 20)
    ok = d[:4] == b"RIFF" and d[8:16] == b"WAVEfmt " and d[36:40] == b"data" and fmt[0] == 1 and fmt[2] == 44100 and fmt[5] == 16 and struct.unpack_from("<I", d, 40)[0] == len(d) - 44
    return np.frombuffer(d[44:], "<i2").reshape(-1, fmt[1]).T.astype(float) / 32768, ok, len(d)


def rt(x):  # Schroeder: from -5 to -25 dB, times three
    e = np.cumsum((x ** 2).sum(0)[::-1])[::-1]
    d = 10 * np.log10(e / e[0] + 1e-12)
    return 3 * (np.argmax(d < -25) - np.argmax(d < -5)) / 44100


def db(v):
    return 20 * np.log10(v + 1e-9)


root = os.path.join(HERE, "Impulse Responses")
files = {(os.path.basename(d), f[:-4]): read(os.path.join(d, f)) for d, _, fs in os.walk(root) for f in fs if f.endswith(".wav")}
x = {k: v[0] for k, v in files.items()}
check(f"{len(files)} files: 16 bit, 44.1 kHz, within 232 KB", len(files) >= 50 and all(ok and n <= 232 * 1024 for _, ok, n in files.values()))
check("peak at -1 dBFS", all(abs(db(np.abs(v).max()) + 1) < .02 for v in x.values()))
check("they start at once and end in silence", all(np.argmax(np.abs(v).max(0) > .002) < 60 and np.abs(v[:, -20:]).max() < 2e-3 for v in x.values()),
      str([k[1] for k, v in x.items() if not (np.argmax(np.abs(v).max(0) > .002) < 60 and np.abs(v[:, -20:]).max() < 2e-3)]))
check("no DC", all(abs(v.mean()) < 2e-4 for v in x.values()))
check("names fit the screen", all(len(k[1]) <= 28 and len(k[0]) <= 28 for k in x), max((k[1] for k in x), key=len))


def shape(v):  # level over frequency and over time
    m = v.sum(0)
    f = np.abs(np.fft.rfft(m, 1 << 17)) ** 2
    e = np.geomspace(60, 16000, 25) / 44100 * (1 << 17)
    s = [10 * np.log10(f[int(a):int(b)].mean() + 1e-9) for a, b in zip(e, e[1:])]
    p = np.pad((v ** 2).sum(0), (0, M.X))[:44100].reshape(-1, 2205).mean(1)
    return np.concatenate([np.array(s) - np.mean(s), .5 * (10 * np.log10(p / p.max() + 1e-6))])


sh = {k: shape(v) for k, v in x.items()}
near = min((np.sqrt(np.mean((sh[a] - sh[b]) ** 2)), a[1], b[1]) for a in sh for b in sh if a < b)
check("no two are alike", near[0] > 1.5, f"nearest: {near[1]} and {near[2]}, {near[0]:.1f} dB apart")
want = {"Small Hall": 1.1, "Concert Hall": 1.8, "Stone Chapel": 1.8, "Bright Hall": 1.5, "Swimming Baths": 2.0}
got = {n: rt(v) for (f, n), v in x.items() if n in want}  # a shortened tail measures a little shorter
check("halls decay as long as they should", all(.45 * want[n] < t < 1.25 * want[n] for n, t in got.items()), ", ".join(f"{n} {t:.2f} s" for n, t in got.items()))
rooms = {n: rt(v) for (f, n), v in x.items() if f.startswith("01")}
check("rooms are rooms: a booth shorter than a bedroom, a bedroom than a stairwell", rooms["Vocal Booth"] < rooms["Bedroom Studio"] < rooms["Drum Room"] < rooms["Stairwell"], ", ".join(f"{n} {t:.2f}" for n, t in rooms.items()))
lv = lambda v, a, b: db(np.sqrt(np.mean(v[:, int(a * 44100):int(b * 44100)] ** 2)))
g = x["05 Gated and Reverse", "Gated 200 ms"]
check("a gate is open, then shut", abs(lv(g, .02, .06) - lv(g, .14, .18)) < 3 and lv(g, .255, .27) < lv(g, .1, .18) - 30)
r = x["05 Gated and Reverse", "Reverse 500 ms"]
check("reverse: it swells", lv(r, .4, .48) > lv(r, .05, .13) + 15)
s = x["04 Springs", "Dub Spring (Long)"].sum(0)
f = np.abs(np.fft.rfft(s)) ** 2
fr = np.fft.rfftfreq(len(s), 1 / 44100)
check("a spring passes nothing above its limit", 10 * np.log10(f[fr > 5000].sum() / f.sum()) < -35)
wide = [k[1] for k, v in x.items() if len(v) == 2 and (k[0].startswith("02") or k[0].startswith("03")) and abs(np.corrcoef(v[0], v[1])[0, 1]) > .5]
check("halls and plates are wide", not wide, str(wide))
if "--same" in sys.argv:
    made = {k: M.finish(v) for k, v in M.library().items()}
    check("the files are what make_impulses.py makes", made.keys() == x.keys() and all(np.abs(np.round(x[k] * 32768) - made[k]).max() <= 2 for k in made))
print(f"impulse responses: {failed} failed")
sys.exit(bool(failed))
