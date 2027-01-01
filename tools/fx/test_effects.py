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
           ("rand", C.CFUNCTYPE(C.c_int)), ("extra", C.CFUNCTYPE(None, C.c_uint32, C.c_uint32)),
           ("read_file", C.CFUNCTYPE(C.c_int32, C.c_char_p, C.c_void_p, C.c_uint32)),
           ("write_file", C.CFUNCTYPE(C.c_int32, C.c_char_p, C.c_void_p, C.c_uint32)),
           ("second", C.CFUNCTYPE(C.c_void_p, C.POINTER(C.c_uint32), C.POINTER(C.c_uint8))),
           ("file_path", C.CFUNCTYPE(C.c_char_p, C.c_uint8)), ("text", C.CFUNCTYPE(C.c_char_p, C.c_uint8))]


libm, libc, failed = C.CDLL("libm.so.6"), C.CDLL("libc.so.6"), 0
tmp = tempfile.mkdtemp()


def check(name, ok, detail=""):
    global failed
    failed += not ok
    print(f"{'ok  ' if ok else 'FAIL'}  {name}{'  (' + detail + ')' if detail else ''}")


class Plugin:
    def __init__(self, path, scratch=0):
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
            elif n == "second":
                setattr(h, n, t(self.second))
            elif n == "text":
                setattr(h, n, t(lambda i: self.words))
            elif n in ("read_file", "write_file", "file_path"):
                pass  # none of the effects uses them
            else:
                setattr(h, n, C.cast(getattr(libc if n.startswith("mem") else libm, n), t))
        self.h, self.words, self.sample = h, b"", None
        self.scratch, self.scratch_size = (C.create_string_buffer(scratch + 16) if scratch else None), scratch

    def second(self, frames, channels):  # the file chosen for a File parameter: one list per side
        frames[0], channels[0] = (len(self.sample[0]), len(self.sample)) if self.sample else (0, 0)
        if not self.sample:
            return None
        flat = [v for f in zip(*self.sample) for v in f]
        self.keep = (C.c_int16 * len(flat))(*flat)
        return C.addressof(self.keep)

    def rand(self):
        self.seed = (self.seed * 1103515245 + 12345) & 0x7FFFFFFF
        return self.seed

    def run(self, params, chans=None, length=0, block=BLOCK, tail=False):
        self.seed = 1
        self.extra = (0, 0)
        if self.scratch:
            C.memset(self.scratch, 0, self.scratch_size)
            C.memset(C.addressof(self.scratch) + self.scratch_size, 0x5A, 16)
        self.so.plugin_init(self.scratch, self.scratch_size, C.byref(self.h))
        for i in range(12):
            self.so.plugin_set_param(i, params[i] if i < len(params) else 0.0)
        if length is None:  # a generator that says itself how long it is
            length = sum(self.extra)
        body = len(chans[0]) if chans else length
        n = body + (self.extra[1] if tail else 0)  # what the effect adds at the end: there it gets no input
        nch = len(chans) if chans else 2
        src = [(C.c_int16 * n)(*c) for c in chans] if chans else []
        dst = [(C.c_int16 * (n + 1))(*([0] * n + [12345])) for _ in range(nch)]
        P = C.POINTER(C.c_int16)
        done = 0
        while done < n:
            k = min(block, (body if done < body else n) - done)
            ins = (P * 2)(*[C.cast(C.byref(s, done * 2), P) for s in src]) if chans and done < body else (P * 2)() if chans else None
            outs = (P * 2)(*[C.cast(C.byref(d, done * 2), P) for d in dst])
            got = self.so.plugin_process_block(ins, outs, k, nch)
            assert got == k, (got, k)
            done += k
        assert all(d[n] == 12345 for d in dst), "wrote past the end"
        assert not self.scratch or self.scratch.raw[self.scratch_size:self.scratch_size + 16] == b"Z" * 16, "wrote past its memory"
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

# --- CE-038, CE-039, CE-040: Polyend's three effects that use a second file or a text
p = Plugin("editor-fx-sdk/effects/cross_mod.c")
check("cross-mod: without a second sample nothing changes", p.run([0, 1, 0, 75], [noise, quiet[:20000]]) == [noise, quiet[:20000]])
p.sample = [sine(1000, .3)]
check("cross-mod: mix 0 is the original to within one step", max(abs(a - b) for a, b in zip(p.run([1, 0, 0, 0], [noise])[0], noise)) <= 1)
x = p.run([1, 0, 0, 100], [[0] * RATE])[0]
check("cross-mod: Layer adds the second sample at its level (-3 dB)", abs(db(level(x, 1000)) - db(.3 * .707)) < .3, f"{db(level(x, 1000)):.1f} dB")
x = p.run([1, 0, 12, 100], [[0] * RATE])[0]
check("cross-mod: Pitch +12 plays it an octave up", level(x, 2000) > .15 and level(x, 1000) < .01)
for mode in range(5):
    x = p.run([1, mode, 5, 100], [noise, noise])
    check(f"cross-mod: mode {mode}: repeatable, block size does not matter", x == p.run([1, mode, 5, 100], [noise, noise], block=777) and any(x[0]))

p = Plugin("editor-fx-sdk/effects/convolution_reverb.c", 376832)
check("convolution: without a file nothing changes", p.run([0, 100, 0, 50, 20000], [noise])[0] == noise)
p.sample = [[32767] + [0] * 999]
x = p.run([1, 100, 0, 100, 20000], [sine(441, .3), sine(882, .3)])
gain = level(x[0], 441) / .3
rest = max(abs(a - gain * b) for a, b in zip(x[0], sine(441, .3)))
check("convolution: a single click as the room gives the sound back", rest < 40 and level(x[1], 882) / .3 > .9 * gain, f"gain {gain:.2f}, largest difference {rest:.0f} of 32768")
p.sample = [[0] * 1000 + [32767] + [0] * 999]
x = p.run([1, 100, 0, 100, 20000], [[0] * 100 + [20000] + [0] * 9900])[0]
check("convolution: an echo 1,000 samples late is 1,000 samples late", max(range(len(x)), key=lambda i: abs(x[i])) in (100, 1100), str(max(range(len(x)), key=lambda i: abs(x[i]))))
p.sample = [noise * 6, noise * 6]
x = p.run([1, 100, 60, 100, 500], [noise, noise])
check("convolution: the longest file, repeatable", x == p.run([1, 100, 60, 100, 500], [noise, noise]) and any(x[0]))

p = Plugin("editor-fx-sdk/effects/long_reverb.c", 378880)
check("long reverb: without a file nothing changes", p.run([0, 100, 0, 50, 20000, 0], [noise])[0] == noise)
for length, rate, delay in ((0, 2, 32), (1, 4, 64)):  # the delay of its two filters: under 1.5 ms
    p.sample = [[32767] * 3 + [0] * 3000]
    x = p.run([1, 100, 0, 100, 20000, length], [sine(441, .3), sine(882, .3)])
    g = [db(level(p.run([1, 100, 0, 100, 20000, length], [sine(f, .3)])[0], f, 8820) / .3) for f in (100, 1000, 3500)]
    check(f"long reverb /{rate}: a click as the room gives the sound back, level up to 3.5 kHz", max(g) - min(g) < 2 and level(x[1], 882) > 0, " ".join(f"{v:+.1f}" for v in g) + " dB")
    leak = max(level(p.run([1, 100, 0, 100, 20000, length], [sine(f, .3)])[0], abs(f - 44100 // rate * k)) for f in (15000, 19000) for k in (1, 2))
    check(f"long reverb /{rate}: nothing folds back", db(leak / .3) < -40, f"{db(leak / .3):.0f} dB")
    far = 40000 * rate // 2
    p.sample = [[0] * far + [32767] * 4 + [0] * 999]
    x = p.run([1, 100, 0, 100, 20000, length], [[0] * 100 + [20000] * 4 + [0] * 100000])[0]
    at = max(range(len(x)), key=lambda i: abs(x[i]))
    check(f"long reverb /{rate}: an echo {far / 44100:.2f} s late is there", abs(at - far - 100 - delay) <= 8, f"{at - far - 100} samples more")
p.sample = [noise * 6, noise * 6]
a, b = p.run([1, 100, 60, 40, 5000, 0], [noise, noise]), p.run([1, 100, 60, 40, 5000, 0], [noise, noise], block=777)
off = max(abs(u - v) for c in (0, 1) for u, v in zip(a[c], b[c]))
check("long reverb: the longest file; block size does not matter", off <= 16 and len(a[0]) == len(b[0]) and any(a[0]), f"{off} of 32768")
check("long reverb: Mix 0 is the original", p.run([1, 100, 0, 0, 20000, 1], [noise])[0][:len(noise)] == noise)

p = Plugin("editor-fx-sdk/effects/speech_gen.c", 16384)
par = [1, 0, 0, 110, 150, 100, 100, 0]
seen = []
for words in (b"HELLO WORLD", b"JUNGLE", b"THIS IS A MUCH LONGER SENTENCE FOR THE TRACKER TO SAY OUT LOUD OK", b"", b"?!. 123"):
    p.words = words
    x = p.run(par, length=None)
    n = len(x[0])
    check(f"speech: {words.decode()!r}: {n / RATE:.2f} s, sides alike, repeatable", x[0] == x[1] and x == p.run(par, length=None) and 4410 <= n <= 441000)
    seen.append((n, max(map(abs, x[0]))))
check("speech: a longer text is longer, and it can be heard", seen[1][0] < seen[0][0] < seen[2][0] and min(v for _, v in seen[:3]) > 3000, str(seen))

# --- TG-041, 045 to 054, 059, 061, 062: Twisted's own
sys.path.insert(0, "editor-fx-sdk")
from ptfx_builder import parse_params_from_source  # noqa: E402

own = {"reese_gen": 0, "sub_808_gen": 0, "rave_stab_gen": 0, "drum_bus": 0, "tape_stop": 532480, "tape_machine": 16384, "freq_shift": 0, "mid_side": 0,
       "fm_perc_gen": 0, "multiband_drive": 0, "resonator_bank": 131072,
       "reverse_reverb": 294912, "granular_cloud": 262144, "spectral_freeze": 229632, "wavetable_maker": 16384, "parallel_comp": 0, "break_enhancer": 0, "wavetable_morph": 0, "variable_rate": 0}
gens = ("reese_gen", "sub_808_gen", "rave_stab_gen", "fm_perc_gen", "wavetable_maker")
rnd = __import__("random").Random(5)
P, first, ranges = {}, {}, {}
hit = lambda n=RATE: [round(30000 * math.exp(-(i % 11025) / 1500) * math.sin(2 * math.pi * (180 if i // 11025 % 2 else 60) * (i % 11025) / RATE)) for i in range(n)]
for n, scratch in own.items():
    text = open(f"editor-fx-sdk/effects/{n}.c").read()
    pars = parse_params_from_source(text)
    table = [[float(v.rstrip("f")) for v in row.split(",")] for row in __import__("re").findall(r"\{ ([-0-9., f]+) \}", text.split("kRange")[1].split(";")[0])]
    ranges[n] = pars
    first[n] = [q["default"] for q in pars]
    check(f"{n}: the two tables agree", table == [[q["min"], q["max"], q["default"]] for q in pars])
    P[n] = Plugin(f"editor-fx-sdk/effects/{n}.c", scratch)
    ok = steady = True
    for k in range(6):
        par = first[n] if k == 0 else [q["min"] if k == 1 else q["max"] if k == 2 else q["min"] + round(rnd.random() * (q["max"] - q["min"]) / (q["step"] or 1)) * (q["step"] or 1) for q in pars]
        if n in gens:
            if n == "reese_gen":
                par[3] = 1
            if n == "fm_perc_gen":
                par[4] = min(par[4], 1000)
            if n == "sub_808_gen":
                par[3] = min(par[3], 1000)
            x = P[n].run(par, length=None)
            ok &= x == P[n].run(par, length=None, block=777) and len(x[0]) > 800
            steady &= max(map(abs, x[0])) > 1000 and max(map(abs, x[0])) <= 32767 and abs(sum(x[0]) / len(x[0])) < (1500 if n in ("sub_808_gen", "fm_perc_gen") else 700)
        else:
            x = P[n].run(par, [noise, hit(20000)])
            ok &= x == P[n].run(par, [noise, hit(20000)], block=777)
            m = P[n].run(par, [noise])
            steady &= len(m) == 1
    check(f"{n}: repeatable, block size does not matter, also at the ends of every range", ok)
    check(f"{n}: a sound without DC" if n in gens else f"{n}: mono works", steady)
    if n not in gens and n != "tape_machine":
        check(f"{n}: silence stays silent", not any(map(any, P[n].run(first[n], [[0] * 9000, [0] * 9000]))))

p = P["reese_gen"]
for par in ([33, 3, 25, 1, 900, 20, 1, 2, 6, 50, 0, 0], [40, 7, 100, 2, 3000, 90, 3, 5, 20, 0, 100, 0], [28, 5, 60, 1, 500, 60, 2, 1, 0, 100, 50, 1]):
    x = p.run(par, length=None)[0]
    inside = max(abs(2 * x[i] - x[i - 1] - x[i + 1]) for i in range(1, len(x) - 1))
    seam = max(abs(2 * x[-1] - x[-2] - x[0]), abs(2 * x[0] - x[-1] - x[1]))
    check("reese: loops without a click", seam <= inside, f"bend at the seam {seam}, most inside {inside}")
x = p.run([33, 1, 0, 1, 8000, 0, 0, 1, 0, 0, 0, 0], length=None)[0]
check("reese: one voice is its note (55 Hz)", level(x, 55, 0) > 5 * level(x, 60, 0) and level(x, 55, 0) > .1)
alias = lambda x, hz: max(level(x, f, 0) for f in range(15010, 21000, 370) if f % hz > 3 and hz - f % hz > 3)
x = p.run([60, 1, 0, 1, 8000, 0, 3, 1, 0, 0, 0, 0], length=None)[0]
check("reese: no aliasing to speak of", db(alias(x, 262)) - db(level(x, 262, 0)) < -55, f"{db(alias(x, 262)) - db(level(x, 262, 0)):.0f} dB")

p = P["sub_808_gen"]
x = p.run([33, 0, 40, 1000, 0, 0, 0, 1], length=None)[0]
check("808: without drop, drive and click a clean sine at its note", level(x, 55, 0) > .8 and db(level(x, 110, 0)) - db(level(x, 55, 0)) < -40, f"{db(level(x, 110, 0)) - db(level(x, 55, 0)):.0f} dB")
x = p.run([33, 24, 40, 1000, 12, 50, 0, 0], length=None)[0]
check("808: ends at zero", x[-1] == 0 and max(map(abs, x[-20:])) < 60)

p = P["rave_stab_gen"]
x = p.run([48, 1, 0, 0, 1000, 6000, 0, 0, 0, 0, 0, 0], length=None)[0]
mid = 440 * 2 ** ((48 - 69) / 12)
near = lambda x, hz: abs(sum(v * complex(math.cos(2 * math.pi * hz * i / RATE), math.sin(2 * math.pi * hz * i / RATE)) for i, v in enumerate(x)))
check("stab: a minor chord has its minor third and no major one", near(x, mid * 2 ** (3 / 12)) > 10 * near(x, mid * 2 ** (4 / 12)))
check("stab: ends at zero", abs(x[-1]) <= 1)

p = P["drum_bus"]
check("drum bus: all at zero, or mix 0, is the original", p.run([0, 0, 0, 0, 0, 0, 100, 0], [noise, noise]) == [noise, noise] and p.run([12, 100, 24, 12, 12, 12, 0, 80], [noise]) == [noise])
h = hit()
crest = lambda x: max(map(abs, x)) / math.sqrt(sum(v * v for v in x) / len(x))
soft = [v if i // 11025 % 2 == 0 else round(v * .35) for i, v in enumerate(h)]
apart = lambda x: max(map(abs, x[22050:33075])) / max(map(abs, x[11025:22050]))
check("drum bus: Glue brings loud and soft hits together", apart(p.run([0, 100, 0, 0, 0, 0, 100, 0], [soft])[0]) < .75 * apart(soft), f"{apart(soft):.2f} to 1, then {apart(p.run([0, 100, 0, 0, 0, 0, 100, 0], [soft])[0]):.2f} to 1")
check("drum bus: Drive makes it denser", crest(p.run([0, 0, 18, 0, 0, 0, 100, 0], [h])[0]) < .85 * crest(h))
half = [v // 4 for v in h]
start = lambda x: max(abs(v) for v in x[11025:11025 + 300])
check("drum bus: Punch lifts the start of a hit", start(p.run([9, 0, 0, 0, 0, 0, 100, 0], [half])[0]) > 1.4 * start(half))
r = lambda par, hz: db(level(p.run(par, [sine(hz, .1)])[0], hz) / .1)
check("drum bus: Low and High do what they say", 4.5 < r([0, 0, 0, 6, 0, 0, 100, 0], 40) < 6.2 and abs(r([0, 0, 0, 6, 0, 0, 100, 0], 2000)) < .3 and 3.5 < r([0, 0, 0, 0, 6, 0, 100, 0], 15000) < 6.2 and abs(r([0, 0, 0, 0, 6, 0, 100, 0], 200)) < .3)

p = P["break_enhancer"]
check("break enhancer: all at zero, or mix 0, is the original", p.run([0, 0, 0, 0, 0, 0, 100], [noise, noise]) == [noise, noise] and p.run([12, 12, 100, 100, 100, 12, 0], [noise]) == [noise])
part = lambda x, n, d=2000: math.sqrt(sum(v * v for v in x[n * 11025:n * 11025 + d]) / d) + 1e-9  # the start of hit n: 0 and 2 low, 1 and 3 higher
both = [v // 3 for v in hit()]
was, k, sn = both, p.run([12, 0, 0, 0, 0, 0, 100], [both])[0], p.run([0, 12, 0, 0, 0, 0, 100], [both])[0]
lift = lambda x, n: db(part(x, n) / part(was, n))
high = [round(10000 * math.exp(-(i % 11025) / 900) * math.sin(2 * math.pi * 1000 * (i % 11025) / RATE)) for i in range(RATE)]
kh, sh = p.run([12, 0, 0, 0, 0, 0, 100], [high])[0], p.run([0, 12, 0, 0, 0, 0, 100], [high])[0]
at = lambda x, y, n, d=2000: db(part(x, n, d) / part(y, n, d))
check("break enhancer: Kick lifts kicks and not a snare's tone, Snare the other way round", lift(k, 2) > 2.5 and abs(at(kh, high, 1)) < .6 and at(sh, high, 1) > 2.5 and lift(sn, 2) < lift(k, 2) - 1.5, f"{lift(k, 2):.1f}, {at(kh, high, 1):.1f}, {at(sh, high, 1):.1f}, {lift(sn, 2):.1f} dB")
quiet = [v if i // 11025 % 2 == 0 else round(v * .05) for i, v in enumerate(hit())]
g = p.run([0, 0, 100, 0, 0, 0, 100], [quiet])[0]
check("break enhancer: Ghosts lifts the quiet hits only", at(g, quiet, 1) > 6 and abs(at(g, quiet, 2, 700)) < .5, f"{at(g, quiet, 1):.1f} and {at(g, quiet, 2, 700):.1f} dB")
tail = lambda x: math.sqrt(sum(v * v for v in x[22050 + 5000:22050 + 9000]) / 4000)
t = p.run([0, 0, 0, 0, 100, 0, 100], [hit()])[0]
check("break enhancer: Tighten takes the ring away, not the hit", db(tail(t) / tail(hit())) < -9 and abs(at(t, hit(), 2, 700)) < .5, f"{db(tail(t) / tail(hit())):.1f} and {at(t, hit(), 2, 700):.1f} dB")
a8 = p.run([0, 0, 0, 100, 0, 0, 100], [sine(7000, .1)])[0]
check("break enhancer: Hats adds overtones above, and leaves low sounds alone", level(a8, 14000) > .002 and level(p.run([0, 0, 0, 100, 0, 0, 100], [sine(200, .3)])[0], 200) < .305 and abs(sum(a8) / len(a8)) < 40, f"{level(a8, 14000):.4f} at 14 kHz")
full = p.run([12, 12, 100, 100, 100, 12, 100], [noise, noise[::-1]])
check("break enhancer: both sides move together", p.run([12, 12, 100, 0, 50, 0, 100], [both, both])[0] == p.run([12, 12, 100, 0, 50, 0, 100], [both, both])[1] and len(full[0]) == len(noise))

p = P["variable_rate"]  # TG-040
part = lambda x, a, b, hz: db(max(level(x[a:b], hz, 0), 1e-6))
for khz in (4, 10, 20):
    flat = p.run([khz, khz, 1000, 0, 0, 100], [sine(441, .5)])[0]
    check(f"variable rate: a still rate of {khz} kHz folds a tone to its image, and the filter stops that",
          part(flat, 4000, 30000, abs(khz * 1000 - 441)) > -55 and part(p.run([khz, khz, 1000, 0, 2, 100], [sine(441, .5)])[0], 4000, 30000, khz * 1000 - 441) < part(flat, 4000, 30000, khz * 1000 - 441) - 15)
x = p.run([40, 3, 800, 0, 2, 100], [sine(5000, .5, 66150)])[0]
check("variable rate: open at the start, closed at the end", part(x, 0, 4410, 5000) > -12 and part(x, 45000, 60000, 5000) < -50, f"{part(x, 0, 4410, 5000):.1f}, {part(x, 45000, 60000, 5000):.1f} dB")
x = p.run([40, 3, 300, 1, 2, 100], [sine(5000, .5, 66150)])[0]
check("variable rate: to and fro comes back", part(x, 24255, 28665, 5000) > -14 and part(x, 11025, 15435, 5000) < -40, f"{part(x, 24255, 28665, 5000):.1f}, {part(x, 11025, 15435, 5000):.1f} dB")
x = p.run([30, 6, 1000, 0, 1, 100], [sine(441, .5)])[0]
check("variable rate: pitch and level stay", abs(part(x, 0, len(x), 441) - db(.5)) < .4, f"{part(x, 0, len(x), 441) - db(.5):+.2f} dB")
check("variable rate: mix 0 is the original", p.run([30, 6, 100, 2, 1, 0], [noise])[0] == [max(-32767, v) for v in noise])
p = P["tape_stop"]
s = sine(441, .5, 44100)
x = p.run([0, 200, 400, 1], [s])[0]
check("tape stop: untouched before, silent after", x[:8820] == s[:8820] and not any(x[8820 + 17640:]))
cross = lambda x, a, b: sum(1 for i in range(a, b) if x[i - 1] < 0 <= x[i])
check("tape stop: slower and slower", cross(x, 8820, 11820) > cross(x, 14000, 17000) > cross(x, 21000, 24000) > 0)
x = p.run([1, 0, 400, 1], [s])[0]
check("tape start: from standing to full speed", cross(x, 1, 4000) < cross(x, 8000, 12000) < cross(x, 24000, 28000) and abs(level(x[20000:], 441, 0) / .5 - 1) < .02)
x = p.run([1, 0, 2900, 3], [sine(441, .5, 6 * RATE)] * 2)[0]
check("tape start: the longest time, full speed at the end", abs(level(x[4 * RATE:], 441, 0) / .5 - 1) < .02)

p = P["tape_machine"]
check("tape: mix 0 is the original", p.run([6, 15, 10, 12000, 2, 10, 1, 0], [noise]) == [noise])
r = lambda par, hz, a=.05: db(level(p.run(par, [sine(hz, a)])[0], hz) / a)
check("tape: at rest nearly flat, Treble takes the top away", abs(r([0, 0, 0, 18000, 0, 0, 1, 100], 1000)) < .3 and r([0, 0, 0, 4000, 0, 0, 1, 100], 12000) < -8)
check("tape: quiet sounds come up by 2 dB at 6 dB of drive", abs(r([6, 0, 0, 18000, 0, 0, 1, 100], 1000, .01) - 20 * math.log10((10 ** (6 / 20) - 1) / math.tanh(10 ** (6 / 20) - 1))) < .4)
third = lambda hz: db(level(p.run([12, 0, 0, 18000, 0, 0, 1, 100], [sine(hz, .4)])[0], 3 * hz)) - db(level(p.run([12, 0, 0, 18000, 0, 0, 1, 100], [sine(hz, .4)])[0], hz))
check("tape: treble saturates before bass", third(4000) > third(100) - 12 and third(100) < -10, f"{third(100):.0f} and {third(4000):.0f} dB")
hiss = p.run([0, 0, 0, 18000, 0, 100, 1, 100], [[0] * 20000])[0]
check("tape: hiss is soft, and gone at 0", 10 < max(map(abs, hiss)) < 300 and not any(p.run([12, 100, 100, 18000, 6, 0, 4, 100], [[0] * 9000])[0]))

p = P["freq_shift"]
check("shifter: mix 0 is the original", p.run([500, 0, 50, 0, 0], [noise]) == [noise])
for hz, by in ((1000, 200), (1000, -200), (5000, 1500), (100, 60)):
    x = p.run([by, 0, 0, 0, 100], [sine(hz, .5)])[0]
    check(f"shifter: {hz} Hz by {by:+d}", abs(db(level(x, hz + by) / .5)) < .3 and db(level(x, hz - by) / .5) < -35 and db(level(x, hz) / .5) < -40, f"{db(level(x, hz + by) / .5):.2f} dB, wrong side {db(level(x, hz - by) / .5):.0f} dB")
x = p.run([200, 0, 0, 1, 100], [sine(1000, .5), sine(1000, .5)])
check("shifter: Opposite sends the sides apart", level(x[0], 1200) > .4 and level(x[1], 800) > .4)

p = P["mid_side"]
two = [noise, hit(20000)]
check("mid side: at zero the original", p.run([0, 0, 0], two) == two)
x = p.run([0, -48, 0], two)
check("mid side: without sides both are the same", x[0] == x[1])
a, b = sine(50, .4), sine(50, .4)
b = [-v for v in b]
x = p.run([0, 0, 200], [a, b])
y = p.run([0, 0, 200], [sine(3000, .4), [-v for v in sine(3000, .4)]])
check("mid side: MonoLo takes the bass out of the sides only", db(level(x[0], 50) / .4) < -20 and abs(db(level(y[0], 3000) / .4)) < .2)

p = P["fm_perc_gen"]
x = p.run([69, 1, 0, 80, 1000, 0, 30, 0, 5000, 0], length=None)[0]
check("fm: without FM a clean sine that dies away", near(x, 440) > 50 * near(x, 880) and abs(x[-1]) <= 1 and max(map(abs, x[40000:])) < 400)
x = p.run([69, 2, 2, 1000, 1000, 0, 30, 0, 5000, 0], length=None)[0]
check("fm: partials at the note plus and minus the ratio", near(x, 1320) > 20 * near(x, 1100) and near(x, 440) > 20 * near(x, 660))

p = P["multiband_drive"]
check("multiband: nothing driven, or mix 0, is the original", p.run([0, 0, 0, 120, 2500, 0, 0, 100], [noise]) == [noise] and p.run([20, 20, 20, 120, 2500, 2, 6, 0], [noise]) == [noise])
flat = [db(level(p.run([0, 0, 0, 120, 2500, 0, -6, 100], [sine(hz, .5)])[0], hz) / .5) + 6 for hz in (30, 90, 120, 200, 600, 1500, 2500, 4000, 9000)]
check("multiband: the bands add up to the original level", max(map(abs, flat)) < .1, f"{max(map(abs, flat)):.2f} dB at most")
dirt = lambda par, hz: db(level(p.run(par, [sine(hz, .5)])[0], 3 * hz) / .5)
check("multiband: only the band that is driven gets harmonics", dirt([0, 24, 0, 200, 2500, 0, 0, 100], 50) < -50 and dirt([0, 24, 0, 200, 2500, 0, 0, 100], 700) > -20, f"{dirt([0, 24, 0, 200, 2500, 0, 0, 100], 50):.0f} and {dirt([0, 24, 0, 200, 2500, 0, 0, 100], 700):.0f} dB")

p = P["resonator_bank"]
check("resonator: mix 0 is the original", p.run([48, 1, 1, 60, 50, 0, 0], [noise]) == [noise])
click = [30000] + [0] * (2 * RATE - 1)
for note, bright in ((33, 90), (48, 60), (69, 60), (81, 100), (60, 30)):
    x = p.run([note, 0, 4, bright, 0, 12, 100], [click])[0]
    hz = 440 * 2 ** ((note - 69) / 12)
    best = max((near(x[2000:46100], hz * 2 ** (c / 1200)), c) for c in range(-30, 31, 3))[1]
    check(f"resonator: note {note}, Bright {bright}: in tune", abs(best) <= 6, f"{best:+d} cents")
x = p.run([57, 0, 1, 100, 0, 12, 100], [click])[0]
power = lambda x, a: 10 * math.log10(sum(v * v for v in x[a:a + 4410]) / 4410 + 1e-9)
check("resonator: rings as long as set (60 dB in 1 s)", 24 < power(x, 2205) - power(x, 24255) < 36, f"{power(x, 2205) - power(x, 24255):.0f} dB in half a second")
x = p.run([84, 6, 10, 100, 100, 24, 100], [noise * 4, noise * 4])
check("resonator: the longest ring on noise stays in bounds and does not grow", power(x[0], 70000) - power(x[0], 40000) < 3)

rms = lambda x: math.sqrt(sum(v * v for v in x) / max(len(x), 1))
p = P["reverse_reverb"]
burst = [0] * 60000 + noise[:2000] + [0] * 40000
d = 700 * RATE // 1000
x = p.run([700, 6000, 0, 100, 0], [burst], tail=True)[0]
check("reverse reverb: as much longer as the swell", len(x) == len(burst) + d)
dry = p.run([700, 6000, 0, 100, -24], [burst], tail=True)[0]
check("reverse reverb: the sound comes a swell later, whole", max(abs(a - b) for a, b in zip(dry[60000 + d:62000 + d], burst[60000:62000])) < 3500)
wet = p.run([700, 6000, 0, 0, 0], [burst], tail=True)[0]
steps = [rms(wet[60000 + k * d // 5:60000 + (k + 1) * d // 5]) for k in range(5)]
check("reverse reverb: swells up to the hit and is gone after it", not any(wet[:59000]) and steps == sorted(steps) and steps[4] > 8 * steps[0] and rms(wet[63000 + d:]) < .02 * steps[4], ", ".join(f"{v:.0f}" for v in steps))
check("reverse reverb: Width 0 is the same on both sides, 100 is not", (lambda a, b: a[0] == a[1] and b[0] != b[1])(p.run([300, 6000, 0, 0, 0], [burst, burst]), p.run([300, 6000, 100, 0, 0], [burst, burst])))
check("reverse reverb: repeatable with its end, any block size", p.run(first["reverse_reverb"], [noise, hit(20000)], tail=True) == p.run(first["reverse_reverb"], [noise, hit(20000)], block=777, tail=True))

p = P["granular_cloud"]
check("cloud: mix 0 is the original", p.run([120, 40, 300, 0, 0, 20, 80, 1, 0, 0], [noise]) == [noise])
for note in (-12, 0, 7, 12):
    x = p.run([300, 30, 200, note, 0, 0, 0, 1, 0, 100], [sine(440, .5)])[0]
    hz = 440 * 2 ** (note / 12)
    check(f"cloud: pitch {note:+d}", near(x[20000:42050], hz) > 4 * max(near(x[20000:42050], hz * 1.2), near(x[20000:42050], hz / 1.2)), "")
a, b = ([p.run([120, 40, 300, 0, 50, 50, 80, k, 2000, 100], [noise, noise], block=q, tail=True) for q in (BLOCK, 777)] for k in (1, 2))
check("cloud: with Tail repeatable, any block size; another Take is another cloud", a[0] == a[1] and b[0] == b[1] and a[0] != b[0])
t = a[0][0][len(noise):]
check("cloud: the tail goes on, dies away and ends at nothing", len(t) == 2 * RATE and rms(t[:8820]) > 300 > 0 and rms(t[:22050]) > 1.5 * rms(t[-22050:]) and max(map(abs, t[-20:])) < 40, f"{rms(t[:22050]):.0f} to {rms(t[-22050:]):.0f}")
loud = [rms(p.run([size, n, 300, 0, 0, 0, 0, 1, 0, 100], [noise * 2])[0][30000:]) / rms(noise) for size, n in ((50, 20), (120, 40), (400, 100))]
whole = [32767, -32768, 20000, -20001, 1] * 3000
check("cloud, freeze: a sound at full level passes untouched", p.run([120, 40, 300, 0, 0, 20, 80, 1, 0, 0], [whole]) == [[max(v, -32767) for v in whole]] and P["spectral_freeze"].run(first["spectral_freeze"], [whole], tail=True)[0][:15000] == [max(v, -32767) for v in whole])
check("cloud: about as loud with few grains as with many", max(loud) / min(loud) < 2.2, ", ".join(f"{v:.2f}" for v in loud))

p = P["spectral_freeze"]
chord = [a + b for a, b in zip(sine(220, .2), sine(330, .2))]
x = p.run([0, 200, 4000, 0, 0], [chord], tail=True)[0]
check("freeze: the sample first, untouched, then 4 seconds", x[:RATE] == chord and len(x) == 5 * RATE)
held = x[RATE + 8192:]
band = lambda x, hz: math.sqrt(sum(near(x[:22050], hz + d) ** 2 for d in range(-16, 17, 2)) / 2)  # held tones waver a little around their pitch
check("freeze: the same tones, as loud", min(band(held, 220), band(held, 330)) > 10 * band(held, 275) and .7 < rms(held) / rms(chord) < 1.4, f"{rms(held) / rms(chord):.2f} of the level; between the tones {db(band(held, 275) / band(held, 220)):.0f} dB")
long = p.run([0, 200, 4000, 0, 0], [noise], tail=True)[0]
parts = [rms(long[k:k + 11025]) for k in range(RATE + 4096, len(long) - 11025, 11025)]
check("freeze: steady, and no jump where it begins", max(parts) / min(parts) < 1.25 and abs(rms(long[len(noise):len(noise) + 2048]) / rms(noise) - 1) < .35, f"{min(parts):.0f} to {max(parts):.0f}, noise {rms(noise):.0f}")
stereo = p.run([0, 200, 1000, 0, 0], [sine(220, .4), [0] * RATE], tail=True)
check("freeze: what is only on the left stays on the left", max(map(abs, stereo[1])) <= 2 and rms(stereo[0][-20000:]) > 4000, f"{max(map(abs, stereo[1]))}")
x = p.run([1, 200, 500, 0, 0], [sine(220, .4)[:20000] + sine(880, .4)[:24100]], tail=True)[0]
check("freeze: At a time holds that moment", band(x[20000:], 220) > 100 * band(x[20000:], 880), f"{db(band(x[20000:], 880) / band(x[20000:], 220)):.0f} dB of what came later")
x = p.run([0, 200, 1000, 100, 0], [noise], tail=True)[0]
check("freeze: Fade ends at nothing", max(map(abs, x[-20:])) < 40)
check("freeze: repeatable, any block size", all(p.run(q, [noise, chord], tail=True) == p.run(q, [noise, chord], block=777, tail=True) for q in ([0, 200, 1000, 25, 0], [1, 300, 700, 50, -6])))

p = P["parallel_comp"]
check("parallel comp: Squash 0, Out 0 is the original", p.run([24, 3, 120, 0, 100, 0, 0, 6], [whole]) == [whole])
quiet, loud = (level(p.run([30, 3, 120, 0, 0, 40, 0, 0], [sine(1000, a)])[0], 1000, 22050) for a in (.1, .8))
check("parallel comp: 18 dB between two sounds become under 2 in the squeezed copy", -1 < db(loud / quiet) < 2, f"{db(loud / quiet):.1f} dB")
soft, hard = (level(p.run([24, 3, 120, 0, 100, 40, 0, 0], [sine(1000, a)])[0], 1000, 22050) / a for a in (.02, .4))
check("parallel comp: lifts what is quiet more than what is loud", soft > 1.5 * hard > 1.4, f"{db(soft):+.1f} and {db(hard):+.1f} dB")
x = p.run([12, 1, 100, 0, 0, 40, 0, 0], [sine(500, .2), sine(500, .05)])
check("parallel comp: both sides share the gain", max(abs(a - 4 * b) for a, b in zip(x[0][4000:], x[1][4000:])) < 40)
bass = [level(p.run([0, 3, 120, 200, 0, 100, 0, 0], [sine(hz, .3)])[0], hz) for hz in (40, 2000)]
check("parallel comp: LowCut keeps the bass out of the squeezed copy", db(bass[0] / bass[1]) < -12, f"{db(bass[0] / bass[1]):.0f} dB")
# a beat of loud hits, quiet ones between them, and a little room: denser at the same peak, and the stick still stands out
beat = [round((.9 if i // 5513 % 2 == 0 else .12) * 32767 * math.exp(-(i % 5513) / 1100) * math.sin(2 * math.pi * 170 * (i % 5513) / RATE) * min(1, i % 5513 / 20)) for i in range(5513 * 12)]
y = p.run(first["parallel_comp"], [beat])[0]
ghost = lambda x: sum(rms(x[5513 * k:5513 * k + 1500]) for k in range(3, 12, 2))
stick = lambda x: sum(rms(x[5513 * k:5513 * k + 220]) for k in range(2, 12, 2))
check("parallel comp: with its first settings a beat is 2 dB denser at the same peak, quiet hits come forward, the stick is not weaker", db(rms(y) / rms(beat)) > 2 and max(map(abs, y)) <= 32767 and db(ghost(y) / ghost(beat)) > db(rms(y) / rms(beat)) + 3 and stick(y) >= stick(beat), f"{db(rms(y) / rms(beat)):+.1f} dB, quiet hits {db(ghost(y) / ghost(beat)):+.1f} dB, stick {db(stick(y) / stick(beat)):+.1f} dB")

p = P["wavetable_maker"]
spectrum = lambda w, h: 2 * math.hypot(sum(v * math.cos(2 * math.pi * h * i / 2048) for i, v in enumerate(w)), sum(v * math.sin(2 * math.pi * h * i / 2048) for i, v in enumerate(w))) / 2048
x = p.run([0, 1, 2, 1, 100, 100, 0, 0, 1], length=None)
check("wavetable: 64 waves of 2,048, both sides alike", len(x[0]) == 131072 and x[0] == x[1])
a, z = x[0][:2048], x[0][-2048:]
check("wavetable: from a saw to a square", abs(spectrum(a, 2) / spectrum(a, 1) - .5) < .02 and spectrum(z, 2) / spectrum(z, 1) < .01 and abs(spectrum(z, 3) / spectrum(z, 1) - 1 / 3) < .02)
worst = [0, 0, 0]
for f in range(10):
    x = p.run([f, (f + 3) % 10, 0, 1, 60, 100, 0 if f % 2 else 12, 50, 3], length=None)[0]
    for k in range(0, len(x), 2048):
        w = x[k:k + 2048]
        inside = max(abs(w[i] - w[i - 1]) for i in range(1, 2048))
        worst = [max(worst[0], abs(sum(w) / 2048)), max(worst[1], abs(w[0] - w[-1]) / inside), max(worst[2], 1 - rms(w) / 4000)]
check("wavetable: no DC, no jump at the ends of a wave, none silent", worst[0] < 3 and worst[1] <= 1.01 and worst[2] < 1, f"DC {worst[0]:.1f}, jump {worst[1]:.2f}, quietest {1 - worst[2]:.2f}")

p = P["wavetable_morph"]
wave = lambda shape, turn=0, size=2048, amp=.5: [round(32767 * amp * shape(((i / size) + turn) % 1)) for i in range(size)]
sin, tri, saw = (lambda x: math.sin(2 * math.pi * x)), (lambda x: 1 - 4 * abs(((x + .25) % 1) - .5)), (lambda x: 1 - 2 * x)
one = [v for k in range(8) for v in wave(sin)]
close = lambda a, b, by=3: max(abs(x - y) for x, y in zip(a, b)) <= by
p.sample = None
check("table morph: no file is the original", p.run([0, 0, 100, 3, 1, 1, 0], [one]) == [one])
p.sample = [[v for k in range(8) for v in wave(tri)]]
check("table morph: 0 % is the original", p.run([0, 0, 0, 3, 1, 1, 0], [one]) == [one])
y = p.run([0, 0, 100, 3, 0, 0, 0], [one])[0]
check("table morph: the first wave is this table's, the last the other's, between them both", y[:2048] == one[:2048] and close(y[-2048:], p.sample[0][-2048:]) and close(y[3 * 2048:4 * 2048], [a + (b - a) * 3 / 7 for a, b in zip(wave(sin), wave(tri))]))
p.sample = [[v for k in range(3) for v in wave(tri, .31 + .2 * k, amp=.1)]]  # another number of waves, turned, quiet
y = p.run([0, 100, 100, 3, 1, 1, 1], [one])[0]
want = wave(tri, 0, amp=.5 * math.sqrt(3 / 2))
off = max(max(abs(a - b) for a, b in zip(y[k * 2048:k * 2048 + 2048], want)) for k in (0, 7))
check("table morph: Turn and Level put the other's waves on this one's place and level", off < 120, f"{off / 327.67:.1f} % apart")
half = p.run([0, 50, 50, 3, 0, 0, 1], [one])[0]
p.sample = [[v for k in range(8) for v in wave(sin, .5)]]
check("table morph: opposite waves cancel without Turn, and not with it", max(map(abs, p.run([0, 50, 50, 3, 0, 1, 1], [one])[0])) < 20 and close(p.run([0, 50, 50, 3, 1, 1, 1], [one])[0], one, 60))
p.sample = [[v for k in range(64) for v in wave(saw, 0, 256)], [v for k in range(64) for v in wave(tri, 0, 256)]]
y = p.run([0, 100, 100, 0, 0, 0, 0], [one, one])
check("table morph: waves of 256, each side from its own side", close(y[0], p.sample[0]) and close(y[1], p.sample[1]))
p.sample = [[9000] * 700]
check("table morph: a file shorter than a wave changes nothing; blocks of other lengths are fine", p.run([0, 0, 100, 3, 1, 1, 0], [one]) == [one] and len(p.run([0, 0, 100, 1, 1, 1, 0], [one[:5001]], block=777)[0]) == 5001)
p.sample = None

print(f"\neffects: {failed} failed")
sys.exit(bool(failed))
