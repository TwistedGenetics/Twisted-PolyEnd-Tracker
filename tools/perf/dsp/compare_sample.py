#!/usr/bin/env python3
"""Twisted Performance Recovery Programme - sample-player comparison (P3, review 08).

Renders the same cases with a baseline build and a candidate build of the firmware's sample player
(render_sample.cpp) and compares every 16-bit sample. Verdict BIT-EXACT only if none differs.

    compare_sample.py <baseline binary> <candidate binary>
"""
import os
import subprocess
import sys
import tempfile

# play modes (mtStructs.h)
SINGLE, LOOP_FWD, LOOP_BACK, PINGPONG, SLICE, BEAT_SLICE, WAVETABLE, GRANULAR, AKAIZER = range(9)
NOTES = (24, 48, 60, 72, 96)
HELD, RELEASED = 500, 120   # blocks of 128 samples: 1.45 s held, 0.35 s released


def cases():
    c = []  # (group, label, note, held, released, settings)

    def add(group, label, settings, notes=NOTES, held=HELD, released=RELEASED):
        for n in notes:
            c.append((group, f"{label}, note {n}", n, held, released, settings))

    loop = ["start=1000", "loop1=3000", "loop2=9000", "end=60000"]
    # forward and reverse playback, loop boundaries, mono (left) and stereo (right channel), interpolation
    for mode, name in ((SINGLE, "single shot"), (LOOP_FWD, "forward loop"), (LOOP_BACK, "backward loop"),
                       (PINGPONG, "ping-pong loop")):
        for ch in (0, 1):
            for interp in (1, 0):
                add("playback", f"{name}, channel {ch}, interpolation {interp}",
                    [f"mode={mode}", f"channel={ch}", f"interp={interp}"] + loop)
        add("loop boundaries", f"{name}, very short loop", [f"mode={mode}", "start=0", "loop1=2000", "loop2=2040", "end=65535"])
        add("loop boundaries", f"{name}, loop at the very end", [f"mode={mode}", "start=100", "loop1=60000", "loop2=65535", "end=65535"],
            notes=(60, 96))
        add("loop boundaries", f"{name}, short sample", [f"mode={mode}", "len=3000", "start=0", "loop1=20000", "loop2=50000", "end=65535"])
        add("loop boundaries", f"{name}, start after end points swapped range", [f"mode={mode}", "start=30000", "loop1=35000", "loop2=45000", "end=50000"])
    # pitch: tune, fine tune, extremes
    for tune in (-24, -7, 5, 24):
        for fine in (-100, 0, 100):
            add("pitch", f"forward loop, tune {tune}, fine {fine}", [f"mode={LOOP_FWD}", f"tune={tune}", f"fine={fine}"] + loop,
                notes=(24, 60, 96))
    add("extreme pitch", "single shot, lowest and highest notes", [f"mode={SINGLE}"], notes=(0, 1, 118, 119))
    add("extreme pitch", "ping-pong, lowest and highest notes, tune +24", [f"mode={PINGPONG}", "tune=24"] + loop, notes=(0, 119))
    add("extreme pitch", "ping-pong, lowest and highest notes, tune -24", [f"mode={PINGPONG}", "tune=-24"] + loop, notes=(0, 119))
    # glide: a second note while the first is held
    for glide in (0, 30, 300, 3000):
        for mode in (LOOP_FWD, PINGPONG, WAVETABLE, GRANULAR):
            for second in (36, 84):
                add("glide", f"mode {mode}, glide {glide} ms, to note {second}",
                    [f"mode={mode}", f"glide={glide}", f"renote={second},120"] + (loop if mode < SLICE else []), notes=(60,))
    # slices and beat slices
    for n in (2, 8, 48):
        for sl in (0, n // 2, n - 1):
            for thru in (0, 1):
                add("slice", f"{n} slices, slice {sl}, play through {thru}",
                    [f"mode={SLICE}", f"slices={n}", f"slice={sl}", f"thru={thru}"], notes=(36, 60, 84))
        for tempo in (70, 130, 220):
            add("beat slice", f"{n} slices, tempo {tempo}", [f"mode={BEAT_SLICE}", f"slices={n}", f"tempo={tempo}"],
                notes=(36, 60, 84))
    # wavetable: every window size, positions, interpolation, moving window
    for size in (32, 64, 128, 256, 512, 1024, 2048):
        for win in (0, 17, 63):
            for interp in (1, 0):
                add("wavetable", f"window size {size}, window {win}, interpolation {interp}",
                    [f"mode={WAVETABLE}", f"wtsize={size}", "wtnum=64", f"wtwin={win}", f"interp={interp}"],
                    notes=(12, 36, 60, 84, 108))
        add("wavetable", f"window size {size}, window moved every block",
            [f"mode={WAVETABLE}", f"wtsize={size}", "wtnum=64", "auto=wtwin,0,63,1,7"], notes=(36, 72))
        add("wavetable", f"window size {size}, tune and fine tune moved", [f"mode={WAVETABLE}", f"wtsize={size}", "wtnum=64",
            "auto=tune,-24,24,5,8", "auto=fine,-100,100,3,9"], notes=(48,))
    add("extreme pitch", "wavetable 2048 and 32, lowest and highest notes", [f"mode={WAVETABLE}", "wtsize=2048", "wtnum=64"], notes=(0, 119))
    add("extreme pitch", "wavetable 32, lowest and highest notes", [f"mode={WAVETABLE}", "wtsize=32", "wtnum=64"], notes=(0, 119))
    # granular: grain length, position, shape, loop type; moving position and length
    for grain in (44, 441, 4410, 44100):
        for shape in (0, 1, 2):
            for gtype in (0, 1, 2):
                add("granular", f"grain {grain}, shape {shape}, loop type {gtype}",
                    [f"mode={GRANULAR}", f"grain={grain}", "gpos=20000", f"gshape={shape}", f"gtype={gtype}"], notes=(36, 60, 84))
    for gpos in (0, 65535):
        add("granular", f"grain 441, position {gpos}", [f"mode={GRANULAR}", "grain=441", f"gpos={gpos}"], notes=(36, 84))
    for gtype in (0, 1, 2):
        add("granular modulation", f"loop type {gtype}, position moved every block",
            [f"mode={GRANULAR}", "grain=882", f"gtype={gtype}", "auto=gpos,0,65535,1,3"], notes=(36, 60, 84))
        add("granular modulation", f"loop type {gtype}, grain length moved every 2 blocks, tune moved",
            [f"mode={GRANULAR}", f"gtype={gtype}", "gshape=1", "auto=grain,44,8000,2,4", "auto=tune,-24,24,7,5"], notes=(48, 72))
        add("granular modulation", f"loop type {gtype}, triangle shape, position moved every 3 blocks",
            [f"mode={GRANULAR}", "grain=2205", f"gtype={gtype}", "gshape=2", "auto=gpos,0,65535,3,11"], notes=(60,))
    add("extreme pitch", "granular, lowest and highest notes", [f"mode={GRANULAR}", "grain=441"], notes=(0, 119))
    # envelope shapes on top of playback
    for att, dec, sus, rel in ((0, 0, 1, 0), (50, 80, 0.5, 400), (300, 0, 1, 5), (1, 500, 0, 100)):
        add("envelope", f"attack {att}, decay {dec}, sustain {sus}, release {rel}",
            [f"mode={LOOP_FWD}", f"att={att}", f"dec={dec}", f"sus={sus}", f"rel={rel}"] + loop, notes=(48, 72))
        add("envelope", f"granular, attack {att}, decay {dec}, sustain {sus}, release {rel}",
            [f"mode={GRANULAR}", f"att={att}", f"dec={dec}", f"sus={sus}", f"rel={rel}"], notes=(60,))
    # streamed voices: the player's streamed read path with an ideal stream (see render_sample.cpp)
    for mode, name in ((SINGLE, "single shot"), (LOOP_FWD, "forward loop"), (LOOP_BACK, "backward loop"),
                       (PINGPONG, "ping-pong loop")):
        for pre in (4096, 256):
            add("streamed", f"{name}, pre-cache {pre}", [f"mode={mode}", "stream=1", f"precache={pre}"] + loop)
        add("streamed", f"{name}, tune +12, right channel", [f"mode={mode}", "stream=1", "tune=12", "channel=1"] + loop, notes=(36, 72))
    for n in (8, 48):
        add("streamed", f"slice, {n} slices, slice {n // 2}", [f"mode={SLICE}", "stream=1", f"slices={n}", f"slice={n // 2}"], notes=(36, 60, 84))
        add("streamed", f"beat slice, {n} slices", [f"mode={BEAT_SLICE}", "stream=1", f"slices={n}"], notes=(36, 60, 84))
    add("streamed", "forward loop, glide to a second note", [f"mode={LOOP_FWD}", "stream=1", "glide=300", "renote=84,120"] + loop, notes=(60,))
    # Akaizer (live time-stretch): stretch in percent and cycle length in samples
    for stretch in (25, 100, 400, 2000):
        for cycle in (20, 800, 2000):
            add("akaizer", f"stretch {stretch} %, cycle {cycle}", [f"mode={AKAIZER}", f"akstretch={stretch}", f"akcycle={cycle}"],
                notes=(36, 60, 84))
    add("akaizer", "stretch and cycle moved, tune moved",
        [f"mode={AKAIZER}", "auto=akstretch,25,2000,4,12", "auto=akcycle,20,2000,6,13", "auto=tune,-24,24,5,14"], notes=(48, 72))
    add("akaizer", "narrowed range, right channel", [f"mode={AKAIZER}", "start=8000", "end=30000", "channel=1", "akstretch=150"], notes=(48, 72))
    add("akaizer", "lowest and highest notes", [f"mode={AKAIZER}"], notes=(0, 119))
    # long renders
    c.append(("long", "ping-pong loop, 60 s", 60, 20672, 100, [f"mode={PINGPONG}"] + loop))
    c.append(("long", "granular, position moved, 60 s", 60, 20672, 100, [f"mode={GRANULAR}", "auto=gpos,0,65535,3,6"]))
    c.append(("long", "wavetable 2048, window moved, 60 s", 48, 20672, 100, [f"mode={WAVETABLE}", "wtsize=2048", "wtnum=64", "auto=wtwin,0,63,2,10"]))
    return c


def render(binary, path, note, held, released, settings):
    subprocess.run([binary, path, str(note), str(held), str(released)] + settings, check=True)
    with open(path, "rb") as fh:
        return fh.read()


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    base, cand = argv
    groups = {}
    differ_total = 0
    first = None
    with tempfile.TemporaryDirectory() as tmp:
        for group, label, note, held, released, settings in cases():
            a = render(base, os.path.join(tmp, "a.i16"), note, held, released, settings)
            b = render(cand, os.path.join(tmp, "b.i16"), note, held, released, settings)
            g = groups.setdefault(group, {"cases": 0, "samples": 0, "differ": 0, "silent": 0})
            g["cases"] += 1
            g["samples"] += len(a) // 2
            if not any(a):
                g["silent"] += 1
            if a != b:
                n = sum(1 for i in range(0, min(len(a), len(b)), 2) if a[i:i + 2] != b[i:i + 2]) + abs(len(a) - len(b)) // 2
                g["differ"] += n
                differ_total += n
                if first is None:
                    first = f"{group}: {label} {' '.join(settings)}"
    print("%-22s %7s %12s %10s %7s" % ("group", "cases", "samples", "differ", "silent"))
    tc = ts = tsil = 0
    for name, g in groups.items():
        print("%-22s %7d %12d %10d %7d" % (name, g["cases"], g["samples"], g["differ"], g["silent"]))
        tc += g["cases"]; ts += g["samples"]; tsil += g["silent"]
    print("cases: %d (%d silent), samples compared: %d" % (tc, tsil, ts))
    print("samples that differ: %d" % differ_total)
    if first:
        print("first differing case: " + first)
    verdict = "BIT-EXACT" if differ_total == 0 else "NOT BIT-EXACT"
    if tsil * 4 > tc:
        verdict = "INVALID (more than a quarter of the renders were silent)"
    print("verdict: " + verdict)
    return 0 if verdict == "BIT-EXACT" else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
