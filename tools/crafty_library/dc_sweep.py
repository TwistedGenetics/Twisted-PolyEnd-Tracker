#!/usr/bin/env python3
# Twisted (TWP-F03, review: investigate CRAFTY's DC). DC of CRAFTY's output, from INIT, for every oscillator modifier
# (OSC MOD MODE) and B mode at amounts 0..127 on a saw, a sine and a square, and for every wavetable position of every
# factory bank without a modifier. One note (48), 1 s; DC = the mean over 0.1 .. 1.0 s.
#   python3 tools/crafty_library/dc_sweep.py <tools bin dir> <work dir>
import os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from crlib import Tools, render, load, SR

T = Tools(sys.argv[1])
work = sys.argv[2]
amts = [0, 16, 32, 48, 64, 80, 96, 112, 127]
ps, meta = [], []
for wave in (127, 0, 96):  # saw, sine, square (ANALOGUE)
    for m in T.labels('MOD MODE OSC'):
        for a in amts:
            b = T.preset(0)
            b[12 + T.id('WAVE 1')] = wave
            b[12 + T.id('MOD MODE OSC')] = T.label_value('MOD MODE OSC', m)
            b[12 + T.id('OSC MOD')] = a
            ps.append(b); meta.append(('OSC MOD', m, wave, a))
    for m in T.labels('B MODE'):
        for a in amts:
            b = T.preset(0)
            b[12 + T.id('WAVE 1')] = wave; b[12 + T.id('WAVE 2')] = wave; b[12 + T.id('MIX OSC')] = 127
            b[12 + T.id('B MODE')] = T.label_value('B MODE', m)
            b[12 + T.id('B MOD')] = a
            ps.append(b); meta.append(('B MODE', m, wave, a))
for bank in T.labels('BANK 2')[:9]:
    for w in range(0, 128, 8):
        b = T.preset(0)
        b[12 + T.id('MIX OSC')] = 127
        b[12 + T.id('BANK 2')] = T.label_value('BANK 2', bank)
        b[12 + T.id('WAVE 2')] = w
        ps.append(b); meta.append(('WAVE', bank, w, 0))
render(T, ps, [(i, 48, 100, 345, 380, f"s{i}.f32") for i in range(len(ps))], work)
worst = {}
for i, key in enumerate(meta):
    v = abs(float(np.mean(load(work, f"s{i}.f32").mean(axis=1)[int(0.1 * SR):int(1.0 * SR)])))
    k = key[:2]
    worst[k] = max(worst.get(k, 0.0), v)
for k, v in sorted(worst.items(), key=lambda kv: (kv[0][0], -kv[1])):
    print(f"{k[0]:8s} {k[1]:12s} worst |DC| {v:.3f}")
