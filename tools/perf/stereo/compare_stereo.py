#!/usr/bin/env python3
"""Twisted, decision D6: when do the left and right of a stereo sample start? The present player against Polyend's 8b935540.
    compare_stereo.py <present> <polyend> [folder for A/B .wav files]"""
import array, itertools, math, os, subprocess, sys, tempfile, wave
old, new = sys.argv[1:3]
folder = sys.argv[3] if len(sys.argv) > 3 else None
MODES = {"single shot": 0, "forward loop": 1, "backward loop": 2, "ping-pong": 3, "slice": 4, "beat slice": 5, "granular": 7}
def run(binary, nest, mode, length, interrupt, notes, blocks=260):
    with tempfile.NamedTemporaryFile() as f:
        subprocess.run([binary, f.name, str(blocks), str(nest), str(mode), str(length), str(interrupt)] + notes, check=True)
        a = array.array("h"); a.frombytes(open(f.name, "rb").read())
    return a[0::2], a[1::2]
def offset(l, r, a, b):
    """Samples by which the right is late (+) or early (-) in l[a:b]; None: silent."""
    a, b = a + 1024, min(b, a + 1024 + 3000)
    x = l[a:b]
    if max(map(abs, x), default=0) < 50: return None
    best = None
    for d in itertools.chain([0], *[(k, -k) for k in range(1, 513)]):
        if a + d < 0 or b + d > len(r): continue
        e = sum((x[i] - r[a + d + i]) ** 2 for i in range(0, len(x), 7))
        if best is None or e < best[0]: best = (e, d)
        if e == 0: break
    return best[1]
rms = lambda s: 20 * math.log10(max(1e-9, math.sqrt(sum(v * v for v in s) / len(s)) / 32768))
fail = 0
print("1. Song playback: a start is never interrupted (the sequencer runs inside the audio interrupt)")
same = total = 0; worst = 0
for (name, m), gap, length in itertools.product(MODES.items(), (1, 2, 5, 16, 40), (3000, 60000)):
    notes = [f"{60 + (7 * k) % 5}:{4 + k * gap}" for k in range(5)] + [f"-1:{4 + 5 * gap + 20}", f"60:{4 + 5 * gap + 22}"]
    a, b = run(old, 0, m, length, -1, notes, 5 * gap + 80), run(new, 1, m, length, -1, notes, 5 * gap + 80)
    total += 1; same += a == b
    worst = max(worst, sum(p != q for p, q in zip(*a)))
print(f"   {total} retrigger cases, 7 play modes: {same} sample for sample the same in both versions; samples in which left and right differ: {worst}")
fail += same != total or worst != 0
print("2. Pads and MIDI: an audio block falls due inside the start")
stat = {}
for (name, m) in MODES.items():
    for label, notes, at in (("first note", ["60:4:1"], 4), ("retrigger", ["60:4", "62:40:1"], 40)):
        for who, binary, nest in (("present", old, 0), ("Polyend", new, 1)):
            late = []
            for point in range(8):
                l, r = run(binary, nest, m, 60000, point, notes, 90)
                d = offset(l, r, at * 128, 88 * 128)
                late.append(0 if d is None else d)
            stat[(label, who)] = stat.get((label, who), []) + late
            fail += who == "Polyend" and any(late)
            print(f"   {name:14s}{label:11s}{who:8s} right later by, for each place it can fall: {late}")
for k, v in stat.items(): print(f"   {k[0]}, {k[1]}: at most {max(map(abs, v))} samples = {max(map(abs, v)) / 44.1:.2f} ms")
print("3. Level, same notes, worst case of the present version")
seq = [f"60:{4 + 40 * k}:1" for k in range(12)]
base = run(old, 0, 0, 60000, -1, seq, 500)
hit = next((p for p in range(8) if run(old, 0, 0, 60000, p, seq, 500)[1] != base[1]), 0)
a, b = run(old, 0, 0, 60000, hit, seq, 500), run(new, 1, 0, 60000, hit, seq, 500)
for who, (l, r) in (("present", a), ("Polyend", b)):
    mono = [(p + q) // 2 for p, q in zip(l, r)]
    print(f"   {who}: left {rms(l):.2f} dB, right {rms(r):.2f} dB, summed to mono {rms(mono):.2f} dB")
if folder:
    os.makedirs(folder, exist_ok=True)
    for who, (l, r) in (("A_present", a), ("B_polyend", b)):
        w = wave.open(f"{folder}/{who}.wav", "wb"); w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100)
        w.writeframes(array.array("h", itertools.chain.from_iterable(zip(l, r))).tobytes()); w.close()
print("FAIL" if fail else "OK")
sys.exit(fail)
