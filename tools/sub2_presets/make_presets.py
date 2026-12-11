#!/usr/bin/env python3
"""Twisted (Phase 2, TWP-F05): SUB2's 128 factory sounds -> core/synth/engines/Sub2Presets.inc.

INIT, then for each sound mode (presets.py) the mode preset and variations of it, drawn deterministically from the
mode's ranges. Every sound is rendered (the firmware's own engine source, built here for the host) at C3, C4 and C5,
velocity 127 (accent on): it must be finite, its level is set so its peak is -3 dBFS, a sustained one's DC must be
below -50 dBFS, it must not be silent, and it must differ enough from the sounds already taken. A report goes to report.txt.
    make_presets.py            (deterministic: the same output every run)
"""
import os, random, subprocess, sys, tempfile
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
OUT = os.path.join(ROOT, 'core', 'synth', 'engines', 'Sub2Presets.inc')
sys.path.insert(0, HERE)
import presets as PR  # noqa: E402

SR, BS = 44100, 128
TARGET_PEAK, DC_LIMIT, QUIET, DUP = -3.0, -50.0, -36.0, 1.2
CHOICE = {k for k in PR.ORDER if PR.rng(k)[1] - PR.rng(k)[0] < 8}
INIT = PR.full(PR.INIT, {})


def write_inc(rows):
    lines = ['// Twisted (Phase 2, TWP-F05): SUB2\'s factory sounds. Written by tools/sub2_presets/make_presets.py: do not edit.',
             'struct Preset', '{', '    const char* name;', '    int8_t v[S2_COUNT];', '};',
             f'constexpr std::array<Preset, {len(rows)}> kPresets = {{ {{']
    for n, v in rows:
        lines.append(f'  {{ "{n}", {{ {", ".join(str(v[k]) for k in PR.ORDER)} }} }},')
    lines.append('} };')
    open(OUT, 'w').write('\n'.join(lines) + '\n')


def build(tmp):
    write_inc([('Init', INIT)])  # the renders play INIT with knobs: the build holds INIT as preset 0
    flags = ['-w', '-std=gnu++20', '-O2', '-ffp-contract=off', '-DFMT_HEADER_ONLY', '-DFEATURE_SYNTH', '-DTWISTED_HOST_TEST',
             '-DPLATFORM_IMX', '-I./include', '-I./config', '-I./source', '-I./synth', '-I./synth/engines', '-I./libs',
             '-I../util/include', '-I../util/3rdparty', '-I../synth/include', '-DENGINE_HEADER="Sub2SynthVoice.h"',
             '-DENGINE_CREATE=createSub2Synth']
    exe = os.path.join(tmp, 'seq')
    subprocess.run(['g++'] + flags + ['synth/engines/Sub2SynthVoice.cpp',
                                      os.path.join(ROOT, 'tools/perf/dsp/sub2_assess/sequence.cpp'), '-o', exe],
                   cwd=os.path.join(ROOT, 'core'), check=True)
    return exe


def render(exe, tmp, v, n, held=200, rel=100, vel=127):
    """v: absolute values, played as INIT (preset 0) with knob offsets"""
    ev = ['p:0=0'] + [f'p:{i + 1}={v[k] + 1 if k in CHOICE else v[k] - INIT[k]}' for i, k in enumerate(PR.ORDER)]
    f = os.path.join(tmp, 'x.f32')
    subprocess.run([exe, f] + ev + [f'on:{n}:{vel}', f'b:{held}', f'off:{n}', f'b:{rel}'], check=True)
    return np.fromfile(f, dtype=np.float32).astype(np.float64)


def db(x):
    return 20 * np.log10(max(float(x), 1e-12))


def features(x):
    seg = x[int(0.05 * SR):int(0.55 * SR)]
    X = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))) ** 2
    f = np.fft.rfftfreq(len(seg), 1 / SR)
    edges = np.geomspace(20, 10000, 21)
    bands = np.array([10 * np.log10(np.sum(X[(f >= a) & (f < b)]) + 1e-12) for a, b in zip(edges[:-1], edges[1:])])
    bands -= np.max(bands)
    env = [db(np.sqrt(np.mean(x[int(a * SR):int(b * SR)] ** 2)) + 1e-9)
           for a, b in ((0, .03), (.03, .15), (.15, .45), (.6, .8))]
    return np.concatenate([np.maximum(bands, -60) / 10, (np.array(env) - env[1]) / 10])


def check(exe, tmp, v):
    """(values with the level set, features, None) or (None, None, reason)"""
    v = dict(v)
    for _ in range(3):
        xs = [render(exe, tmp, v, n) for n in (48, 60, 72)]
        if not all(np.all(np.isfinite(x)) for x in xs):
            return None, None, 'not finite'
        peak = max(db(np.max(np.abs(x))) for x in xs)
        if abs(peak - TARGET_PEAK) <= 0.5:
            break
        lvl = max(1, min(127, int(round(v['LEVEL'] * 10 ** ((TARGET_PEAK - peak) / 20)))))
        if lvl == v['LEVEL']:
            break
        v['LEVEL'] = lvl
    if peak > -1.0:
        return None, None, 'too loud'
    x = xs[1]
    held = x[int(0.1 * SR):int(0.5 * SR)]
    if v['SUS'] > 0 and db(np.sqrt(np.mean(held ** 2))) < QUIET:
        return None, None, 'quiet'
    f0 = 440 * 2 ** ((60 + v['TRANS'] - 12 * v['SOCT'] - 69) / 12)
    per = int(round(SR / f0 * np.floor(len(held) * f0 / SR)))
    if v['SUS'] > 0 and per > 0 and db(abs(np.mean(held[:per]))) > DC_LIMIT:  # a decaying note's mean is not an offset
        return None, None, 'DC'
    return v, features(x), None


def main():
    report, rows, feats = [], [], []
    with tempfile.TemporaryDirectory() as tmp:
        exe = build(tmp)
        v, f, why = check(exe, tmp, INIT)
        assert v, why
        rows.append(('Init', v))
        feats.append(f)
        used = {'Init'}
        for mode, over in PR.MODES:
            base = PR.full(PR.INIT, over)
            rnd = random.Random(f'sub2:{mode}')
            words = list(PR.WORDS[mode])
            rnd.shuffle(words)
            taken, tried, skipped = 0, 0, {}
            cands = [(mode, base)]
            while taken < PR.COUNT[mode]:
                if not cands:
                    if tried > 40 * PR.COUNT[mode]:
                        raise SystemExit(f'{mode}: not enough sounds ({taken})')
                    c = dict(base)
                    for k, (lo, hi) in PR.VARY[mode].items():
                        c[k] = rnd.randint(lo, hi)
                    cands.append((None, c))
                name, c = cands.pop(0)
                tried += 1
                v, f, why = check(exe, tmp, c)
                if why is None and any(np.linalg.norm(f - g) < DUP for g in feats):
                    why = 'near-duplicate'
                if why:
                    skipped[why] = skipped.get(why, 0) + 1
                    continue
                if name is None:
                    while words and f'{words[0]} {PR.NOUN[mode]}' in used:
                        words.pop(0)
                    name = f'{words.pop(0)} {PR.NOUN[mode]}' if words else f'{mode} {taken + 1}'
                assert len(name) <= 15 and name not in used, name
                used.add(name)
                rows.append((name, v))
                feats.append(f)
                taken += 1
            line = (f'{mode}: {taken} (tried {tried}); skipped: '
                    + (', '.join(f'{k} {n}' for k, n in sorted(skipped.items())) or 'none'))
            print(line, flush=True)
            report.append(line)
    assert len(rows) == 128, len(rows)
    write_inc(rows)
    report.append(f'{len(rows)} presets; peak {TARGET_PEAK} dBFS at velocity 127 (C3..C5), DC < {DC_LIMIT} dBFS')
    report += [f'  {i:3d} {n:15s} level {v["LEVEL"]}' for i, (n, v) in enumerate(rows)]
    open(os.path.join(HERE, 'report.txt'), 'w').write('\n'.join(report) + '\n')
    print(f'{len(rows)} presets -> {os.path.relpath(OUT, ROOT)}')


if __name__ == '__main__':
    main()
