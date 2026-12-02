#!/usr/bin/env python3
"""Twisted Performance Recovery Programme - static memory and hotspot scan (CI).

    python3 memory_hotspot_scan.py <nm -S -C --size-sort output> <objdump -d -C output> <out.txt>

Reads the Tracker+ image's symbol table and disassembly (as produced by CI) and writes:
  1. memory use per region (ITC, DTC, OC, SDRAM) with the largest symbols, and for SDRAM
     the total that is NOT resident sample memory (the only place memory could be
     recovered without touching sample capacity),
  2. functions on the audio path that call software double-precision helpers
     (__aeabi_d*: the Cortex-M7 here has a single-precision FPU, so each is a library
     call of tens of cycles) or double-precision libm functions,
  3. functions in fast RAM (ITC) by size, for cold-code review.
It reads the build output only; it changes nothing.
"""
import re
import sys
from collections import defaultdict

REGIONS = [
    ("SRAM_ITC", 0x00000000, 0x00020000),
    ("SRAM_DTC", 0x20000000, 0x20058000),
    ("SRAM_OC", 0x20200000, 0x20208000),
    ("QSPI_FLASH", 0x60000000, 0x61000000),
    ("EXTERNAL_RAM", 0x80000000, 0x84000000),
]
SAMPLE_SYMBOLS = {"externalRamSampleMemory"}
AUDIO_NAME = re.compile(
    r"(Crafty|Reese|SubSynth|Juno|FmSynth|Chiptune|SimpleAnalog|FatAnalog|VASynth|Drum|Shaping|"
    r"polysynth::|cr_|PolySynth|AudioPlay|play_memory|Granular|Wavetable|AudioEffect|AudioFilter|"
    r"Polyverb|Reverb|Delay|Envelope|instrumentEngine|playMemory|AudioStream|updateAudio|render)",
    re.I)
SOFT_DOUBLE = re.compile(r"<(__aeabi_d\w+|__aeabi_[fi]2d|__aeabi_d2\w+|__adddf3|__muldf3|__divdf3|__subdf3)>")
DOUBLE_LIBM = re.compile(r"<(sin|cos|tan|pow|exp|exp2|log|log2|log10|sqrt|floor|ceil|fmod|tanh|atan|atan2)>")
FLOAT_LIBM = re.compile(r"<(sinf|cosf|tanf|powf|expf|exp2f|logf|log2f|log10f|fmodf|tanhf|atanf|atan2f)>")


def region_of(addr):
    for name, lo, hi in REGIONS:
        if lo <= addr < hi:
            return name
    return "other"


def main(nm_path, dis_path, out_path):
    symbols = []
    with open(nm_path, errors="replace") as fh:
        for line in fh:
            parts = line.rstrip("\n").split(" ", 3)
            if len(parts) < 4:
                continue
            try:
                addr, size = int(parts[0], 16), int(parts[1], 16)
            except ValueError:
                continue
            symbols.append((addr, size, parts[2], parts[3]))

    per_region = defaultdict(list)
    for s in symbols:
        per_region[region_of(s[0])].append(s)

    calls = defaultdict(lambda: {"soft": defaultdict(int), "dlibm": defaultdict(int), "flibm": defaultdict(int), "addr": 0})
    current = None
    func_re = re.compile(r"^([0-9a-f]{8}) <(.+)>:$")
    with open(dis_path, errors="replace") as fh:
        for line in fh:
            m = func_re.match(line)
            if m:
                current = m.group(2)
                calls[current]["addr"] = int(m.group(1), 16)
                continue
            if current is None or "\tbl" not in line and "\tb.w" not in line and "\tb\t" not in line:
                continue
            for pat, key in ((SOFT_DOUBLE, "soft"), (DOUBLE_LIBM, "dlibm"), (FLOAT_LIBM, "flibm")):
                mm = pat.search(line)
                if mm:
                    calls[current][key][mm.group(1)] += 1

    out = []
    out.append("== 1. Memory by region (Tracker+)\n")
    for name, lo, hi in REGIONS:
        syms = sorted(per_region[name], key=lambda s: -s[1])
        total = sum(s[1] for s in syms)
        out.append(f"--- {name}: {len(syms)} symbols, {total} bytes in symbols")
        if name == "EXTERNAL_RAM":
            sample = sum(s[1] for s in syms if s[3] in SAMPLE_SYMBOLS)
            out.append(f"    resident sample memory: {sample} bytes ({sample / 1048576:.2f} MiB)")
            out.append(f"    everything else:        {total - sample} bytes ({(total - sample) / 1048576:.2f} MiB)")
        limit = 60 if name != "QSPI_FLASH" else 25
        for addr, size, typ, sym in syms[:limit]:
            out.append(f"    {size:9d}  {typ}  {addr:08x}  {sym}")
        out.append("")

    out.append("== 2. Audio-path functions calling software double precision or double libm\n")
    out.append("    (count of call sites; the FPU is single precision, so each is a library call)")
    rows = []
    for fn, c in calls.items():
        soft = sum(c["soft"].values())
        dl = sum(c["dlibm"].values())
        if (soft or dl) and AUDIO_NAME.search(fn):
            rows.append((soft + dl, fn, c))
    rows.sort(key=lambda r: -r[0])
    for n, fn, c in rows[:80]:
        detail = ", ".join(f"{k} x{v}" for k, v in list(c["soft"].items()) + list(c["dlibm"].items()))
        out.append(f"    {n:4d}  [{region_of(c['addr'])}] {fn}\n          {detail}")
    if not rows:
        out.append("    none found")
    out.append("")

    out.append("== 3. Audio-path functions calling float libm (sinf, powf, expf ...)\n")
    rows = [(sum(c["flibm"].values()), fn, c) for fn, c in calls.items()
            if c["flibm"] and AUDIO_NAME.search(fn)]
    rows.sort(key=lambda r: -r[0])
    for n, fn, c in rows[:60]:
        detail = ", ".join(f"{k} x{v}" for k, v in c["flibm"].items())
        out.append(f"    {n:4d}  [{region_of(c['addr'])}] {fn}: {detail}")
    out.append("")

    out.append("== 4. Code in ITC by size (cold-code review: init, UI or file code here wastes fast RAM)\n")
    itc = sorted([s for s in per_region["SRAM_ITC"] if s[2] in "tT"], key=lambda s: -s[1])
    for addr, size, typ, sym in itc[:120]:
        flag = "" if AUDIO_NAME.search(sym) else "   <- not obviously audio-path"
        out.append(f"    {size:7d}  {sym}{flag}")

    with open(out_path, "w") as fh:
        fh.write("\n".join(out) + "\n")
    print(f"wrote {out_path}")
    return 0


if __name__ == "__main__":
    if len(sys.argv) != 4:
        print(__doc__)
        sys.exit(2)
    sys.exit(main(*sys.argv[1:]))
