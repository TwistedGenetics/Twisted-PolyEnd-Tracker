#!/usr/bin/env python3
# Twisted (TWP-F03, review: restrict DC-prone mutations and verify the full range). mutate_test's DC sweep: every
# factory and library preset, then its Mutate results at 1, 5, 10 .. 100 % with the default groups and with every
# group open. Each is rendered (one note, 1 s) and its DC compared with the original's: a result may not have more
# DC than the larger of 1.1 x the original's and 0.1 (-20 dBFS), plus 0.003 for measurement; how many go past the
# library's own limit (0.02) is reported.
#   python3 tools/crafty_library/mutate_dc.py <tools bin dir> <sweep.bin> <work dir> [--guarded]
# --guarded (review of f6e931a): <sweep.bin> is mutate_test's guarded sweep (each result went through the page's DC
# check). Every result must have no more DC than the larger of its original's and 0.02 (no measurement allowance:
# the check measures this way), and the check's own figures (<sweep.bin>.dc) must agree with this measurement.
import os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from crlib import Tools, render, load, SR

bindir, sweep, work = sys.argv[1:4]
guarded = '--guarded' in sys.argv[4:]
T = Tools(bindir)
data = open(sweep, 'rb').read()
P = [bytearray(data[i:i + 128]) for i in range(0, len(data), 128)]
per = 1 + 2 * 12
amounts = [1, 5, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100]
render(T, P, [(i, 48, 100, 345, 380, f"d{i}.f32") for i in range(len(P))], work)
dc = [float(np.mean(load(work, f"d{i}.f32").mean(axis=1)[int(0.1 * SR):int(1.0 * SR)])) for i in range(len(P))]
worse = {}
hard = []
dist = {t: 0 for t in (0.02, 0.05, 0.1)}
n = len(P) // per
for p in range(n):
    base = abs(dc[p * per])
    allowed = max(1.1 * base, 0.02) + 0.003
    for g in range(2):
        for k, a in enumerate(amounts):
            v = abs(dc[p * per + 1 + g * 12 + k])
            for t in dist:
                dist[t] += v > t and v > 1.1 * base + 0.003
            if v > allowed:
                worse.setdefault(('default' if g == 0 else 'all', a), []).append((p, round(base, 3), round(v, 3)))
            if v > max(1.1 * base, 0.1) + 0.003:
                hard.append((p, round(base, 3), round(v, 3)))
print(f"parts {n}; results {n * 24}")
print("results whose DC rose past its original's (x1.1) and past 0.02 / 0.05 / 0.1: "
      + ' / '.join(str(dist[t]) for t in (0.02, 0.05, 0.1)))
for g in ('default', 'all'):
    print(f"  past max(1.1 x original, 0.02), {g} groups: " + ', '.join(f"{a}%: {len(worse.get((g, a), []))}" for a in amounts))
print("  worst (part, original DC, result DC):", sorted((x for v in worse.values() for x in v), key=lambda t: -t[2])[:6])
print(f"hard limit, no result past max(1.1 x original, 0.1): {'PASS' if not hard else 'FAIL ' + str(hard[:5])}")
if not guarded:
    sys.exit(1 if hard else 0)
cdc = np.fromfile(sweep + '.dc', dtype=np.float32).astype(np.float64)
agree = float(np.max(np.abs(cdc - np.array(dc))))
over = [(p, round(abs(dc[p * per]), 4), round(abs(dc[p * per + k]), 4)) for p in range(n) for k in range(1, per)
        if abs(dc[p * per + k]) > max(abs(dc[p * per]), 0.02) + 1e-5]
print(f"guarded: the check's DC and this measurement differ by at most {agree:.2e}")
print(f"guarded: no result past max(original, 0.02): {'PASS' if not over else 'FAIL ' + str(len(over)) + ' ' + str(over[:5])}")
sys.exit(1 if hard or over or agree > 1e-4 else 0)
