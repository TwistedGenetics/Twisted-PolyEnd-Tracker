#!/usr/bin/env python3
"""Compares each synth port with the MPC Sample's own plugin, preset by preset.
    python3 test/test_synths.py --kit <tracker-ce>/synth-plugin-sdk --mpc-kit <mpc-plugin-builder-sdk> --mpc rollers=<Rollers_Bass>/mpc-sample/Rollers/src/Rollers.cpp"""
import argparse, ctypes as C, glob, json, math, os, subprocess, sys, tempfile
import numpy as np
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, HERE + "/tools"); import build_synths as B
a = argparse.ArgumentParser(); a.add_argument("--kit", required=True); a.add_argument("--mpc-kit", required=True); a.add_argument("--mpc", action="append", default=[]); a.add_argument("--wav"); a = a.parse_args()
work, failed = tempfile.mkdtemp(), 0
def check(n, ok, d=""):
    global failed; failed += not ok; print(f"{'ok  ' if ok else 'FAIL'}  {n}{'  (' + d + ')' if d else ''}")
def so(out, args): subprocess.check_call(["g++", "-std=gnu++17", "-O2", "-w", "-shared", "-fPIC", *args, "-o", f"{work}/{out}.so"]); return f"{work}/{out}.so"
F = a.mpc_kit + "/framework"
H = C.CDLL(so("host", [f"-I{F}", f"-I{a.kit}/include/psyn", HERE + "/test/synth_host.cpp", "-ldl"])); H.port_text.restype = H.port_name.restype = C.c_char_p; H.port_text.argtypes = [C.c_int, C.c_float]; H.port_set.argtypes = [C.c_int, C.c_float]
P = lambda x: x.ctypes.data_as(C.c_void_p); db = lambda x: 10 * math.log10(float(np.mean(np.square(x, dtype=np.float64))) + 1e-16)
def run(f, ev, blocks, bpm=174., lead=()):
    e = np.array(sorted(ev, key=lambda q: q[0]), np.int32).reshape(-1, 4); o = np.zeros(blocks * 128, np.float32); f(*lead, P(e), len(e), P(o), blocks, C.c_float(bpm)); return o
port = lambda ev, n, bpm=174.: run(H.port_run, ev, n, bpm)
for item in a.mpc:
    synth, src = item.split("=")
    ref = so(synth + "_mpc", [f"-I{F}", src, *glob.glob(F + "/*.cpp")]); mine = so(synth, [*B.includes(synth), f"-I{a.kit}/include/psyn", f"{HERE}/{synth}/{synth}.cpp"])
    n = H.port_open(mine.encode()); params, pages = n // 100, n % 100; H.mpc_open(ref.encode()); presets = json.load(open(f"{HERE}/{synth}/presets.json"))
    check(f"{synth}: {params} controls, each on one of {pages} pages", n > 0 and pages <= 6 and all(len(v) == params for v in presets.values()), str(n))
    info = [];
    for i in range(params): q = (C.c_float * 4)(); H.port_desc(i, q); info.append(list(q))
    def load(v):
        for i, x in enumerate(v): H.port_set(i, x)
        H.port_new()
    check(f"{synth}: every preset value is within its control's range", all(q[1] <= x <= q[2] and (not q[3] or x == int(x)) for v in presets.values() for x, q in zip(v, info)))
    bad = [(H.port_name(i), x) for i, q in enumerate(info) for x in np.linspace(q[1], q[2], 40) if H.port_text(i, float(round(x) if q[3] else x)) == b"BAD"]; check(f"{synth}: every value has a text", not bad, str(bad[:3]))
    ev = [(10, 0x90, 33, 110), (90, 0x80, 33, 0), (120, 0x90, 40, 70), (150, 0x90, 45, 120), (200, 0x80, 45, 0), (260, 0x80, 40, 0), (330, 0x90, 28, 127), (360, 0xE0, 0, 100), (400, 0xE0, 0, 64), (420, 0xB0, 1, 90), (500, 0x80, 28, 0), (520, 0x90, 36, 100), (522, 0x80, 36, 0), (524, 0x90, 36, 100), (560, 0x80, 36, 0)]
    apart = [q for i, n_ in enumerate((33, 45, 40, 28)) for q in ((10 + 240 * i, 0x90, n_, 100), (60 + 240 * i, 0x80, n_, 0))]
    rows, wav = [], []
    for k, (name, v) in enumerate(presets.items()):
        poly = [H.port_name(i) for i in range(params)].index(b'Play Mode'); e_ = apart if v[poly] == 2 else ev  # in Poly each note has a voice of its own: one at a time here
        load(v); mineA = port(e_, 1000); r = run(H.mpc_run, e_, 1000, lead=(k,)); rows.append((db(mineA - r) - db(r), name, db(mineA), np.abs(mineA).max())); wav.append(mineA)
    worst = max(rows); check(f"{synth}: all {len(rows)} presets sound as on the MPC: overlapping notes, slides, bend, wheel", worst[0] < -40, f"furthest: {worst[1]}, difference {worst[0]:.0f} dB; median {sorted(rows)[len(rows) // 2][0]:.0f} dB")
    if worst[0] >= -40: print(sorted(rows)[::-1][:12])
    check(f"{synth}: levels", all(q[3] <= .98 and -40 < q[2] < -5 for q in rows), f"{min(q[2] for q in rows):.0f} to {max(q[2] for q in rows):.0f} dB")
    load(presets[next(iter(presets))]); port([(0, 0x90, 40, 100)], 100); on = H.port_active(); port([(0, 0x80, 40, 0)], 1500); check(f"{synth}: held note is on, released note ends", on == 3 and H.port_active() == 0)
    port([(0, 0x90, 40, 100), (5, 0xB0, 123, 0)], 1500); check(f"{synth}: all notes off", H.port_active() == 0)
    x = port([], 50); check(f"{synth}: silent when idle", not x.any())
    rng = np.random.default_rng(1); peak = 0
    for _ in range(150):
        load([rng.choice([q[1], q[2]]) if rng.random() < .3 else (int(rng.integers(q[1], q[2] + 1)) if q[3] else rng.uniform(q[1], q[2])) for q in info]); y = port([(0, 0x90, int(rng.integers(0, 128)), 127), (60, 0x90, int(rng.integers(0, 128)), 80), (100, 0xE0, 127, 127)], 200, float(rng.choice([30, 174, 400]))); peak = max(peak, 9 if not np.isfinite(y).all() else np.abs(y).max())
    check(f"{synth}: 150 random sounds with extreme settings stay under full level", peak <= .9701, f"{peak:.3f}")
    if a.wav:
        import wave
        w = wave.open(f"{a.wav}/{synth}.wav", "wb"); w.setparams((1, 2, 44100, 0, "NONE", "")); w.writeframes((np.concatenate(wav) * 32767).astype("<i2").tobytes()); w.close()
print(f"\n{failed} failed"); sys.exit(bool(failed))
