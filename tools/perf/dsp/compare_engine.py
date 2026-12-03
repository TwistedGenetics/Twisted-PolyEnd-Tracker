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


ENGINES = {"juno": juno_cases, "reese": reese_cases}
LONG = {"juno": [("30 s, preset 0, chorus I+II", ["0=0", "27=4"]), ("30 s, preset 0, chorus I", ["0=0", "27=2"])]}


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
        for label, settings in LONG.get(engine, []):
            one(label, 60, 100, 30 * 44100 // 128, 100, settings)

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
