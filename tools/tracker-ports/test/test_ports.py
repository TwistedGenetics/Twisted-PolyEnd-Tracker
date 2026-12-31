#!/usr/bin/env python3
"""Tests the ports on the computer and, as built files, on an emulated Cortex-M7.
    python3 test/test_ports.py <repo> [bass.wav drums.wav]"""
import ctypes as C, io, contextlib, math, os, struct, subprocess, sys, tempfile
import numpy as np
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.abspath(sys.argv[1]); SDK = REPO + "/editor-fx-sdk"
sys.path.insert(0, HERE + "/tools"); import build as B
os.chdir(REPO)
exec(open("tools/fx/test_effects.py").read().split("# --- D3")[0].split("class Plugin:")[0])  # Host, check
sys.path.insert(0, SDK); from ptfx_builder import parse_params_from_source
work = tempfile.mkdtemp()
CXX = "g++ -O2 -std=gnu++14 -w -shared -fPIC -ffp-contract=off".split()

class Fx:
    def __init__(self, port):
        src = B.prepare(port, work); self.path = f"{HERE}/{port}/{port}.cpp"; so = f"{work}/{port}.so"
        if not os.path.exists(so): subprocess.check_call(CXX + ["-fsingle-precision-constant", f"-I{SDK}", f"-I{src}", f"-I{HERE}/shared", self.path, "-o", so])
        self.so = C.CDLL(so); self.so.plugin_set_param.argtypes = [C.c_uint8, C.c_float]; self.extra = (0, 0); self.size = {"horizon": 655360, "warp": 4096}[port]
        h = self.h = Host(rate=44100)
        for n, t in Host._fields_[1:17]:
            if n == "rand": setattr(h, n, t(lambda: 4))
            elif n == "extra": setattr(h, n, t(lambda a, b: setattr(self, "extra", (a, b))))
            else: setattr(h, n, C.cast(getattr(libc if n.startswith("mem") else libm, n), t))
        self.par = parse_params_from_source(open(self.path).read()); self.names = [p["label"] for p in self.par]
    def run(self, x, block=8192, channels=2, **kw):
        x = np.asarray(x, np.int16); x = x if x.ndim == 2 else np.stack([x, x])
        mem = C.create_string_buffer(self.size + 64); at = (C.addressof(mem) + 63) & ~63
        self.extra = (0, 0); self.so.plugin_init(C.c_void_p(at), self.size, C.byref(self.h))
        for i, p in enumerate(self.par):
            v = kw.get(p["label"], p["default"]); v = p["options"].index(v) if isinstance(v, str) else v
            self.so.plugin_set_param(i, float(v))
        body, total = x.shape[1], x.shape[1] + self.extra[1]; out = np.zeros((2, total), np.int16); at = 0; P = C.c_void_p
        while at < total:
            k = min(block, (body if at < body else total) - at)
            i = (P * 2)(*[x[c].ctypes.data + 2 * at for c in (0, 1)]) if at < body else (P * 2)(None, None)
            o = (P * 2)(*[out[c].ctypes.data + 2 * at for c in range(2)])
            if channels == 1: o[1] = None
            got = self.so.plugin_process_block(i, o, k, channels); assert got == k, got
            at += k
        return out

def ref(name, code, inc):
    f = f"{work}/{name}.cpp"; open(f, "w").write(code); subprocess.check_call(CXX + ["-DTW_REFERENCE"] + [f"-I{i}" for i in inc] + [f, "-o", f[:-4] + ".so"]); return C.CDLL(f[:-4] + ".so")
def db(a): a = np.asarray(a, float); return 10 * math.log10(np.mean(a * a) / 32768**2 + 1e-14)

R = 44100; rng = np.random.default_rng(3); t = np.arange(4 * R) / R
saw = 0.5 * (2 * ((55 * t) % 1) - 1); bass = np.stack([saw * 14000 + 5000 * np.sin(2 * np.pi * 55 * t), saw * 13000 + 5000 * np.sin(2 * np.pi * 55 * t)]).astype(np.int16)
hits = rng.normal(0, 9000, (2, 4 * R)) * np.exp(-((t * 5.8) % 1) * 9)[None]; hits = np.clip(hits, -32000, 32000).astype(np.int16)

# ---- Horizon against the original engine, with its full 1 MB
hz = ref("hz", '''#define HORIZON_SAMPLE_RATE 44100.f
#define HORIZON_SMOOTH
#include "horizon_engine.h"
static int16_t mem[horizon::kMemSamples]; static horizon::Engine e;
extern "C" void go(const float* p, const float* in, float* out, int n) { e = horizon::Engine(); e.init(mem); e.clearMemory(); e.setMode((int)p[0]); e.setTimeMs(p[1]); e.setFeedback(p[2]*.01f); e.setWarp(p[3]*.01f); e.setDensity(p[4]*.01f); e.setMod(p[5]*.01f); e.setTone(p[6]*.01f); e.setMix(p[7]*.01f); e.prime();
 for (int i = 0; i < n; i += 64) e.process(in + 2*i, out + 2*i, n - i < 64 ? n - i : 64); }''', [HERE + "/horizon/upstream"])
H = Fx("horizon"); modes = H.par[0]["options"]
def original(x, tail, *p):
    y = np.zeros((x.shape[1] + tail) * 2, np.float32); y[:x.shape[1] * 2] = (x.T.reshape(-1) / 32768.0); o = np.zeros_like(y)
    hz.go((C.c_float * 8)(*p), y.ctypes.data_as(C.c_void_p), o.ctypes.data_as(C.c_void_p), len(y) // 2); return o.reshape(-1, 2).T * 32768
worst = 0
for m, name in enumerate(modes):
    for tm, fb in ((400, 70), (780, 92)):
        o = original(hits, 0, m, tm, fb, 60, 70, 30, 0, 50); a = H.run(hits, block=8192, Mode=name, Time=tm, Fdback=fb, Mix=50, Tail="Cut")
        worst = max(worst, np.abs(np.clip(np.rint(o), -32768, 32767) - a).max())
check("Horizon: all ten modes equal the original engine at 44.1 kHz", worst <= 1, f"largest difference {worst:.0f} of 32768")
check("Horizon: Mix 0 leaves the sound untouched", np.array_equal(H.run(hits, Mix=0, Tail="Cut"), hits))
a = H.run(hits, Mode="Hall", Tail="4 s"); check("Horizon: the tail is added and ends in silence", a.shape[1] == 8 * R and np.abs(a[:, 4 * R:5 * R]).max() > 200 and np.abs(a[:, -20:]).max() < 5)
w = 0
for b in (1000, 4096): w = max(w, np.abs(H.run(hits, block=b, Mode="Dub").astype(int) - H.run(hits, Mode="Dub")).max())
check("Horizon: the Tracker's block size makes no audible difference", w <= 33, f"largest {w} of 32768")
click = np.zeros((2, 3 * R), np.int16); click[:, 0] = 20000
for s, beats, bpm in (("1/8D", .75, 174), ("1/4", 1, 170), ("1/2D", 1.5, 174)):
    a = H.run(click, Mode="Pong", Sync=s, BPM=bpm, Warp=0, Density=0, Mod=0, Mix=100, Tail="Cut"); lag = int(np.argmax(np.abs(a).max(0)[200:]) + 200); want = beats * 60 / bpm * R
    first = min((abs(lag - want * k), k) for k in (.125, .25, .5, 1))[0]
    check(f"Horizon: Sync {s} at {bpm} lands on the beat", first < 12, f"{first:.0f} samples off")
a = H.run(hits, Mode="Abyss", Fdback=100, Density=100, Time=800, Mix=100, Tail="8 s"); check("Horizon: Feedback 100 stays under control", db(a[:, 8 * R:9 * R]) < 0 and np.abs(a).max() <= 32767, f"{db(a):.1f} dB")
m1 = H.run(hits, channels=1, Mode="Hall", Tail="Cut"); check("Horizon: a mono sample works", np.abs(m1[0]).max() > 1000)

# ---- Warp against the MPC version's own code in its own precision
W = Fx("warp"); shapes, motions = W.par[4]["options"], W.par[5]["options"]
wr = ref("wr", '''#include "mpc_plugin.h"
#include "WarpFX.cpp"
extern "C" void go(const float* p, float bpm, const float* l, const float* r, float* ol, float* or_, int n) { WarpFX f; for (int i = 0; i < 6; i++) f.setValue(i, p[i]); f.reset();
 for (int i = 0; i < n; i += 64) { mpc::ProcessContext c = {}; c.transport = {true, true, true, true, bpm, i * (double)bpm / 60 / 44100}; c.inputs[0] = l + i; c.inputs[1] = r + i; c.outputs[0] = ol + i; c.outputs[1] = or_ + i; c.numFrames = n - i < 64 ? n - i : 64; f.process(c); } }''', [HERE + "/warp/upstream", HERE + "/shared"])
def warp_ref(x, *p):
    f = (x / 32768.0).astype(np.float32); o = np.zeros_like(f); q = lambda a: a.ctypes.data_as(C.c_void_p)
    fl, fr, ol, or_ = f[0].copy(), f[1].copy(), o[0].copy(), o[1].copy(); wr.go((C.c_float * 6)(*p), C.c_float(174), q(fl), q(fr), q(ol), q(or_), x.shape[1]); return np.stack([ol, or_]) * 32768
worst = -200
for s, sn in enumerate(shapes):
    for mo in (0, 1, 5, 9, 10):
        o = warp_ref(bass, 30, 0, 75, s, mo, 25); a = W.run(bass, Shape=sn, Motion=motions[mo]); worst = max(worst, db(o - a) - db(o))
check("Warp: every shape, five motions: the same as the MPC version", worst < -50, f"difference at most {worst:.0f} dB below the sound")
a = W.run(bass, Warp=0, Drive=0); sp = lambda x: np.abs(np.fft.rfft(x[0, R:3 * R] * np.hanning(2 * R)))
fa, fb_ = sp(a.astype(float)), sp(bass.astype(float)); k = [int(55 * n * 2) for n in range(1, 100)]; dev = max(abs(20 * math.log10(fa[i] / fb_[i])) for i in k)
check("Warp: Warp 0, Drive 0 is clean", dev < 1.5, f"within {dev:.2f} dB")
a = W.run(bass, Morph=0, To=100, Over="2 bars", Shape="RIP"); b = W.run(bass, Morph=0, Shape="RIP"); c = W.run(bass, Morph=100, Shape="RIP"); q = slice(3 * R, 4 * R)
check("Warp: Over slides Morph and stays at To", np.abs(a[:, :2000].astype(int) - b[:, :2000]).max() < 2500 and db(a[:, q].astype(int) - c[:, q].astype(int)) < db(c[:, q]) - 25, f"{db(a[:, q].astype(int) - c[:, q].astype(int)) - db(c[:, q]):.0f} dB")
w = max(np.abs(W.run(bass, block=b_, Motion="1/4").astype(int) - W.run(bass, Motion="1/4")).max() for b_ in (1000, 4096)); check("Warp: the Tracker's block size makes no audible difference", w <= 33, f"largest {w} of 32768")
noise = rng.integers(-32768, 32767, (2, R), np.int16); pk = max(np.abs(W.run(noise, Shape=s, Warp=100, Drive=100, Motion="1/16").astype(int)).max() for s in shapes); check("Warp: the harshest input doesn't break it", pk <= 32768, f"{pk}")
check("Warp: silence stays silent", not W.run(np.zeros((2, R), np.int16), Drive=100, Motion="STEPS").any())

# ---- the built files on an emulated Cortex-M7, at an address they were not linked for
TC = os.environ.get("TW_ARM_GCC", "/usr/bin") + "/arm-none-eabi-"; cpu = "-mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfloat-abi=hard -mthumb -O2".split()
i12 = np.arange(12000); seed, l = 7, []
for i in i12: seed = (seed * 1103515245 + 12345) & 0xFFFFFFFF; l.append((seed >> 17) // 2)
x = np.stack([np.array(l), np.array([int(C.c_float(20000 * C.c_float(math.sin(C.c_float(i * .05).value)).value).value) for i in i12])]).astype(np.int16)
for fx, port, sets in ((H, "horizon", [dict(Tail="Cut")] + [dict(Mode=m, Tail="Cut", Time=60, Mix=60) for m in modes]), (W, "warp", [{}] + [dict(Shape=s, Motion="1/16", Drive=60, Over="1 beat", Morph=10) for s in shapes])):
    with contextlib.redirect_stdout(io.StringIO()): data = open(B.build(port, SDK, work, TC), "rb").read()
    far, bad = 0, []
    for kw in sets:
        v = [kw.get(p["label"], p["default"]) for p in fx.par]; v = [p["options"].index(a) if isinstance(a, str) else a for a, p in zip(v, fx.par)]
        open(f"{work}/d.c", "w").write("__attribute__((aligned(4))) const unsigned char plugin_file[] = {" + ",".join(map(str, data)) + "};\n__attribute__((aligned(4))) const unsigned char plugin_params[] = {" + ",".join(map(str, struct.pack("<12f", *(v + [0] * 12)[:12]))) + "};\n")
        subprocess.check_call([TC + "gcc", *cpu, "-w", f"-I{SDK}", "-specs=nano.specs", "-specs=rdimon.specs", "-nostartfiles", "-T", "tools/perf/arm/link.ld", "tools/fx/ptfx_arm.c", f"{work}/d.c", "tools/perf/arm/startup.c", "-lm", "-o", f"{work}/p.elf"], stderr=subprocess.DEVNULL)
        r = subprocess.run(["qemu-system-arm", "-machine", "mps2-an500", "-nographic", "-monitor", "none", "-serial", "none", "-semihosting-config", "enable=on,target=native", "-kernel", f"{work}/p.elf"], capture_output=True, text=True, timeout=300)
        rows = [list(map(int, q.split())) for q in r.stdout.splitlines() if q.strip()]
        if r.returncode or len(rows) != 12001: bad.append((kw, r.returncode, len(rows), r.stderr[:200])); continue
        d = np.abs(np.array(rows[1:]).T - fx.run(x, block=5000, **kw)).max(); far = max(far, d)
    check(f"{port}: the built file on the emulated processor sounds as here, {len(sets)} settings", not bad and far <= 60, f"largest difference {far} of 32768 {bad[:1]}")
print(f"\n{failed} failed"); sys.exit(bool(failed))
