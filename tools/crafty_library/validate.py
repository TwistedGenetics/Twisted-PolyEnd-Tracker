# Twisted (TWP-F02): objective checks of one rendered CRAFTY preset (validation render: one note, velocity 100,
# HELD seconds, then the release and tail up to TOTAL seconds). Thresholds per category profile. Listening review of
# the audition files stays with the reviewer and Jamie: these checks catch faults, they do not judge taste.
import numpy as np

from crlib import SR

HELD = 1.5
TOTAL = 7.0
HELD_BLOCKS = int(HELD * SR / 128)
TOTAL_BLOCKS = int(TOTAL * SR / 128)

# target loudness (rms over the measuring window, dBFS), window, longest attack, longest tail to -60 dB after the
# note ends, quietest acceptable level, low-frequency share required (dB, energy under 150 Hz re total) or None
PROFILES = {
    'bass':      dict(target=-13.0, win=(0.10, 1.40), attack=0.025, tail=1.5, floor=-30, lf=-14, tune=(0.2, 1.5)),
    'sub':       dict(target=-13.0, win=(0.10, 1.40), attack=0.015, tail=1.5, floor=-30, lf=-6, tune=(0.2, 1.5)),
    'shortbass': dict(target=-14.0, win=(0.01, 0.30), attack=0.015, tail=2.0, floor=-30, lf=-14, tune=(0.02, 0.3)),
    'pad':       dict(target=-18.0, win=(0.60, 1.45), attack=2.0, tail=5.0, floor=-36, lf=None, tune=(0.6, 1.5)),
    'stab':      dict(target=-16.0, win=(0.01, 0.40), attack=0.015, tail=3.5, floor=-32, lf=None, tune=(0.02, 0.3)),
    'lead':      dict(target=-15.0, win=(0.10, 1.40), attack=0.020, tail=3.5, floor=-32, lf=None, tune=(0.2, 1.5)),
    'pluck':     dict(target=-17.0, win=(0.01, 0.35), attack=0.010, tail=3.5, floor=-34, lf=None, tune=(0.02, 0.3)),
    'fx':        dict(target=-18.0, win=(0.10, 1.45), attack=3.0, tail=5.0, floor=-40, lf=None, tune=(0.2, 1.5)),
}
PEAK_CEILING = -1.0     # dBFS after levelling
DC_LIMIT = 0.02         # |mean| over the held note (-34 dBFS; 9 of the 64 factory presets exceed it, up to 0.18)
GROWTH_LIMIT = 6.0      # dB: the end of the held note against its middle (runaway resonance or feedback)
TUNING_LIMIT = 20.0     # cents


def db(x):
    return 20 * np.log10(max(float(x), 1e-12))


def rms(x):
    return np.sqrt(np.mean(x ** 2)) if len(x) else 0.0


def seg(x, a, b):
    return x[int(a * SR):int(b * SR)]


def level(x, profile):
    w = PROFILES[profile]['win']
    return db(rms(seg(x, *w)))


def tail_time(x):
    """seconds after the note ends until the 50 ms rms stays under -60 dBFS (None: it never does)"""
    start = int(HELD * SR)
    hop = int(0.05 * SR)
    last_loud = None
    for i in range(start, len(x) - hop, hop):
        if db(rms(x[i:i + hop])) > -60:
            last_loud = i
    if last_loud is None:
        return 0.0
    if last_loud + hop >= len(x) - hop:
        return None
    return (last_loud + hop - start) / SR


def attack_time(x):
    """seconds to reach -3 dB of the held note's peak 10 ms rms"""
    hop = int(0.002 * SR)
    win = int(0.010 * SR)
    held = x[:int(HELD * SR)]
    env = np.array([rms(held[i:i + win]) for i in range(0, len(held) - win, hop)])
    if env.max() <= 0:
        return None
    k = np.argmax(env >= env.max() * 0.708)
    return k * hop / SR


def lf_share(x):
    m = seg(x, 0.1, HELD)
    X = np.abs(np.fft.rfft(m * np.hanning(len(m)))) ** 2
    f = np.fft.rfftfreq(len(m), 1 / SR)
    return 10 * np.log10(np.sum(X[f < 150]) / max(np.sum(X[f > 15]), 1e-20))


def tuning(x, note, win=(0.2, HELD)):
    """cents from the note of the fundamental's centre: the power-weighted mean frequency within +-60 cents of the
    note at the octave (-3..+1) holding the most power there (a detuned or unison sound is heard at its centre).
    None: no clear fundamental (unpitched)"""
    m = seg(x, *win)
    n = len(m)
    X = np.abs(np.fft.rfft(m * np.hanning(n), 4 * n)) ** 2
    f = np.fft.rfftfreq(4 * n, 1 / SR)
    expect = 440 * 2 ** ((note - 69) / 12)
    best = None
    for octave in (-3, -2, -1, 0, 1):
        f0 = expect * 2 ** octave
        if f0 < 20:
            continue
        band = (f > f0 * 2 ** (-60 / 1200)) & (f < f0 * 2 ** (60 / 1200))
        p = np.sum(X[band])
        if p <= 0:
            continue
        centre = np.sum(f[band] * X[band]) / p
        if best is None or p > best[0]:
            best = (p, 1200 * np.log2(centre / f0))
    if best is None or best[0] < 0.05 * np.sum(X[f > 15]):
        return None
    return best[1]


def features(x):
    """for near-duplicate detection: spectrum in 24 log bands over the held note, plus the level curve"""
    m = seg(x, 0.05, HELD)
    X = np.abs(np.fft.rfft(m * np.hanning(len(m)))) ** 2
    f = np.fft.rfftfreq(len(m), 1 / SR)
    edges = np.geomspace(30, 16000, 25)
    bands = np.array([np.sum(X[(f >= edges[i]) & (f < edges[i + 1])]) for i in range(24)])
    bands = 10 * np.log10(bands / max(bands.sum(), 1e-20) + 1e-9)
    curve = np.array([db(rms(seg(x, t, t + 0.05))) for t in (0.02, 0.1, 0.3, 0.7, 1.2, 1.6, 2.2)])
    return np.concatenate([bands, (curve - curve.max()) * 0.5])


FIXABLE = ('quiet', 'peak')     # failures levelling (VOLUME) can fix


def check(x, profile, note, pitched=True):
    """x: stereo render. Returns (metrics, failures)."""
    P = PROFILES[profile]
    mono = x.mean(axis=1)
    fails = []
    M = {}
    if not np.all(np.isfinite(x)):
        return {'finite': False}, ['non-finite samples']
    M['peak'] = db(np.max(np.abs(x)))
    M['level'] = level(mono, profile)
    M['dc'] = float(np.mean(seg(mono, 0.1, HELD)))
    M['attack'] = attack_time(mono)
    M['tail'] = tail_time(mono)
    mid = db(rms(seg(mono, 0.4, 0.8)))
    end = db(rms(seg(mono, HELD - 0.25, HELD)))
    M['growth'] = end - mid
    if M['level'] < P['floor']:
        fails.append(f"quiet: {M['level']:.1f} dBFS")
    if M['peak'] > PEAK_CEILING + 0.05:
        fails.append(f"peak {M['peak']:.1f} dBFS")
    if abs(M['dc']) > DC_LIMIT:
        fails.append(f"DC {M['dc']:+.3f}")
    if M['attack'] is None or M['attack'] > P['attack']:
        fails.append(f"attack {M['attack']}")
    if M['tail'] is None or M['tail'] > P['tail']:
        fails.append(f"tail {M['tail']}")
    if M['growth'] > GROWTH_LIMIT and profile not in ('pad', 'fx'):
        fails.append(f"level grows {M['growth']:.1f} dB")
    if P['lf'] is not None:
        M['lf'] = lf_share(mono)
        if M['lf'] < P['lf']:
            fails.append(f"low end {M['lf']:.1f} dB")
    if pitched:
        t = tuning(mono, note, P['tune'])
        M['tuning'] = t
        if t is None or abs(t) > TUNING_LIMIT:
            fails.append(f"tuning {t}")
    return M, fails
