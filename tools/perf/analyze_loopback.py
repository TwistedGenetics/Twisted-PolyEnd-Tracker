#!/usr/bin/env python3
"""Twisted Performance Recovery Programme - real-time audio check (review 02, IR-012).

Finds dropouts, gaps, repeats and clicks in a recording of the Tracker's output while
it plays PL01 (a 1 kHz sine, -12 dBFS, streamed from the SD card).

    python3 analyze_loopback.py recording.wav [--freq 1000] [--self-test]

Record the Tracker's main output into any audio interface (any sample rate, 16 or
24 bit, mono or stereo) for the whole run. The tool:
  1. measures the tone's real frequency in the recording (clock differences between
     the Tracker and the interface are expected and allowed),
  2. runs a sine predictor x[n] = 2cos(w) x[n-1] - x[n-2] over the signal: a clean
     sine leaves almost nothing; any gap, repeat or step leaves a spike,
  3. reports every event with its time, and PASS only if there are none.
The silent start and end of the recording are ignored. Standard library only.
"""
import math
import struct
import sys
import wave


def read_wav(path):
    with wave.open(path, "rb") as w:
        ch, width, rate, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
        raw = w.readframes(n)
    if width == 2:
        vals = struct.unpack("<%dh" % (len(raw) // 2), raw)
        scale = 32768.0
    elif width == 3:
        vals = [int.from_bytes(raw[i:i + 3], "little", signed=True) for i in range(0, len(raw), 3)]
        scale = 8388608.0
    elif width == 4:
        vals = struct.unpack("<%di" % (len(raw) // 4), raw)
        scale = 2147483648.0
    else:
        raise SystemExit(f"unsupported sample width {width}")
    left = [v / scale for v in vals[0::ch]]
    return left, rate


def active_range(x, rate, level):
    """First and last sample where the tone is present (ignores silence at the ends)."""
    win = max(1, rate // 100)
    first = last = None
    for i in range(0, len(x) - win, win):
        peak = max(abs(v) for v in x[i:i + win])
        if peak > level:
            if first is None:
                first = i
            last = i + win
    return first, last


def estimate_freq(x, rate):
    crossings = [i for i in range(1, len(x)) if x[i - 1] < 0 <= x[i]]
    if len(crossings) < 3:
        return None
    # refine with linear interpolation of the first and last crossings
    def frac(i):
        a, b = x[i - 1], x[i]
        return i - 1 + (-a / (b - a) if b != a else 0)
    span = frac(crossings[-1]) - frac(crossings[0])
    return (len(crossings) - 1) * rate / span


def analyse(x, rate, nominal):
    peak = max(abs(v) for v in x) if x else 0.0
    if peak < 0.01:
        return {"verdict": "NO SIGNAL", "events": [], "peak": peak}
    first, last = active_range(x, rate, peak * 0.3)
    # skip the fades at both ends: 100 ms
    first += rate // 10
    last -= rate // 10
    seg = x[first:last]
    f = estimate_freq(seg, rate) or nominal
    k = 2.0 * math.cos(2.0 * math.pi * f / rate)
    amp = peak
    # residual of the sine predictor, normalised to the tone's amplitude
    threshold = 0.04 * amp
    events = []
    hold = 0
    for n in range(2, len(seg)):
        e = seg[n] - k * seg[n - 1] + seg[n - 2]
        if abs(e) > threshold:
            if hold == 0:
                events.append((first + n) / rate)
            hold = rate // 100  # one event per 10 ms
        elif hold > 0:
            hold -= 1
    return {"verdict": "PASS" if not events else "FAIL", "events": events, "peak": peak,
            "freq": f, "seconds": len(seg) / rate, "start": first / rate}


def report(res):
    print(f"verdict: {res['verdict']}")
    print(f"peak level: {20 * math.log10(max(res['peak'], 1e-9)):.1f} dBFS")
    if "freq" in res:
        print(f"tone: {res['freq']:.3f} Hz over {res['seconds']:.1f} s (from {res['start']:.2f} s)")
    print(f"events (gaps / repeats / clicks): {len(res['events'])}")
    for t in res["events"][:200]:
        print(f"  at {t:9.4f} s")


def synth(rate, seconds, f, gap_at=None, gap_ms=0.0, repeat_at=None):
    n = int(rate * seconds)
    out = []
    phase = 0.0
    i = 0
    while len(out) < n:
        t = len(out) / rate
        if gap_at is not None and gap_at <= t < gap_at + gap_ms / 1000.0:
            out.append(0.0)  # buffer of zeros, like a missed block
        else:
            out.append(0.25 * math.sin(phase))
            phase += 2 * math.pi * f / rate
        if repeat_at is not None and abs(t - repeat_at) < 0.5 / rate:
            phase -= 2 * math.pi * f / rate * 128  # 128 samples played twice
        i += 1
    return out


def self_test():
    ok = True
    for name, kwargs, expect in [
        ("clean", {}, 0),
        ("2.9 ms gap", {"gap_at": 1.5, "gap_ms": 2.9}, 1),
        ("128-sample repeat", {"repeat_at": 2.25}, 1),
    ]:
        x = [0.0] * 4800 + synth(48000, 3.0, 1000.3, **kwargs) + [0.0] * 4800
        res = analyse(x, 48000, 1000.0)
        n = len(res["events"])
        good = (n == 0) if expect == 0 else (n >= 1)
        ok &= good
        print(f"self-test {name}: {n} events -> {'ok' if good else 'WRONG'}")
    print("self-test", "passed" if ok else "FAILED")
    return 0 if ok else 1


def main(argv):
    if "--self-test" in argv:
        return self_test()
    if not argv:
        print(__doc__)
        return 2
    freq = 1000.0
    if "--freq" in argv:
        freq = float(argv[argv.index("--freq") + 1])
    x, rate = read_wav(argv[0])
    res = analyse(x, rate, freq)
    report(res)
    return 0 if res["verdict"] == "PASS" else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
