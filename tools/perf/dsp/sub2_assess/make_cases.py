"""Twisted (Phase 2, TWP-F04): the cases of sub2_bench.cpp, from presets.py (values become knob offsets)."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'sub2_presets'))
import presets as PR  # noqa: E402

import re  # noqa: E402
SRC = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'core', 'synth', 'engines',
                        'Sub2Presets.inc')).read()
T = [(m.group(1), dict(zip(PR.ORDER, map(int, m.group(2).split(',')))))
     for m in re.finditer(r'\{ "([^"]+)", \{ ([-0-9, ]+) \} \}', SRC)]  # the presets as built
CHOICE = {k for k in PR.ORDER if PR.rng(k)[1] - PR.rng(k)[0] < 8}
WORST = dict(SWAVE=1, EVEN=127, ODD=127, SLEVEL=127, SAW=127, PULSE=127, PWM=100, TRI=127, NOISE=127, UOCT=1,
             PENV=24, PDEC=80, GLIDE=60, PORTA=2, SPLIT=60, RES=127, ENV=40, DRIVE=127, CRUSH=60, TONE=90,
             LSHAPE=1, LDEPTH=30, LRATE=90)
cases = [(n, i, {}) for i, (n, _) in enumerate(T)]
cases += [(f'worst: {d} drive, all on', 0, dict(WORST, DTYPE=t)) for t, d in ((0, 'Soft'), (1, 'Warm'), (2, 'Hard'),
                                                                               (3, 'Fold'), (4, 'Rect'))]
cases += [('worst: Fold, post VCA', 0, dict(WORST, DTYPE=3, DPOS=1))]
print('static const Case kCases[] = {')
for name, pi, vals in cases:
    base = T[pi][1]
    ids, vs = [0], [float(pi)]
    for k, v in vals.items():
        ids.append(PR.ORDER.index(k) + 1)
        vs.append(float(v + 1 if k in CHOICE else v - base[k]))
    print(f'  {{ "{name}", {len(ids)}, {{ {", ".join(map(str, ids))} }}, {{ {", ".join(f"{x}f" for x in vs)} }}, 60 }},')
print('};')
