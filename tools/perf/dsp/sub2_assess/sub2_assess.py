#!/usr/bin/env python3
"""Twisted (Phase 2, TWP-F04): the measurements the review asks of SUB2 (host renders of the firmware's own source).
Run by run.sh from the folder holding seq (SUB2), seq_noadaa (SUB2 without ADAA1) and seq_sub (classic SUB).
Values are given as the engine's own (absolute); they become knob offsets from the preset here.
"""
import os, subprocess, sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', '..', 'sub2_presets'))
import presets as PR  # noqa: E402

SR, BS = 44100, 128
def read_inc():
    """the engine's presets as built: [(name, {value: number})] from Sub2Presets.inc"""
    import re
    src = open(os.path.join(HERE, '..', '..', '..', '..', 'core', 'synth', 'engines', 'Sub2Presets.inc')).read()
    return [(m.group(1), dict(zip(PR.ORDER, map(int, m.group(2).split(',')))))
            for m in re.finditer(r'\{ "([^"]+)", \{ ([-0-9, ]+) \} \}', src)]


TABLE = read_inc()
NAMES = [n for n, _ in TABLE]
MODES = [0] + [NAMES.index(m) for m, _ in PR.MODES]  # INIT and the nine mode presets
ID = {k: i + 1 for i, k in enumerate(PR.ORDER)}
CHOICE = {k for k in PR.ORDER if PR.rng(k)[1] - PR.rng(k)[0] < 8}
OUT = []


def say(s=''):
    print(s, flush=True)
    OUT.append(s)


def args(preset, vals):
    base = TABLE[preset][1]
    a = [f'p:0={preset}']
    for k, v in vals.items():
        a.append(f'p:{ID[k]}={v + 1 if k in CHOICE else v - base[k]}')
    return a


def run(events, exe='./seq'):
    subprocess.run([exe, '/tmp/s2_assess.f32'] + events, check=True)
    return np.fromfile('/tmp/s2_assess.f32', dtype=np.float32).astype(np.float64)


def note(n, preset=0, vals=None, held=344, rel=60, vel=127, exe='./seq'):
    return run(args(preset, vals or {}) + [f'on:{n}:{vel}', f'b:{held}', f'off:{n}', f'b:{rel}'], exe)


def db(x):
    return 20 * np.log10(max(float(x), 1e-12))


def hz(n):
    return 440 * 2 ** ((n - 69) / 12)


def spectrum(x):
    w = np.blackman(len(x))
    X = np.abs(np.fft.rfft(x * w)) * 2 / (0.42 * len(x))
    return X, np.fft.rfftfreq(len(x), 1 / SR)


def harmonic_db(x, f0, h, rel=None):
    X, f = spectrum(x)
    b = (f > f0 * h - 0.4 * f0) & (f < f0 * h + 0.4 * f0)
    a = db(np.sqrt(np.sum(X[b] ** 2) / 1.73))
    return a - rel if rel is not None else a


def inharmonic_db(x, f0, top=20000):
    """the energy away from the harmonics of f0 (aliasing, noise), relative to the total, dB"""
    X, f = spectrum(x)
    k = f / f0
    near = np.abs(k - np.round(k)) * f0 < max(3 * SR / len(x), 0.05 * f0)
    near &= np.round(k) >= 1
    sel = (f > 20) & (f < top)
    return db(np.sqrt(np.sum(X[sel & ~near] ** 2) / np.sum(X[sel] ** 2)))


def held(x, a=0.3, b=1.0):
    return x[int(a * SR):int(b * SR)]


def freq(x, f0):
    """the fundamental, by the phase advance of its spectral peak"""
    n = 1 << int(np.log2(len(x) / 1.25))
    seg = x
    X1 = np.fft.rfft(seg[:n] * np.hanning(n))
    X2 = np.fft.rfft(seg[n // 4:n // 4 + n] * np.hanning(n))
    f = np.fft.rfftfreq(n, 1 / SR)
    i = np.argmax(np.abs(X1) * ((f > 0.7 * f0) & (f < 1.3 * f0)))
    dphi = np.angle(X2[i]) - np.angle(X1[i]) - 2 * np.pi * f[i] * (n // 4) / SR
    dphi = (dphi + np.pi) % (2 * np.pi) - np.pi
    return f[i] + dphi * SR / (2 * np.pi * (n // 4))


def cents(a, b):
    return 1200 * np.log2(a / b)


PURE = NAMES.index('Pure Sub')
SUBONLY = dict(SAW=0, PULSE=0, TRI=0, NOISE=0, RES=0, EVEN=0, ODD=0, SLEVEL=127, SUS=127, DEC=127, REL=20, LEVEL=80, ACC=0)


def main():
    rev = sys.argv[1] if len(sys.argv) > 1 else '?'
    say(f'SUB2 measurements ({rev}), host renders, -ffp-contract=off')

    say('\n1. Oscillator accuracy (sub layer alone): tuning, purity')
    for wave, wname in ((0, 'sine'), (1, 'triangle'), (2, 'square')):
        rows = []
        for n in (36, 48, 60, 72, 84):
            v = dict(SUBONLY, SWAVE=wave)
            x = held(note(n, PURE, v, held=400), 0.2, 1.1)
            f0 = hz(n - 24 - 12)
            c = cents(freq(x, f0), f0)
            h1 = harmonic_db(x, f0, 1)
            if wave == 0:
                worst = max(harmonic_db(x, f0, h, h1) for h in range(2, 11))
                rows.append(f'{f0:7.1f} Hz {c:+.3f} c, harmonics 2-10 {worst:6.1f} dB')
            else:
                h3 = harmonic_db(x, f0, 3, h1)
                rows.append(f'{f0:7.1f} Hz {c:+.3f} c, H3 {h3:6.1f} dB, off-series {inharmonic_db(x, f0):6.1f} dB')
        say(f'  {wname}: ' + '\n           '.join(rows))
    for name, k, h in (('Even (T2) 127', 'EVEN', 2), ('Odd (T3) 127', 'ODD', 3)):
        x = held(note(60, PURE, dict(SUBONLY, **{k: 127})), 0.2, 1.1)
        f0 = hz(24)
        others = max(harmonic_db(x, f0, j, harmonic_db(x, f0, 1)) for j in range(2, 9) if j != h)
        say(f'  {name}: H{h} {harmonic_db(x, f0, h, harmonic_db(x, f0, 1)):+.1f} dB, other harmonics {others:.1f} dB')

    say('\n2. Aliasing: off-series energy, upper saw at A5 (880 Hz), drive 100, vs SUB')
    base = dict(SAW=127, PULSE=0, SLEVEL=0, SPLIT=0, CUT=127, RES=0, ENV=0, DRIVE=100, TONE=127, SUS=127, TRANS=-24)
    for t, name in ((0, 'Soft'), (1, 'Warm'), (2, 'Hard'), (3, 'Fold'), (4, 'Rect')):
        x = held(note(105, 0, dict(base, DTYPE=t)), 0.2, 1.1)
        y = held(note(105, 0, dict(base, DTYPE=t), exe='./seq_noadaa'), 0.2, 1.1)
        extra = f', without ADAA1 {inharmonic_db(y, hz(81)):6.1f} dB' if t in (2, 3) else ''
        say(f'  {name:5s}: {inharmonic_db(x, hz(81)):6.1f} dB{extra}')

    say('\n3. ADAA1 under changing drive and near-zero input differences')
    ev = args(0, dict(base, DTYPE=2, CUT=40, SAW=127)) + ['on:60:127']
    for b in range(40):
        ev += [f'p:{ID["DRIVE"]}={(b * 37) % 128 - TABLE[0][1]["DRIVE"]}', 'b:8']
    x = run(ev)
    say(f'  Hard, drive changed every 8 blocks: finite {np.all(np.isfinite(x))}, peak {db(np.max(np.abs(x))):.1f} dBFS,'
        f' largest step {np.max(np.abs(np.diff(x))):.4f}')
    for t, name in ((2, 'Hard'), (3, 'Fold')):
        v = dict(base, DTYPE=t, SAW=0, TRI=127, CUT=0, DRIVE=127)
        a, b = note(24, 0, v), note(24, 0, v, exe='./seq_noadaa')
        say(f'  {name}, 30 Hz low-passed triangle (input steps ~1e-5): finite {np.all(np.isfinite(a))},'
            f' largest difference from the plain curve {np.max(np.abs(a - b)):.2e}')

    say('\n4. DC (mean of the held note, dBFS) per mode preset at C4 (sub 33 Hz)')
    for i in MODES:
        n = NAMES[i]
        x = held(note(60, i, {}), 0.25, 1.0)
        f0 = hz(24)
        per = int(round(SR / f0 * np.floor(len(x) * f0 / SR)))
        say(f'  {n:14s} {db(abs(np.mean(x[:per]))):7.1f} dB')

    say('\n5. Low end after the drive: upper layer alone (Sub Level 0), Split 120 Hz, energy below 60 Hz vs a -6 dBFS sub')
    for t, name in ((0, 'Soft'), (2, 'Hard'), (3, 'Fold'), (4, 'Rect')):
        v = dict(SAW=127, PULSE=100, PW=60, SLEVEL=0, SPLIT=PR.INIT['SPLIT'] * 0 + 51, CUT=90, RES=40, DRIVE=127,
                 DTYPE=t, SUS=127)
        x = held(note(60, 0, v))
        X, f = spectrum(x)
        lo = db(np.sqrt(np.sum(X[(f > 20) & (f < 60)] ** 2) / 1.73))
        say(f'  {name:5s}: {lo + 6.0:6.1f} dB below the sub')

    say('\n6. Gain staging: peak and RMS of each mode preset, C3..C5, velocity 127')
    for i in MODES:
        n = NAMES[i]
        pk = max(np.max(np.abs(note(m, i, {}, held=200, rel=40))) for m in (48, 60, 72))
        x = held(note(60, i, {}), 0.25, 1.0)
        say(f'  {n:14s} peak {db(pk):6.1f} dBFS, RMS {db(np.sqrt(np.mean(x ** 2))):6.1f} dBFS')
    x = held(note(60, PURE, dict(SUBONLY, LEVEL=100, ACC=0)))
    say(f'  full sine sub, Level 100, no accent: peak {db(np.max(np.abs(x))):.2f} dBFS (target -6)')

    say('\n7. Repeated notes (8 notes, 150 ms apart, each still sounding): peak spread and shape (correlation)')

    def repeat(exe, ev0, gap=52):
        ev = list(ev0)
        for k in range(8):
            ev += ['on:48:110', f'b:{gap - 2}', 'off:48', 'b:2']
        x = run(ev, exe)
        L = gap * BS
        notes = [x[k * L:k * L + int(0.05 * SR)] for k in range(8)]
        pk = [db(np.max(np.abs(s))) for s in notes]
        corr = min(np.corrcoef(notes[0], s)[0, 1] for s in notes[1:])
        return max(pk) - min(pk), corr, x

    for label, exe, ev0 in (('SUB Dread (classic)', './seq_sub', ['p:0=0']),
                            ('SUB2 Punchy Jungle (Every Note, Hard)', './seq', args(NAMES.index('Punchy Jungle'), {})),
                            ('SUB2 Pure Sub (From Silence, Smooth)', './seq', args(PURE, {})),
                            ('SUB2 808 (Every Note, Hard)', './seq', args(NAMES.index('808'), {}))):
        spread, corr, _ = repeat(exe, ev0)
        say(f'  {label:40s} peak spread {spread:5.2f} dB, lowest correlation {corr:.3f}')

    say('\n8. Click-free starts and phase resets: the largest sample step at the note boundaries vs the held note')
    def click_db(x, L):
        """the largest energy above 1 kHz in 6 ms around a note start, relative to the held note's RMS"""
        X = np.fft.rfft(x)
        X[np.fft.rfftfreq(len(x), 1 / SR) < 1000] = 0
        hf = np.fft.irfft(X, len(x))
        w = int(0.006 * SR)
        e = max(np.sqrt(np.mean(hf[k * L - w // 3:k * L + 2 * w // 3] ** 2)) for k in range(1, 8))
        ref = np.sqrt(np.mean(x[3 * L + 2000:3 * L + 6000] ** 2))
        return db(e / ref)

    _, _, xs = repeat('./seq_sub', ['p:0=7', f'p:{3}=0'])
    say(f'  {"SUB Square Sub (classic)":28s} energy above 1 kHz at the note starts: {click_db(xs, 52 * BS):6.1f} dB below the held sub')
    for label, vals in (('Every Note, Smooth', dict(PHRST=1, RETRIG=0)), ('Every Note, Hard', dict(PHRST=1, RETRIG=1)),
                        ('Free, Hard', dict(PHRST=0, RETRIG=1)), ('Start 90 deg, from silence', dict(PHASE=32))):
        _, _, x = repeat('./seq', args(PURE, dict(SUBONLY, **vals)))
        L = 52 * BS
        say(f'  {label:28s} energy above 1 kHz at the note starts: {click_db(x, L):6.1f} dB below the held sub')
    x = run(args(PURE, dict(SUBONLY, CLICK=1)) + ['on:48:127', 'b:30'])
    say(f'  Click on (a deliberate 90 deg start, 0.73 ms attack): first-ms step {np.max(np.abs(np.diff(x[:64]))):.4f}')

    say('\n9. Crossover: the split high-pass (noise through the upper layer, cutoff open), response vs Split off (Welch)')

    def psd(x, n=8192):
        w = np.hanning(n)
        segs = [np.abs(np.fft.rfft(x[i:i + n] * w)) ** 2 for i in range(0, len(x) - n, n // 2)]
        return np.mean(segs, axis=0), np.fft.rfftfreq(n, 1 / SR)

    v = dict(SAW=0, NOISE=127, SLEVEL=0, CUT=127, RES=0, ENV=0, SUS=127)
    Pr, f = psd(held(note(60, 0, dict(v, SPLIT=0), held=2000), 0.2, 5.5))
    for s_ in (51, 127):
        P, _ = psd(held(note(60, 0, dict(v, SPLIT=s_), held=2000), 0.2, 5.5))
        cells = []
        for fc in (30, 60, 120, 240, 480):
            b = (f > fc / 1.12) & (f < fc * 1.12)
            cells.append(f'{fc} Hz {10 * np.log10(np.sum(P[b]) / np.sum(Pr[b])):6.1f}')
        say(f'  Split {s_:3d} ({40 + s_ * 260 / 127:.0f} Hz): ' + ', '.join(cells))

    say('\n10. Envelopes (a 262 Hz sine sub: note 96)')

    def envelope(x):
        X = np.fft.fft(x)
        h = np.zeros(len(x))
        h[0] = 1
        h[1:(len(x) + 1) // 2] = 2
        return np.abs(np.fft.ifft(X * h))

    for a in (0, 30, 60, 90):
        e = envelope(note(96, PURE, dict(SUBONLY, ATK=a), held=200))
        top = np.max(e[:int(0.5 * SR)])
        t10, t90 = np.argmax(e > 0.1 * top), np.argmax(e > 0.9 * top)
        say(f'  Attack {a:3d}: 10-90 % {1000 * (t90 - t10) / SR:6.1f} ms')
    for d in (40, 80):
        e = envelope(note(96, PURE, dict(SUBONLY, ATK=0, DEC=d, SUS=0), held=400))
        top = np.max(e)
        say(f'  Decay {d}: to -20 dB after {1000 * np.argmax((e < 0.1 * top) & (np.arange(len(e)) > np.argmax(e))) / SR:.0f} ms')
    e1 = envelope(note(96, PURE, dict(SUBONLY, PUNCH=127, PTIME=64), held=200))
    e0 = envelope(note(96, PURE, dict(SUBONLY, PUNCH=0), held=200))
    say(f'  Punch 127, time {2 + 38 * 64 / 127:.0f} ms: peak {db(np.max(e1) / np.max(e0)):+.2f} dB over Punch 0; held'
        f' {db(np.mean(e1[SR // 2:SR]) / np.mean(e0[SR // 2:SR])):+.2f} dB')
    for amt, dec in ((24, 60), (-12, 90)):
        x = note(96, PURE, dict(SUBONLY, PENV=amt, PDEC=dec), held=200)
        z = np.where((x[:-1] < 0) & (x[1:] >= 0))[0]
        fr = SR / np.diff(z)
        t = z[1:] / SR
        st = 12 * np.log2(fr / hz(60))
        tau = 500 ** (dec / 127)
        k = np.argmax(t > tau / 1000)
        say(f'  Pitch env {amt:+d} st, time constant {tau:.0f} ms: {st[0]:+.1f} st at {1000 * t[0]:.1f} ms,'
            f' {st[k]:+.1f} st at {1000 * t[k]:.0f} ms (expected {amt * np.exp(-t[k] * 1000 / tau):+.1f})')

    say('\n11. Self-oscillation without the noise floor (upper sources 0, Resonance 127)')
    for cut in (40, 70):
        v = dict(SAW=0, PULSE=0, NOISE=0, TRI=0, SLEVEL=0, RES=127, CUT=cut, ENV=0, KEY=0, SUS=127)
        ev = args(0, v)
        for k in range(4):
            ev += ['on:48:110', 'b:120', 'off:48', 'b:40']
        x = run(ev)
        L = 160 * BS
        lv = [db(np.sqrt(np.mean(x[k * L + 60 * BS:k * L + 115 * BS] ** 2))) for k in range(4)]
        start = [1000 * np.argmax(np.abs(x[k * L:]) > 0.5 * np.max(np.abs(x[k * L:k * L + 115 * BS]))) / SR for k in range(4)]
        say(f'  Cutoff {cut}: level per note {", ".join(f"{a:.1f}" for a in lv)} dB; '
            f'reaches half level after {", ".join(f"{s:.0f}" for s in start)} ms')
        # classic SUB (its noise floor in place), the same filter: Init with the saw off, Resonance 127
        ev = ['p:0=12', 'p:1=-100', 'p:10=127', f'p:9={cut - 127}', 'p:11=0', 'p:12=0', 'p:19=0']
        for k in range(4):
            ev += ['on:48:110', 'b:120', 'off:48', 'b:40']
        y = run(ev, './seq_sub')
        st = [1000 * np.argmax(np.abs(y[k * L:]) > 0.5 * np.max(np.abs(y[k * L:k * L + 115 * BS]))) / SR for k in range(4)]
        say(f'    classic SUB (noise floor): level {db(np.sqrt(np.mean(y[60 * BS:115 * BS] ** 2))):.1f} dB;'
            f' half level after {", ".join(f"{s:.0f}" for s in st)} ms')

    open(os.environ.get('SUB2_REPORT', '/tmp/sub2_assess.txt'), 'w').write('\n'.join(OUT) + '\n')


if __name__ == '__main__':
    main()
