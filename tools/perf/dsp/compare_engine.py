#!/usr/bin/env python3
"""Twisted Performance Recovery Programme - deterministic DSP comparison (host).

    python3 compare_engine.py <engine> <baseline render binary> <candidate render binary> [--out report.txt]

Renders the same notes and settings with two builds of one synth engine (see
render_engine.cpp) and compares the output sample by sample. For every case it reports
the number of samples that differ, the largest difference and the RMS difference in
dBFS. Verdict BIT-EXACT only if no sample differs in any case.

The renders run on the build machine (x86, strict IEEE float, no fused multiply-add).
They prove that the two versions compute the same thing; they say nothing about speed.
"""
import array
import math
import os
import subprocess
import sys
import tempfile

# engine -> list of (label, extra "id=value" settings); every case is rendered for the
# notes and velocities below. Parameter ids are the engine's own (PRESET is 0).
NOTES = (24, 60, 96)        # C1, C4, C7
EXTREME_NOTES = (0, 127)
VELOCITIES = (1, 64, 127)
HELD, RELEASED = 300, 100   # blocks of 128 samples: 0.87 s held, 0.29 s released


def juno_cases():
    cases = []
    for preset in range(17):
        for chorus, name in ((0, "preset chorus"), (2, "chorus I"), (3, "chorus II"), (4, "chorus I+II")):
            settings = [f"0={preset}"] + ([f"27={chorus}"] if chorus else [])
            cases.append((f"preset {preset:2d}, {name}", settings))
    return cases


def reese_cases():
    cases = []
    for preset in range(10):
        cases.append((f"preset {preset}", [f"0={preset}"]))
        for dtype, name in enumerate(("soft", "hard", "fold", "crush")):
            for amount in (0.05, 0.37, 1.0):
                cases.append((f"preset {preset}, {name} {amount}", [f"0={preset}", f"27={dtype}", f"28={amount}"]))
    return cases


def sub_cases():
    cases = []
    for preset in range(13):
        cases.append((f"preset {preset}", [f"0={preset}"]))
        for dtype in (1, 2, 3, 4):          # drive type knob: soft, hard, fold, full-wave
            for drive in (20, 70, 128):     # drive knob
                cases.append((f"preset {preset}, drive type {dtype}, drive {drive}",
                              [f"0={preset}", f"14={dtype}", f"13={drive}"]))
    return cases


def crafty_cases():
    # Parameter id = CRAFTY patch index + 1. Choice knobs: 0 keeps the preset's value, n picks choice n-1.
    # 8 = oscillator modifier (16 modes), 4 = its amount, 65 = filter type (12), 13 = cutoff, 14 = resonance.
    cases = []
    for preset in range(64):
        cases.append((f"preset {preset:2d}", [f"0={preset}"]))
    for preset in (0, 9, 18, 27, 36, 45, 54, 63):
        for ftype in range(12):
            for res in (0, 60):
                cases.append((f"preset {preset:2d}, filter {ftype:2d}, resonance +{res}",
                              [f"0={preset}", f"65={ftype + 1}", f"14={res}"]))
        for om in range(16):
            for amt in (0, 50, 127):
                cases.append((f"preset {preset:2d}, modifier {om:2d}, amount +{amt}",
                              [f"0={preset}", f"8={om + 1}", f"4={amt}"]))
    return cases


ENGINES = {"juno": juno_cases, "reese": reese_cases, "sub": sub_cases, "crafty": crafty_cases}
# (label, settings, seconds held, note)
LONG = {
    "juno": [("30 s, chorus I+II", ["0=0", "27=4"], 30, 60), ("30 s, chorus I", ["0=0", "27=2"], 30, 60),
             ("10 min, chorus I", ["0=0", "27=2"], 600, 60), ("10 min, chorus II", ["0=0", "27=3"], 600, 48),
             ("10 min, chorus I+II", ["0=0", "27=4"], 600, 72),
             ("lowest note, chorus I+II", ["0=0", "27=4"], 10, 0), ("highest note, chorus I+II", ["0=0", "27=4"], 10, 127),
             ("chorus mode switched every 3 blocks", ["0=0", "auto=27,1,4,3,11,int"], 60, 60),
             ("chorus mode and preset switched", ["auto=27,1,4,5,12,int", "auto=0,0,16,40,13,int"], 60, 60)],
    "sub": [("fold, drive automated every block", ["0=0", "14=3", "auto=13,1,128,1,41,int"], 60, 36),
            ("drive type and drive automated", ["0=0", "auto=14,1,4,2,42,int", "auto=13,1,128,1,43,int"], 120, 36),
            ("fold, drive, crush and preset automated", ["14=3", "auto=13,1,128,1,44,int", "auto=15,1,128,7,45,int", "auto=0,0,12,60,46,int"], 120, 48),
            ("10 min, fold, full drive", ["0=0", "14=3", "13=128"], 600, 36)],
    "crafty": [("ladder filter, cutoff and resonance automated", ["0=0", "65=2", "auto=13,-60,60,1,51,int", "auto=14,0,100,3,52,int"], 60, 48),
               ("303 filter, cutoff automated every block", ["0=5", "65=4", "auto=13,-60,60,1,53,int"], 60, 36),
               ("filter type switched every 7 blocks", ["0=9", "auto=65,1,12,7,54,int"], 60, 48),
               ("LO-FI modifier, amount automated every block", ["0=0", "8=15", "auto=4,0,127,1,55,int"], 60, 48),
               ("modifier, amount and preset automated", ["auto=8,1,16,5,56,int", "auto=4,0,127,2,57,int", "auto=0,0,63,40,58,int"], 120, 60),
               ("10 min, ladder filter", ["0=0", "65=2", "14=40"], 600, 36)],
    "reese": [("distortion amount automated every block, soft", ["0=0", "27=0", "auto=28,0,1,1,21"], 60, 36),
              ("amount automated every block, hard", ["0=0", "27=1", "auto=28,0,1,1,22"], 60, 36),
              ("amount automated every block, fold", ["0=0", "27=2", "auto=28,0,1,1,23"], 60, 36),
              ("amount automated every block, crush", ["0=0", "27=3", "auto=28,0,1,1,24"], 60, 36),
              ("type and amount automated every block", ["0=0", "auto=27,0,3,1,25,int", "auto=28,0,1,1,26"], 120, 48),
              ("type every 2 blocks, amount every 3, preset every 50", ["auto=27,0,3,2,27,int", "auto=28,0,1,3,28", "auto=0,0,9,50,29,int"], 120, 60),
              ("amount stepping through zero (off and on)", ["0=3", "27=3", "auto=28,-0.5,0.5,1,30"], 60, 36),
              ("10 min, crush 1.0", ["0=0", "27=3", "28=1.0"], 600, 36)],
}


def render(binary, path, note, vel, held, released, settings):
    subprocess.run([binary, path, str(note), str(vel), str(held), str(released)] + settings, check=True)
    a = array.array("f")
    with open(path, "rb") as fh:
        a.frombytes(fh.read())
    return a


def compare(a, b):
    if len(a) != len(b):
        return {"n": len(a), "differ": max(len(a), len(b)), "max": float("inf"), "rms_db": 0.0, "peak": 0.0}
    differ = 0
    worst = 0.0
    acc = 0.0
    peak = 0.0
    for x, y in zip(a, b):
        if x != y:
            differ += 1
            d = abs(x - y)
            worst = max(worst, d)
            acc += d * d
        peak = max(peak, abs(x))
    rms = math.sqrt(acc / len(a)) if a else 0.0
    return {"n": len(a), "differ": differ, "max": worst, "peak": peak,
            "rms_db": 20 * math.log10(rms) if rms > 0 else float("-inf")}


def main(argv):
    if len(argv) < 3 or argv[0] not in ENGINES:
        print(__doc__)
        return 2
    engine, base, cand = argv[0], argv[1], argv[2]
    out = argv[argv.index("--out") + 1] if "--out" in argv else None
    lines = [f"DSP comparison: {engine}", f"baseline: {base}", f"candidate: {cand}", ""]
    total = {"cases": 0, "samples": 0, "differ": 0, "max": 0.0, "silent": 0}
    with tempfile.TemporaryDirectory() as tmp:
        pa, pb = os.path.join(tmp, "a.f32"), os.path.join(tmp, "b.f32")

        def one(label, note, vel, held, released, settings):
            a = render(base, pa, note, vel, held, released, settings)
            b = render(cand, pb, note, vel, held, released, settings)
            r = compare(a, b)
            total["cases"] += 1
            total["samples"] += r["n"]
            total["differ"] += r["differ"]
            total["max"] = max(total["max"], r["max"])
            total["silent"] += 1 if r["peak"] == 0.0 else 0
            if r["differ"]:
                lines.append(f"DIFF  {label}, note {note}, vel {vel}: {r['differ']} of {r['n']} samples, "
                             f"max {r['max']:.3e}, rms {r['rms_db']:.1f} dBFS, signal peak {r['peak']:.3f}")

        for label, settings in ENGINES[engine]():
            for note in NOTES:
                for vel in VELOCITIES:
                    one(label, note, vel, HELD, RELEASED, settings)
        for label, settings in ENGINES[engine]()[:8]:
            for note in EXTREME_NOTES:
                one(label + " (extreme note)", note, 100, HELD, RELEASED, settings)
        for label, settings, seconds, note in LONG.get(engine, []):
            one(label, note, 100, seconds * 44100 // 128, 100, settings)

    lines.append("")
    lines.append(f"cases: {total['cases']} ({total['silent']} silent), samples compared: {total['samples']}")
    lines.append(f"samples that differ: {total['differ']}, largest difference: {total['max']:.3e}")
    verdict = "BIT-EXACT" if total["differ"] == 0 else "NOT BIT-EXACT"
    if total["silent"] == total["cases"]:
        verdict = "INVALID (every render was silent)"
    lines.append(f"verdict: {verdict}")
    text = "\n".join(lines)
    print(text)
    if out:
        with open(out, "w") as fh:
            fh.write(text + "\n")
    return 0 if verdict == "BIT-EXACT" else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
