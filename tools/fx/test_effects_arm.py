#!/usr/bin/env python3
"""Twisted: Twisted's own effect plugins as built for the Tracker (.ptfx, no fixed address), run on an emulated Cortex-M7 and
compared with the same source on the computer (the 8-bit effects may round to the next of their 256 steps). Finds what only goes wrong in the built file: tables or pointers that keep the
address they were linked for. Needs TW_ARM_GCC (the compiler's folder) and qemu-system-arm."""
import contextlib
import ctypes as C
import os
import struct
import subprocess
import sys

src = open("tools/fx/test_effects.py").read().split("# --- D3")[0]
exec(src)  # Plugin, check
sys.path.insert(0, "editor-fx-sdk")
from ptfx_builder import build_ptfx, parse_params_from_source  # noqa: E402

TC = os.environ["TW_ARM_GCC"] + "/arm-none-eabi-"
own = {"reese_gen": 0, "sub_808_gen": 0, "rave_stab_gen": 0, "drum_bus": 0, "tape_stop": 532480, "tape_machine": 16384, "long_reverb": 378880, "freq_shift": 0, "mid_side": 0, "fm_perc_gen": 0, "multiband_drive": 0, "resonator_bank": 131072,
       "reverse_reverb": 294912, "granular_cloud": 262144, "spectral_freeze": 229632, "wavetable_maker": 16384, "parallel_comp": 0, "break_enhancer": 0, "wavetable_morph": 0, "variable_rate": 0,
       "amiga_sampler": 0, "eight_bit": 0, "sampler_12bit": 0}
cpu = "-mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfloat-abi=hard -mthumb -O2".split()
seed, a, b = 7, [], []
for i in range(12000):
    seed = (seed * 1103515245 + 12345) & 0xFFFFFFFF
    v = seed >> 17
    a.append(int(math.copysign(abs(v) // 2, v)))
    b.append(int(C.c_float(20000.0 * C.c_float(math.sin(C.c_float(i * 0.05).value)).value).value))
for n, scratch in own.items():
    path = f"editor-fx-sdk/effects/{n}.c"
    par = [q["default"] for q in parse_params_from_source(open(path).read())]
    with contextlib.redirect_stdout(None):
        build_ptfx(path, f"{tmp}/p.ptfx", toolchain_prefix=TC)
    data = open(f"{tmp}/p.ptfx", "rb").read()
    open(f"{tmp}/d.c", "w").write("__attribute__((aligned(4))) const unsigned char plugin_file[] = {" + ",".join(map(str, data)) + "};\n__attribute__((aligned(4))) const unsigned char plugin_params[] = {"
                                  + ",".join(map(str, struct.pack("<12f", *(par + [0] * 12)[:12]))) + "};\n")
    subprocess.check_call([TC + "gcc", *cpu, "-Ieditor-fx-sdk", "-specs=nano.specs", "-specs=rdimon.specs", "-nostartfiles", "-T", "tools/perf/arm/link.ld",
                           "tools/fx/ptfx_arm.c", f"{tmp}/d.c", "tools/perf/arm/startup.c", "-lm", "-o", f"{tmp}/p.elf"])
    run = subprocess.run(["qemu-system-arm", "-machine", "mps2-an500", "-nographic", "-monitor", "none", "-serial", "none", "-semihosting-config", "enable=on,target=native", "-kernel", f"{tmp}/p.elf"],
                         capture_output=True, text=True, timeout=300)
    rows = [tuple(map(int, line.split())) for line in run.stdout.splitlines() if line.strip()]
    if run.returncode or not rows or not rows[0][0]:
        check(f"{n}: runs from any address", False, f"stopped with {run.returncode}")
        continue
    p = Plugin(path, scratch)
    here = p.run(par, None if n.endswith(("_gen", "_maker")) else [a, b], length=None if n.endswith(("_gen", "_maker")) else 0)
    far = max(abs(x - y) for c in (0, 1) for x, y in zip([r[c] for r in rows[1:]], here[c]))
    check(f"{n}: the built file sounds as the source does", far <= (260 if n in ("amiga_sampler", "eight_bit") else 40) and any(any(r) for r in rows[1:]), f"{rows[0][0]} samples, largest difference {far} of 32768")
print(f"\nbuilt effects: {failed} failed")
sys.exit(bool(failed))
