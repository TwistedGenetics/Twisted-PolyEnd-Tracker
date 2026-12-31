#!/usr/bin/env python3
"""Twisted (TG-154): every impulse response through both reverbs, at their default settings: a drum hit must come out at a sensible level, with
a tail, without an offset and without noise after the end."""
import contextlib
import math
import os
import sys

import numpy as np

src = open("tools/fx/test_effects.py").read().split("# --- D3")[0]
with contextlib.redirect_stdout(None):
    exec(src)  # Plugin
sys.path.insert(0, "tools/impulses")
rng = np.random.default_rng(1)
t = np.arange(44100 * 3)
hit = (9000 * np.exp(-t / 1500.) * (np.sin(t * .03) + .6 * rng.standard_normal(len(t)))).clip(-32767, 32767).astype(int)
hit[6000:] = 0
bad = 0
root = "tools/impulses/Impulse Responses"
P = [(Plugin("editor-fx-sdk/effects/convolution_reverb.c", 376832), 0, []), (Plugin("editor-fx-sdk/effects/long_reverb.c", 378880), 1, [0])]
low, high = 99, -99
for d, _, fs in sorted(os.walk(root)):
    for f in sorted(fs):
        x = np.frombuffer(open(os.path.join(d, f), "rb").read()[44:], "<i2")
        ch = open(os.path.join(d, f), "rb").read(24)[22]
        for p, long_one, more in P:
            p.sample = [x.reshape(-1, ch)[:, c].tolist() for c in range(ch)]
            y = np.array(p.run([1, 100, 0, 100, 20000] + more, [hit.tolist(), hit.tolist()]))
            level = 20 * math.log10(np.sqrt(np.mean(y.astype(float) ** 2)) / np.sqrt(np.mean(hit.astype(float) ** 2)) + 1e-9)
            low, high = min(low, level), max(high, level)
            clip = int(np.sum(np.abs(y) >= 32767))
            ok = -14 < level < (6 if long_one else 14) and clip < 40 and abs(y.mean()) < 3 and np.abs(y[:, 44100 * 5 // 2:]).max() <= 2
            if not ok:
                bad += 1
                print(f"FAIL  {f} with {'Long' if long_one else 'Convolution'} Reverb: {level:.1f} dB, {clip} clipped, end {np.abs(y[:, 110250:]).max()}")
print(f"impulse responses with both reverbs: levels {low:+.1f} to {high:+.1f} dB, {bad} failed")
sys.exit(bool(bad))
