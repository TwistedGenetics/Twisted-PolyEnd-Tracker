#!/usr/bin/env python3
"""Twisted: the Sample Editor's Akaizer against the Tracker's own live play mode (play_memory_akaizer.cpp, approved by ear), on the same samples
with the same settings, and side against side. Both are the firmware's own code: the editor's through its load, process and apply steps.
  tools/fx/test_akaizer_editor.py [tree]     another tree's effect (v1.22.0, 33a6eb68, must fail)"""
import math
import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TREE = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else ROOT
failed = 0


def check(name, ok, detail=""):
    global failed
    failed += not ok
    print(("ok    " if ok else "FAIL  ") + name + (f"  ({detail})" if detail else ""))


def rd(p):
    d = open(p, "rb").read()
    return struct.unpack(f"<{len(d) // 2}h", d)


def alike(a, b):
    """how far the difference lies below the sound, and the difference in level"""
    m = min(len(a), len(b)) - 200
    a, b = a[200:m], b[200:m]
    aa, bb, ab = sum(x * x for x in a) + 1e-9, sum(x * x for x in b) + 1e-9, sum(x * y for x, y in zip(a, b))
    g = ab / bb
    return 10 * math.log10(aa / (aa - g * ab + 1e-6 * aa)), 10 * math.log10(aa / bb)


with tempfile.TemporaryDirectory() as d:
    for name in ("mtEffect.cpp", "mtEffect.h", "mtDataCopyier.cpp", "mtDataCopyier.h", "mtEffectAkaizer.cpp", "mtEffectAkaizer.h", "akaizerCore.h", "breakCore.h", "sampleTools.h"):
        shutil.copy(os.path.join(TREE, "core/effector", name), d)
    for name in ("VoiceStreamManager.h", "mtStructs.h", "polyassert.h", "AudioStream.h", "core/interfacePopups.h", "fileManager.h", "cr_section_macros.h"):
        os.makedirs(os.path.dirname(os.path.join(d, name)), exist_ok=True)
        open(os.path.join(d, name), "w").write('#include "editor_stub.h"\n')
    open(d + "/mem.cpp", "w").write('#include "editor_stub.h"\nstatic int16_t memory[4 * EDIT_BUFF_SIZE];\nint16_t* externalRamSampleMemoryBegin = memory;\n'
                                    'int16_t* externalRamEffectsBuff = memory + 2 * EDIT_BUFF_SIZE;\n')
    subprocess.check_call(["g++", "-std=gnu++20", "-DPLATFORM_IMX", "-O2", "-w", "-I" + d, "-I" + os.path.join(ROOT, "tools/fx"), d + "/mem.cpp", d + "/mtEffect.cpp", d + "/mtDataCopyier.cpp",
                           d + "/mtEffectAkaizer.cpp", os.path.join(ROOT, "tools/fx/test_akaizer_editor.cpp"), "-o", d + "/editor"])
    # the live player, as run_sample_checks.sh builds it
    s = open(os.path.join(ROOT, "tools/perf/dsp/run_sample_checks.sh")).read()
    build = s[s.index("build() {"):s.index("\n}\n", s.index("build() {")) + 3]
    subprocess.check_call(["bash", "-c", f'ROOT="{ROOT}"; TMP="{d}"; {build} build "$ROOT" "{d}/live"'], stdout=subprocess.DEVNULL)

    def put(name, x):
        open(f"{d}/{name}", "wb").write(struct.pack(f"<{len(x)}h", *[int(round(v)) for v in x]))

    def editor(l, r, stretch, cycle=800, freq=0, semi=0, tune=0, streamed=0, stereo=1, a=0, b=65535):
        put("L", l), put("R", r)
        subprocess.check_call([f"{d}/editor", f"{d}/L", f"{d}/R", f"{d}/oL", f"{d}/oR"] + [str(v) for v in (stretch, cycle, freq, semi, tune, streamed, stereo, a, b)])
        return rd(d + "/oL"), rd(d + "/oR")

    def live(l, r, side, stretch, cycle=800, semi=0):
        put("L", l), put("R", r)
        subprocess.check_call([d + "/live", d + "/v", str(60 + semi), str(int(len(l) * stretch / 100 / 128) + 4), "0", "mode=8", f"len={len(l)}", f"channel={side}", f"akstretch={stretch}",
                               f"akcycle={cycle}"], env=dict(os.environ, TW_SAMPLE_L=d + "/L", TW_SAMPLE_R=d + "/R"))
        return rd(d + "/v")

    def drums(seed, amp=20000, n=30000):
        r = random.Random(seed)
        x = [0.0] * n
        for at, hz, tau, noise in ((0, 60, 2500, .1), (6000, 190, 1200, .7), (11000, 60, 2500, .1), (15000, 7000, 500, 1), (18000, 190, 1200, .7), (24000, 90, 2000, .3)):
            hz *= r.uniform(.8, 1.25)
            for i in range(min(9000, n - at)):
                x[at + i] += math.exp(-i / tau) * ((1 - noise) * math.sin(i * hz * 6.2831853 / 44100) + noise * r.uniform(-1, 1))
        top = max(map(abs, x))
        return [v * amp / top for v in x]

    L, R = drums(1), drums(2)
    settings = [(s, c) for s in (50, 100, 150, 175, 200, 300, 400) for c in (300, 800)] + [(200, 1000), (120, 500), (133, 800), (200, 2000), (25, 1000)]
    worst, level = (999, ""), 0
    for s, c in settings:
        e = editor(L, R, s, c)
        for side in (0, 1):
            a, g = alike(live(L, R, side, s, c), e[side])
            worst, level = min(worst, (a, f"{s} %, cycle {c}, side {side}")), max(level, abs(g))
    check(f"stereo, {len(settings)} settings: what Sample Playback plays, on both sides", worst[0] > 30 and level < .1, f"difference at least {worst[0]:.0f} dB below the sound ({worst[1]}), level within {level:.2f} dB")
    bad = [s for s in range(100, 401, 25) if any(editor(L, [0] * len(L), s)[1])]
    check("what is only on the left stays on the left", not bad, f"crosses over at {bad} %" if bad else "100 to 400 %")
    ok = True
    for s, semi, freq in ((200, 0, 0), (150, 7, 0), (175, -5, 0), (300, 0, 300)):
        e = editor(L, R, s, 800, freq, semi)
        ok &= e[0] == editor(L, L, s, 800, freq, semi, stereo=0)[0] and e[1] == editor(R, R, s, 800, freq, semi, stereo=0)[0]
    check("each side is what it is as a mono sample, sample for sample, with pitch and by hand set frequency too", ok)
    pitched = [alike(live(L, R, 0, s, 800, p), editor(L, R, s, 800, 0, p)[0]) for s, p in ((200, 7), (100, -5), (150, 12))]
    check("with pitch: as live, but for its simpler interpolation", all(a > 15 and abs(g) < 1 for a, g in pitched), ", ".join(f"{a:.0f} dB" for a, _ in pitched))
    check("streamed samples the same", editor(L, R, 200, streamed=1) == editor(L, R, 200))
    check("a mono sample made wide by another effect keeps both sides", editor(L, R, 200, stereo=0) == editor(L, R, 200))
    m = editor(L, L, 200, stereo=0)
    check("mono: both sides alike", m[0] == m[1] and any(m[0]))
    hot = [32767 if v > 0 else -32768 for v in L]
    a, g = alike(live(hot, hot, 0, 200), editor(hot, hot, 200)[0])
    check("full scale: clips as live does", a > 30, f"{a:.0f} dB")
    lo, hi = editor(L, R, 200, a=16384, b=49152)[0], 0
    check("a selection: before and after it nothing changes", list(lo[:7400]) == [round(v) for v in L[:7400]] and list(lo[-7400:]) == [round(v) for v in L[-7400:]] and abs(len(lo) - 1.5 * len(L)) < 5, f"{len(L)} to {len(lo)}")
    # a sample at half the rate, played an octave down: a steady input shows the grains themselves, how many and how deep
    def grains(x, rate):
        x = x[len(x) // 10:-len(x) // 10]
        mid = (max(x) + min(x)) / 2
        return sum(1 for a, b in zip(x, x[1:]) if a < mid <= b) * rate / len(x), min(x) / max(x)
    for cycle in (400, 800, 1500):
        h, f = editor([9000] * 30000, [9000] * 30000, 200, cycle, tune=-12, stereo=0)[0], editor([9000] * 60000, [9000] * 60000, 200, cycle, stereo=0)[0]
        (nh, dh), (nf, df) = grains(h, 22058.8), grains(f, 44117.6)
        check(f"a half-rate import, cycle {cycle}: as many grains a second as at the full rate, as deep", abs(nh - nf) < .04 * nf and abs(dh - df) < .02 and abs(2 * len(h) - len(f)) < 4, f"{nh:.1f} and {nf:.1f}, {dh:.2f} and {df:.2f}")
print(f"akaizer in the Sample Editor: {failed} failed")
sys.exit(bool(failed))
