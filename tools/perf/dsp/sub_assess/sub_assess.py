# TWP-F04: measurements of the current SUB engine (host renders of the firmware's own source), analysed against
# the sounding fundamental. Run by run.sh, from the directory holding render_sub and retrig_sub.
# Knob values are the engine's: continuous values are offsets from the preset, choices count from 1 (0 = the preset's).
import numpy as np, subprocess, sys

SR = 44100
BS = 128
NAMES = ["Dread", "Donk", "Roller", "Wobble", "Acid 101", "808 Sub", "Growl", "Square Sub", "Punch", "Tech Sub",
         "Crushed", "Rave Stab", "Init"]
SUBM = [0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0]  # the presets' sub modes (0: -1 oct; 1, 2: -2 oct)
ID = {'saw': 1, 'pulse': 2, 'sub': 3, 'noise': 4, 'pw': 5, 'subm': 8, 'cut': 9, 'res': 10, 'env': 11, 'key': 12,
      'drive': 13, 'dtype': 14, 'crush': 15, 'tone': 16, 'atk': 17, 'split': 27, 'level': 25, 'trans': 26}
SOFT, HARD, FOLD, RECT = 1, 2, 3, 4  # DRIVE TYPE choices


def pr(i, **kw):  # preset i plus knob values by name
    d = {'0': i}
    for k, v in kw.items():
        d[str(ID[k])] = v
    return d


def render(note, held=344, rel=86, vel=100, p=None):
    subprocess.run(['./render_sub', '/tmp/sub_assess.f32', str(note), str(vel), str(held), str(rel)] +
                   [f"{k}={v}" for k, v in (p or {}).items()], check=True)
    return np.fromfile('/tmp/sub_assess.f32', dtype=np.float32).reshape(-1, 2)[:, 0].astype(np.float64)


def two_notes(mode, note2, p):
    subprocess.run(['./retrig_sub', '/tmp/sub_assess_rt.f32', str(mode), str(note2)] +
                   [f"{k}={v}" for k, v in p.items()], check=True)
    return np.fromfile('/tmp/sub_assess_rt.f32', dtype=np.float32).astype(np.float64)


def held(x):
    return x[SR // 4:344 * BS]  # 0.25 s .. 1.0 s


def db(x):
    return 20 * np.log10(max(float(x), 1e-12))


def hz(n):
    return 440 * 2 ** ((n - 69) / 12)


def spec(x):
    w = np.blackman(len(x))
    return np.abs(np.fft.rfft(x * w)), np.fft.rfftfreq(len(x), 1 / SR)


def harm(x, f0, h):  # amplitude of harmonic h of f0, dBFS (Blackman window)
    X, fr = spec(x)
    b = (fr > f0 * h - f0 * 0.3) & (fr < f0 * h + f0 * 0.3)
    return db(np.sqrt(np.sum(X[b] ** 2)) * 2 / (0.42 * len(x)) / np.sqrt(1.73))


def total(x):
    return db(np.sqrt(np.mean(x ** 2)) * np.sqrt(2))  # a sine's peak-equivalent: comparable with harm()


def offseries(x, f0):  # energy not on multiples of f0 (aliasing products, noise), dB re total
    X, fr = spec(x)
    P = X ** 2
    k = fr / f0
    on = np.abs(k - np.round(k)) < 0.08
    m = fr > 15
    return 10 * np.log10(np.sum(P[m & ~on]) / np.sum(P[m]))


def cents(x, f0):
    n = len(x)
    X = np.abs(np.fft.rfft(x * np.hanning(n), 16 * n))
    fr = np.fft.rfftfreq(16 * n, 1 / SR)
    b = (fr > f0 * 0.9) & (fr < f0 * 1.1)
    i = np.argmax(np.where(b, X, 0))
    a, bb, c = X[i - 1], X[i], X[i + 1]
    f = fr[i] + 0.5 * (a - c) / (a - 2 * bb + c) * (fr[1] - fr[0])
    return 1200 * np.log2(f / f0)


print("SUB assessment (TWP-F04), host render of the firmware source", sys.argv[1] if len(sys.argv) > 1 else "")
print("One note, velocity 100, 1.0 s held + 0.25 s release, 44.1 kHz float, -ffp-contract=off. Window 0.25-1.0 s.\n")

print("1) Factory presets at C2 (note 36). Sub = the sub oscillator's pitch (note-12, or note-24 in the -2 oct modes)")
print(f"   {'preset':11s} {'peak':>6s} {'rms':>6s} {'DC':>8s} {'sub':>6s} {'osc':>6s} {'off-series':>10s}")
for i, nm in enumerate(NAMES):
    x = held(render(36, p=pr(i)))
    sub = hz(36 - (24 if SUBM[i] else 12))
    t = total(x)
    print(f"   {nm:11s} {db(np.max(np.abs(x))):6.1f} {db(np.sqrt(np.mean(x ** 2))):6.1f} {np.mean(x):+8.4f} "
          f"{harm(x, sub, 1) - t:6.1f} {harm(x, hz(36), 1) - t:6.1f} {offseries(x, sub):10.1f}")
print("   (peak, rms dBFS; sub / osc: the sub's and the oscillator's fundamentals re the total, dB; off-series: dB)\n")

print("2) Tuning: 'Init' (saw, filter open), error of the fundamental in cents by note")
print("   " + "  ".join(f"{n}: {cents(held(render(n, p=pr(12))), hz(n)):+.2f}" for n in (24, 36, 48, 60, 72, 84)) + "\n")

print("3) A pure sub today: 'Init', saw off, SUB 127 (a -1 oct square) through the ladder. Fundamental (dBFS) / h3 (dB re h1)")
for cut, key in ((20, 0), (20, 127), (40, 64)):
    row = []
    for n in (36, 42, 48, 54, 60):
        x = held(render(n, p=pr(12, saw=-100, sub=127, cut=cut - 127, key=key)))
        f = hz(n - 12)
        row.append(f"{harm(x, f, 1):6.1f}/{harm(x, f, 3) - harm(x, f, 1):6.1f}")
    print(f"   CUT {cut:3d} KEY {key:3d}  notes 36 42 48 54 60: " + " ".join(row))
print("   (a sine sub: the same level at every note and h3 below -40 dB)\n")

print("4) Clean-sub SPLIT: the share of the low band the drive still gets (hi = y - lo, lo two one-pole low-passes)")
for sv in (50, 100, 127):
    fc = 40 + sv * 260 / 127
    a = fc * 2 * np.pi / SR
    row = []
    for f in (30, 50, 80):
        z = np.exp(1j * 2 * np.pi * f / SR)
        H = (a / (1 - (1 - a) / z)) ** 2
        row.append(f"{f} Hz {db(abs(1 - H)):6.1f} dB")
    print(f"   SPLIT {sv:3d} ({fc:5.1f} Hz): " + "  ".join(row))
print("   Measured, 'Init', saw off, SUB 127, CUT 60, C2 (sub 32.7 Hz): sub harmonics re h1, dB")
for label, kw in [("drive 0", {}), ("drive 100 soft, split off", dict(drive=100)),
                  ("drive 100 soft, split 100 (245 Hz)", dict(drive=100, split=100)),
                  ("drive 100 hard, split 127 (300 Hz)", dict(drive=100, dtype=HARD, split=127)),
                  ("drive 100 fold, split 127 (300 Hz)", dict(drive=100, dtype=FOLD, split=127))]:
    x = held(render(36, p=pr(12, saw=-100, sub=127, cut=-67, **kw)))
    f = hz(24)
    h1 = harm(x, f, 1)
    print(f"   {label:36s} h2 {harm(x, f, 2) - h1:6.1f}  h3 {harm(x, f, 3) - h1:6.1f}  h5 {harm(x, f, 5) - h1:6.1f}")
print()

print("5) Aliasing: 'Init' saw, filter open, drive 120: energy off the harmonic series, dB re total")
for lab, kw in [("no drive", {}), ("Soft", dict(drive=120, dtype=SOFT)), ("Hard", dict(drive=120, dtype=HARD)),
                ("Fold", dict(drive=120, dtype=FOLD)), ("Rect", dict(drive=120, dtype=RECT))]:
    print(f"   {lab:8s} " + "  ".join(f"note {n}: {offseries(held(render(n, p=pr(12, **kw))), hz(n)):6.1f}"
                                     for n in (36, 48, 60, 72)))
print()

print("6) Noise floor: 'Init' with nothing on the mixer (SAW 0), note 48, held: output rms")
for lab, kw in [("drive 0", dict(saw=-100)), ("drive 100 hard", dict(saw=-100, drive=100, dtype=HARD)),
                ("drive 127 hard, res 127", dict(saw=-100, drive=127, dtype=HARD, res=127))]:
    print(f"   {lab:26s} {db(np.sqrt(np.mean(held(render(48, p=pr(12, **kw))) ** 2))):6.1f} dBFS")
print()

print("7) Note start, fresh note C2: peak in each 0.5 ms of the first 4 ms")
for i in (2, 5, 7, 8):
    x = render(36, held=4, rel=1, p=pr(i))
    print(f"   {NAMES[i]:10s} " + " ".join(f"{np.max(np.abs(x[j:j + 22])):4.2f}" for j in range(0, 176, 22)))
print()

print("8) Repeated notes, '808 Sub' C2: the same note again 40 ms into the release, first 20 ms against a fresh note")
fresh = two_notes(0, 36, pr(5))[:882]
y = two_notes(1, 36, pr(5))
seg = y[len(y) - 35 * BS:][:882]
print(f"   peak {np.max(np.abs(seg)):.2f} (fresh note {np.max(np.abs(fresh)):.2f}, {db(np.max(np.abs(seg)) / np.max(np.abs(fresh))):+.1f} dB); "
      f"waveform correlation with a fresh start {np.corrcoef(fresh, seg)[0, 1]:+.2f} (1.00: the same)\n")

print("9) DC by sub mode: 'Init', saw off, SUB 127, CUT 60, note 48")
for m, lab in ((1, '-1 Oct'), (2, '-2 Oct'), (3, '-2 Oct 25%')):
    x = held(render(48, p=pr(12, saw=-100, sub=127, cut=-67, subm=m)))
    print(f"   {lab:11s} DC {np.mean(x):+.4f} ({db(abs(np.mean(x))):6.1f} dBFS), rms {db(np.sqrt(np.mean(x ** 2))):6.1f} dBFS")
