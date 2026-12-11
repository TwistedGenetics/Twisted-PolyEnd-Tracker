#!/usr/bin/env python3
# Twisted (TWP-F03): audio checks of CRAFTY Mutate's results. mutate_test writes every library preset mutated at 25,
# 50 and 100 % (default groups); each is rendered with Crafty Synth's own engine and checked for what a mutation must
# never do: non-finite output, clipping (VOLUME is never mutated, so the level is not re-trimmed), a note that does
# not end (release, delay feedback or reverb), runaway level (resonance), large DC.
#   python3 tools/crafty_library/mutate_audio.py <tools bin dir> <mutated.bin> <manifest.json> <work dir>
import json, os, sys
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from crlib import Tools, render, load, SR
import validate as V

bindir, mutated, manifest, work = sys.argv[1:5]
T = Tools(bindir)
M = json.load(open(manifest))
data = open(mutated, 'rb').read()
patches = [bytearray(data[i:i + 128]) for i in range(0, len(data), 128)]
amounts = [25, 50, 100]
render(T, patches, [(i, 48, 100, V.HELD_BLOCKS, V.TOTAL_BLOCKS, f"m{i}.f32") for i in range(len(patches))], work)
stats = {a: dict(n=0, nonfinite=0, clip=0, peak_over_m1=0, tail=0, growth=0, dc=0, peaks=[]) for a in amounts}
worst = []
for i in range(len(patches)):
    a = amounts[i % 3]
    cat = M[i // 3]['category']
    x = load(work, f"m{i}.f32")
    s = stats[a]
    s['n'] += 1
    if not np.all(np.isfinite(x)):
        s['nonfinite'] += 1
        continue
    mono = x.mean(axis=1)
    pk = V.db(np.max(np.abs(x)))
    s['peaks'].append(pk)
    s['clip'] += pk > 0.0
    s['peak_over_m1'] += pk > -1.0
    t = V.tail_time(mono)
    long_ok = cat.startswith(('Pads', 'Experimental'))
    if t is None or t > (5.0 if long_ok else 3.5):
        s['tail'] += 1
        worst.append((a, M[i // 3]['name'], 'tail', t))
    g = V.db(V.rms(V.seg(mono, V.HELD - 0.25, V.HELD))) - V.db(V.rms(V.seg(mono, 0.4, 0.8)))
    if g > V.GROWTH_LIMIT and not long_ok:
        s['growth'] += 1
        worst.append((a, M[i // 3]['name'], 'growth', round(g, 1)))
    if abs(np.mean(V.seg(mono, 0.1, V.HELD))) > V.DC_LIMIT:
        s['dc'] += 1
print(f"mutated library presets rendered: {len(patches)} (each library preset at 25, 50 and 100 %, default groups)")
for a in amounts:
    s = stats[a]
    p = np.array(s['peaks'])
    print(f"  {a:3d} %: {s['n']} renders; non-finite {s['nonfinite']}; peak > 0 dBFS {s['clip']}, > -1 dBFS "
          f"{s['peak_over_m1']} (peak median {np.median(p):.1f}, max {p.max():.1f} dBFS); note does not end {s['tail']}; "
          f"level grows {s['growth']}; DC over {V.DC_LIMIT} {s['dc']}")
for w in worst[:12]:
    print("   ", w)
