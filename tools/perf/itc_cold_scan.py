#!/usr/bin/env python3
"""Twisted: which ITC (fast RAM) functions can never run in an interrupt.

    itc_cold_scan.py <firmware.axf> <objdump> <nm> [--list]

A function is "interrupt-reachable" if it is reachable by direct calls or tail calls from
  - any exception/interrupt handler in the vector table except Reset_Handler, or
  - any function whose address appears anywhere in the image (vtables, literal pools, tables):
    every indirect call is assumed to be able to reach every address-taken function.
Everything else in ITC runs only from the main loop (UI, file, set-up code), where the rest of
the firmware already runs from flash. Those are the candidates for cold-code relocation.
The analysis is deliberately conservative: a spurious address match only keeps more code in ITC.
"""
import re, struct, subprocess, sys
from collections import defaultdict

axf, objdump, nm = sys.argv[1:4]
want_list = "--list" in sys.argv

funcs = {}            # start -> (size, mangled name)
for line in subprocess.run([nm, "-S", axf], capture_output=True, text=True).stdout.splitlines():
    p = line.split()
    if len(p) == 4 and p[2] in "TtWw":
        a, s = int(p[0], 16) & ~1, int(p[1], 16)
        if s and (a not in funcs or funcs[a][0] < s):
            funcs[a] = (s, p[3])
starts = sorted(funcs)

def owner(addr):
    import bisect
    i = bisect.bisect_right(starts, addr) - 1
    if i >= 0 and addr < starts[i] + funcs[starts[i]][0]:
        return starts[i]
    return None

# direct edges from the disassembly
edges = defaultdict(set)
cur = None
dis = subprocess.run([objdump, "-d", "--no-show-raw-insn", axf], capture_output=True, text=True).stdout
ins = re.compile(r"^\s*([0-9a-f]+):\s+(bl|blx|b|b\.w|b\.n|beq\.w|bne\.w|cbz|cbnz|b[a-z]{2}(?:\.w|\.n)?)\s+(?:r\d+,\s*)?([0-9a-f]+)\s")
for line in dis.splitlines():
    m = ins.match(line)
    if not m:
        continue
    src, dst = int(m.group(1), 16), int(m.group(3), 16)
    fs, fd = owner(src), owner(dst)
    if fs is not None and fd is not None and fs != fd:
        edges[fs].add(fd)

# address-taken: any aligned word in a loadable section equal to a Thumb function address
taken = set()
hdr = subprocess.run([objdump, "-h", axf], capture_output=True, text=True).stdout
raw = open(axf, "rb").read()
# a linker veneer (a long branch, e.g. from flash code to ITC) holds its target's address: that is a call,
# not an address taken
veneer = {a for a in starts if funcs[a][1].endswith("_veneer")}
for m in re.finditer(r"^\s*\d+\s+(\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+\S+\n\s+([A-Z, ]+)", hdr, re.M):
    name, size, vma, off, flags = m.group(1), int(m.group(2), 16), int(m.group(3), 16), int(m.group(5), 16), m.group(6)
    if "LOAD" not in flags or "CONTENTS" not in flags or name == ".isr_vector":
        continue
    blob = raw[off:off + size]
    for i in range(0, len(blob) - 3, 2):          # literal pools in Thumb code are 4-aligned in practice; 2 is safer
        w = struct.unpack_from("<I", blob, i)[0]
        if w & 1 and (w & ~1) in funcs:
            o = owner(vma + i)
            if o in veneer:
                edges[o].add(w & ~1)
            else:
                taken.add(w & ~1)

# vector table handlers
roots = set(taken)
vt = subprocess.run([nm, axf], capture_output=True, text=True).stdout
vstart = int(re.search(r"^([0-9a-f]+) . (?:__vectors_start__|g_pfnVectors)$", vt, re.M).group(1), 16)
for m in re.finditer(r"^\s*\d+\s+(\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)", hdr, re.M):
    vma, off, size = int(m.group(3), 16), int(m.group(5), 16), int(m.group(2), 16)
    if vma <= vstart < vma + size:
        base = off + (vstart - vma)
        for k in range(1, 16 + 160):
            w = struct.unpack_from("<I", raw, base + 4 * k)[0]
            if w & 1 and (w & ~1) in funcs and funcs[w & ~1][1] != "Reset_Handler":
                roots.add(w & ~1)
        break

reach, stack = set(), list(roots)
while stack:
    f = stack.pop()
    if f in reach:
        continue
    reach.add(f)
    stack.extend(edges[f] - reach)

itc = [a for a in starts if a < 0x20000]
cold = [a for a in itc if a not in reach]
print(f"ITC functions {len(itc)}, {sum(funcs[a][0] for a in itc)} B; interrupt-reachable "
      f"{sum(funcs[a][0] for a in itc if a in reach)} B; main-loop only {sum(funcs[a][0] for a in cold)} B")
if want_list:
    for a in sorted(cold, key=lambda a: -funcs[a][0]):
        print(funcs[a][0], funcs[a][1])

# --hot REGEX: per-block code = functions whose demangled name matches REGEX, plus everything they call
# directly. Reports ITC functions outside that set (event, parameter and set-up code) for review.
if "--hot" in sys.argv:
    rx = re.compile(sys.argv[sys.argv.index("--hot") + 1])
    dem = dict(zip(starts, subprocess.run(["c++filt"], input="\n".join(funcs[a][1] for a in starts),
                                          capture_output=True, text=True).stdout.splitlines()))
    hot, stack = set(), [a for a in starts if rx.search(dem[a])]
    while stack:
        f = stack.pop()
        if f in hot:
            continue
        hot.add(f)
        stack.extend(edges[f] - hot)
    ev = [a for a in itc if a not in hot]
    print(f"per-block {sum(funcs[a][0] for a in itc if a in hot)} B; event/set-up {sum(funcs[a][0] for a in ev)} B")
    for a in sorted(ev, key=lambda a: -funcs[a][0]):
        print(funcs[a][0], dem[a][:140], "|", funcs[a][1])

# --ld: of those, the set-up and parameter code in the libraries the linker script puts in ITC whole
# (libPolyDSP, libPolySynth's PatchImpl_perf and InstrumentImpl): setters, model and patch set-up,
# container growth, static initialisers. Address-taken functions stay (a virtual call could reach them
# from per-block code), static initialisers apart (they run once, before main). Prints linker lines.
if "--ld" in sys.argv and "--hot" in sys.argv:
    setup = re.compile(r"::set[A-Z]|::setModulations|::create\(|::setup\(|::assignPatch|::recreateVoices|"
                       r"_M_realloc_insert|::finishBatchUpdate|::clearPreviousNotes|::getModelParams|_M_dispose")
    # input sections in the map: name, address, size, object (one or two lines each)
    mapf = re.sub(r"\.axf$", ".map", axf)
    insec = []
    pend = None
    for line in open(mapf):
        m = re.match(r"^ (\.\S+)(?:\s+(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\s+(\S+))?\s*$", line)
        if m and m.group(2):
            insec.append((int(m.group(2), 16), int(m.group(3), 16), m.group(1), m.group(4)))
            pend = None
        elif m:
            pend = m.group(1)
        elif pend:
            n = re.match(r"^\s+(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\s+(\S+)\s*$", line)
            if n:
                insec.append((int(n.group(1), 16), int(n.group(2), 16), pend, n.group(3)))
            pend = None
    def section_of(a):
        for b, sz, name, obj in insec:
            if b <= a < b + sz:
                return name, obj
        return "", ""
    pick, total = [], 0
    for a in ev:
        n = funcs[a][1]
        sec, obj = section_of(a)
        if not sec.startswith(".text"):
            continue
        lib = "libPolyDSP.a" if "libPolyDSP.a" in obj else "libPolySynth.a" if "libPolySynth.a" in obj else None
        if not lib:
            continue
        init = n.startswith("_GLOBAL__sub_I_")
        if not init and (a in taken or not setup.search(dem[a])):
            continue
        pick.append((lib, sec, funcs[a][0], dem[a]))
        total += funcs[a][0]
    # std::visit thunks for a lambda local to a moved function: only that function can call them
    moved = {re.sub(r"\(.*", "", d) for lib, sec, size, d in pick}
    for a in itc:
        m = re.search(r"__visit_invoke\(((?:polydsp|polysynth)::[A-Za-z0-9_:]+)\(", dem[a])
        if m and m.group(1) in moved:
            sec, obj = section_of(a)
            lib = "libPolyDSP.a" if "libPolyDSP.a" in obj else "libPolySynth.a" if "libPolySynth.a" in obj else None
            if lib and sec.startswith(".text"):
                pick.append((lib, sec, funcs[a][0], "visit thunk of " + m.group(1)))
                total += funcs[a][0]
    print(f"/* {len(pick)} functions, {total} B */")
    for lib, sec, size, d in sorted(pick):
        print(f"        *{lib}:*.o({sec}) /* {size} {d[:90]} */")

# --hotflash: per-block code that runs from flash (through the I-cache): candidates to bring into ITC
if "--hotflash" in sys.argv and "--hot" in sys.argv:
    hf = [a for a in hot if a >= 0x60000000 and not funcs[a][1].endswith("_veneer")]
    print(f"per-block code in flash: {len(hf)} functions, {sum(funcs[a][0] for a in hf)} B")
    for a in sorted(hf, key=lambda a: -funcs[a][0]):
        print(funcs[a][0], dem[a][:150])

# --calls-out: flash functions called from ITC code (through veneers), with their ITC callers. Code
# called from per-block ITC code runs through the I-cache, shared with the UI.
if "--calls-out" in sys.argv:
    callers = defaultdict(set)
    for f, ts in edges.items():
        for t in ts:
            callers[t].add(f)
    rows = []
    for v in veneer:
        if v >= 0x20000:
            continue
        for t in edges[v]:
            if t >= 0x60000000:
                cs = {c for c in callers[v] if c < 0x20000}
                rows.append((funcs[t][0], t, cs))
    dm = lambda a: subprocess.run(["c++filt", funcs[a][1]], capture_output=True, text=True).stdout.strip()
    for size, t, cs in sorted(rows, key=lambda r: -r[0])[:int(sys.argv[sys.argv.index("--calls-out") + 1])]:
        print(size, dm(t)[:90], " <- ", "; ".join(dm(c)[:50] for c in list(cs)[:3]))
