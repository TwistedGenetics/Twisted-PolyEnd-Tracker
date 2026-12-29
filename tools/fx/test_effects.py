#!/usr/bin/env python3
"""Twisted: the Sample Editor effect plugins on the computer, called block by block as the Tracker calls them.

    python3 tools/fx/test_effects.py        (from the repository root; needs only gcc)

The Analog Kick is compared with Polyend's version sample for sample (tools/fx/analog_kick_gen_before.c).
"""
import ctypes as C
import math
import subprocess
import sys
import tempfile

RATE, BLOCK = 44100, 8192
F1, F2 = C.CFUNCTYPE(C.c_float, C.c_float), C.CFUNCTYPE(C.c_float, C.c_float, C.c_float)


class Host(C.Structure):
    _fields_ = [("rate", C.c_uint32)] + [(n, F1) for n in ("sinf", "cosf", "tanf", "tanhf")] + [("powf", F2)] \
        + [(n, F1) for n in ("expf", "sqrtf", "logf", "log10f")] + [("fminf", F2), ("fmaxf", F2), ("fabsf", F1)] \
        + [("memcpy", C.CFUNCTYPE(C.c_void_p, C.c_void_p, C.c_void_p, C.c_size_t)),
           ("memset", C.CFUNCTYPE(C.c_void_p, C.c_void_p, C.c_int, C.c_size_t)),
           ("rand", C.CFUNCTYPE(C.c_int)), ("extra", C.CFUNCTYPE(None, C.c_uint32, C.c_uint32))]


libm, libc, failed = C.CDLL("libm.so.6"), C.CDLL("libc.so.6"), 0
tmp = tempfile.mkdtemp()


def check(name, ok, detail=""):
    global failed
    failed += not ok
    print(f"{'ok  ' if ok else 'FAIL'}  {name}{'  (' + detail + ')' if detail else ''}")


class Plugin:
    def __init__(self, path):
        so = f"{tmp}/{path.replace('/', '_')}.so"
        subprocess.run(["gcc", "-O2", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function", "-ffp-contract=off", "-shared", "-fPIC", "-Ieditor-fx-sdk",
                        "-o", so, path], check=True)
        self.so, self.seed, self.extra = C.CDLL(so), 1, (0, 0)
        self.so.plugin_set_param.argtypes = [C.c_uint8, C.c_float]
        h = Host(rate=RATE)
        for n, t in Host._fields_[1:]:
            if n == "rand":
                setattr(h, n, t(self.rand))
            elif n == "extra":
                setattr(h, n, t(lambda a, b: setattr(self, "extra", (a, b))))
            else:
                setattr(h, n, C.cast(getattr(libc if n.startswith("mem") else libm, n), t))
        self.h = h

    def rand(self):
        self.seed = (self.seed * 1103515245 + 12345) & 0x7FFFFFFF
        return self.seed

    def run(self, params, chans=None, length=0, block=BLOCK):
        self.seed = 1
        self.so.plugin_init(None, 0, C.byref(self.h))
        for i in range(12):
            self.so.plugin_set_param(i, params[i] if i < len(params) else 0.0)
        n = len(chans[0]) if chans else length
        nch = len(chans) if chans else 2
        src = [(C.c_int16 * n)(*c) for c in chans] if chans else []
        dst = [(C.c_int16 * (n + 1))(*([0] * n + [12345])) for _ in range(nch)]
        P = C.POINTER(C.c_int16)
        done = 0
        while done < n:
            k = min(block, n - done)
            ins = (P * 2)(*[C.cast(C.byref(s, done * 2), P) for s in src]) if chans else None
            outs = (P * 2)(*[C.cast(C.byref(d, done * 2), P) for d in dst])
            got = self.so.plugin_process_block(ins, outs, k, nch)
            assert got == k, (got, k)
            done += k
        assert all(d[n] == 12345 for d in dst), "wrote past the end"
        return [list(d[:n]) for d in dst]


def sine(hz, amp, n=RATE):
    return [round(amp * 32767 * math.sin(2 * math.pi * hz * i / RATE)) for i in range(n)]


def level(x, hz, skip=4410):
    """Amplitude of one frequency, 0 to 1, over whole cycles at 10 Hz steps."""
    x = x[skip:skip + 4410 * ((len(x) - skip) // 4410)]
    re = sum(v * math.cos(2 * math.pi * hz * i / RATE) for i, v in enumerate(x))
    im = sum(v * math.sin(2 * math.pi * hz * i / RATE) for i, v in enumerate(x))
    return 2 * math.hypot(re, im) / len(x) / 32767


db = lambda a: 20 * math.log10(max(a, 1e-9))

# --- D3: Analog Kick
old, new = Plugin("tools/fx/analog_kick_gen_before.c"), Plugin("editor-fx-sdk/effects/analog_kick_gen.c")
for top, sub, decay, click in ((140, 45, 350, .7), (250, 80, 100, 1), (60, 30, 900, 0), (200, 50, 200, .3)):
    a, b = (p.run([top, sub, decay, click], length=88200)[0] for p in (old, new))
    end, fade = decay * RATE // 1000, 221
    same = a[:end - fade] == b[:end - fade]
    step = lambda x: max(abs(x[i] - x[i - 1]) for i in range(end - 2, end + 3))
    curve = max(abs(b[i] - b[i - 1]) for i in range(end - fade, end + 3))
    slope = max(abs(a[i] - a[i - 1]) for i in range(end - 2000, end - fade))
    check(f"kick {top}/{sub} Hz, {decay} ms, click {click}: only the last 5 ms differ", same and a != b)
    check("     ends at zero without a jump", step(b) <= 2 and b[end] == 0 and not any(b[end + 1:]) and curve <= slope + 30,
          f"last step {step(b)}, was {step(a)}; largest step in the fade {curve}, before it {slope}")

# --- The samplers: every one
noise, s = [], 7
for i in range(20000):
    s = (s * 1103515245 + 12345) & 0x7FFFFFFF
    noise.append((s >> 15) % 65536 - 32768)
fx = {n: Plugin(f"editor-fx-sdk/effects/{n}.c") for n in ("amiga_sampler", "eight_bit", "sampler_12bit")}
defaults = {"amiga_sampler": [214, 0, 0, 0, 0], "eight_bit": [8, 0, 0, 0, 100], "sampler_12bit": [0, 0, 0, 0, 20000, 12]}
extremes = {"amiga_sampler": [[124, 1, 2, 1, 18], [856, 0, 0, 1, 18]], "eight_bit": [[3, 1, 1, 24, 100], [3, 0, 1, 24, 50]],
            "sampler_12bit": [[4, 12, 18, 1, 1000, 10], [2, 0, 18, 0, 19750, 13]]}
for n, p in fx.items():
    for par in [defaults[n]] + extremes[n]:
        x = p.run(par, [noise, noise])
        check(f"{n} {par}: both sides alike, repeatable, block size does not matter",
              x[0] == x[1] and x == p.run(par, [noise, noise]) and x[0] == p.run(par, [noise, noise], block=777)[0])
    z = p.run(defaults[n], [[0] * 5000, [0] * 5000])
    check(f"{n}: silence stays silent", not any(z[0]))
    m = p.run(defaults[n], [sine(441, .5)])[0]
    check(f"{n}: pitch and level kept at the default", abs(db(level(m, 441)) - db(.5)) < .3, f"{db(level(m, 441)) - db(.5):+.2f} dB")

# --- TG-037
p = fx["amiga_sampler"]
x = p.run([214, 0, 2, 0, 0], [sine(200, .9)])[0]
check("amiga: 8-bit steps only", len({v for v in x if any(abs(v - 32767 * k / 127) < .51 for k in range(-127, 128))}) > 100
      and sum(any(abs(v - 32767 * k / 127) < .51 for k in range(-127, 128)) for v in x[:3000]) > 1700)
im = lambda per, filt: db(level(p.run([per, filt, 2, 0, 0], [sine(12000, .5)])[0], abs(3546895 / per - 12000)))
check("amiga: raw input folds back, filtered input does not", im(214, 0) > -12 and im(214, 1) < -30, f"{im(214, 0):.1f} and {im(214, 1):.1f} dB")
r = lambda out, led, hz: db(level(p.run([124, 0, out, led, 0], [sine(hz, .5)])[0], hz) / .5)
check("amiga: A500 output is 3 dB down near 4.4 kHz", -4.6 < r(0, 0, 4420) - r(2, 0, 4420) < -2.4, f"{r(0, 0, 4420) - r(2, 0, 4420):.1f} dB")
check("amiga: LED filter is 3 dB down near 3.3 kHz, 12 dB an octave", -3.7 < r(2, 1, 3280) - r(2, 0, 3280) < -2.3
      and -15 < r(2, 1, 6560) - r(2, 0, 6560) < -11, f"{r(2, 1, 3280) - r(2, 0, 3280):.1f}, {r(2, 1, 6560) - r(2, 0, 6560):.1f} dB")

# --- TG-038
p = fx["eight_bit"]
for bits in range(3, 9):
    vals = set(p.run([bits, 0, 0, 0, 100], [sine(50, 1.0)])[0])
    check(f"8-bit: {bits} bits give {2 ** bits - 1} levels", len(vals) == 2 ** bits - 1, str(len(vals)))
check("8-bit: mix 0 is the original, bit for bit", p.run([3, 1, 1, 24, 0], [noise])[0] == noise)
quiet = sine(441, .02)
err = lambda par: math.sqrt(sum((a - b) ** 2 for a, b in zip(p.run(par, [quiet])[0], quiet)) / len(quiet))
check("8-bit: mu-law is cleaner on quiet sounds", err([8, 1, 0, 0, 100]) < err([8, 0, 0, 0, 100]) / 4)
tiny = sine(441, .003)
check("8-bit: a sound below one step is lost without dither and kept with it",
      not any(p.run([8, 0, 0, 0, 100], [tiny])[0]) and abs(level(p.run([8, 0, 1, 0, 100], [tiny])[0], 441) / .003 - 1) < .2)

# --- TG-039
p = fx["sampler_12bit"]
q = [v * 2047 / 32767 for v in p.run([0, 0, 0, 1, 20000, 12], [sine(100, .9)])[0]]
check("12-bit: most samples sit on 12-bit steps", sum(abs(v - round(v)) < .04 for v in q) > .35 * len(q))
im = lambda par, hz, img: db(level(p.run(par, [sine(hz, .5)])[0], img))
sinc = lambda x: math.sin(math.pi * x) / (math.pi * x)


def expected(rate, hz, img):  # the hold, its drawing at 44.1 kHz, and the 4-pole input filter
    return db(.5 * abs(sinc(img / rate) * sinc(img / RATE)) / math.sqrt(1 + (hz / (.45 * rate)) ** 8))


for speed, rate in ((0, 26040), (12, 13020), (7, 26040 * 2 ** (-7 / 12))):
    img = round((rate - 5000) / 10) * 10
    got, want = im([0, speed, 0, 0, 20000, 12], rate - img, img), expected(rate, rate - img, img)
    check(f"12-bit: Speed {speed}: image of 5 kHz at {img} Hz as calculated", abs(got - want) < 1.5, f"{got:.1f}, calculated {want:.1f} dB")
check("12-bit: Cutoff removes it", im([0, 0, 0, 0, 6000, 12], 5000, 21040) < -45)

print(f"\neffects: {failed} failed")
sys.exit(bool(failed))
