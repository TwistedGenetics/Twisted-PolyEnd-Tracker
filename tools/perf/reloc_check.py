#!/usr/bin/env python3
"""Twisted (OD-004/OD-005 verification): the code itc_cold.ld moves out of ITC, checked on a built image.
    reloc_check.py <TrackerPlus.axf> <TrackerPlus.map> platforms/imx/linker/itc_cold.ld <toolchain prefix>
For every moved function: is it in flash, which functions call it directly (veneers counted as calls), and
where is its address held (vtables, function-pointer arrays, std::visit tables, init_array). The per-block
set is deliberately loose (per-block-named address-taken functions and the audio interrupt, direct calls);
moved code inside it is then explained by its callers: moved code, parameter handlers or visit thunks."""
import re, struct, subprocess, sys, bisect
from collections import defaultdict
axf, mapf, ld, tc = sys.argv[1:5]
NM, OD = tc + "nm", tc + "objdump"
funcs = {}
for line in subprocess.run([NM, "-S", axf], capture_output=True, text=True).stdout.splitlines():
    p = line.split()
    if len(p) == 4 and p[2] in "TtWw":
        a, s = int(p[0], 16) & ~1, int(p[1], 16)
        if s and (a not in funcs or funcs[a][0] < s):
            funcs[a] = (s, p[3])
starts = sorted(funcs)
def owner(x):
    i = bisect.bisect_right(starts, x) - 1
    return starts[i] if i >= 0 and x < starts[i] + funcs[starts[i]][0] else None
dem = dict(zip(starts, subprocess.run(["c++filt"], input="\n".join(funcs[a][1] for a in starts), capture_output=True, text=True).stdout.splitlines()))
callers = defaultdict(set); indirect_sites = defaultdict(int)
ins = re.compile(r"^\s*([0-9a-f]+):\s+(bl|blx|b|b\.w|b\.n|cbz|cbnz|b[a-z]{2}(?:\.w|\.n)?)\s+(?:r\d+,\s*)?([0-9a-f]+)\s")
blxr = re.compile(r"^\s*([0-9a-f]+):\s+(blx|bx)\s+(r\d+|ip|lr)\b")
for line in subprocess.run([OD, "-d", "--no-show-raw-insn", axf], capture_output=True, text=True).stdout.splitlines():
    m = ins.match(line)
    if m:
        s, d = owner(int(m.group(1), 16)), owner(int(m.group(3), 16))
        if s is not None and d is not None and s != d:
            callers[d].add(s)
        continue
    m = blxr.match(line)
    if m and m.group(2) == "blx":
        s = owner(int(m.group(1), 16))
        if s is not None:
            indirect_sites[s] += 1
veneer = {a for a in starts if funcs[a][1].endswith("_veneer")}
# words equal to a Thumb function address, in loadable sections: where they are
hdr = subprocess.run([OD, "-h", axf], capture_output=True, text=True).stdout
raw = open(axf, "rb").read()
held = defaultdict(list)
syms = []
for line in subprocess.run([NM, "-S", "-n", axf], capture_output=True, text=True).stdout.splitlines():
    p = line.split()
    if len(p) == 4:
        syms.append((int(p[0], 16), int(p[1], 16), p[3]))
syms.sort(); sstarts = [s[0] for s in syms]
def dsym(x):
    i = bisect.bisect_right(sstarts, x) - 1
    while i >= 0 and not (syms[i][0] <= x < syms[i][0] + max(syms[i][1], 1)):
        i -= 1
        if i < 0 or x - syms[i][0] > 1 << 20: return "?"
    return syms[i][2] if i >= 0 else "?"
for m in re.finditer(r"^\s*\d+\s+(\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+\S+\n\s+([A-Z, ]+)", hdr, re.M):
    name, size, vma, off, flags = m.group(1), int(m.group(2), 16), int(m.group(3), 16), int(m.group(5), 16), m.group(6)
    if "LOAD" not in flags or "CONTENTS" not in flags:
        continue
    blob = raw[off:off + size]
    for i in range(0, len(blob) - 3, 2):
        w = struct.unpack_from("<I", blob, i)[0]
        if w & 1 and (w & ~1) in funcs:
            o = owner(vma + i)
            if o in veneer:
                callers[w & ~1].add(o)   # a veneer's literal: a call
            else:
                held[w & ~1].append((name, vma + i, o))
# veneer callers -> real callers
def real_callers(f, seen=None):
    out = set()
    for c in callers[f]:
        if c in veneer:
            out |= {x for x in callers[c]}
        else:
            out.add(c)
    return out
# moved functions: input sections named in itc_cold.ld, found in the map
want = set(re.findall(r"\((\.text\.[^)\s]+)\)", open(ld).read()))
moved = set()
for m in re.finditer(r"^ (\.text\.\S+)\s*\n?\s+(0x[0-9a-f]+)\s+(0x[0-9a-f]+)", open(mapf).read(), re.M):
    if m.group(1) in want and int(m.group(3), 16):
        a = int(m.group(2), 16)
        if a in funcs: moved.add(a)
print(f"rules {len(want)}, moved functions found in the image {len(moved)}, {sum(funcs[a][0] for a in moved)} B, all in flash: {all(a >= 0x60000000 for a in moved)}")
# per-block code: reached from the audio interrupt by direct calls, plus every virtual/indirect target named like per-block code
PB = re.compile(r"::update\(\)|render|Render|process|Process|::tick|::run\(|onAudio|::next|Voice::.*\(|getOut|calc", re.I)
taken = set(held)
roots = {a for a in starts if a in taken and PB.search(dem[a])}
vt = subprocess.run([NM, axf], capture_output=True, text=True).stdout
for nm_ in ("software_isr", "DMA0_DMA16_IRQHandler", "SAI1_IRQHandler", "GPT1_IRQHandler", "AudioStream::update_all"):
    for a in starts:
        if nm_ in dem[a] or nm_ == funcs[a][1]:
            roots.add(a)
fwd = defaultdict(set)
for d, cs in callers.items():
    for c in cs: fwd[c].add(d)
hot, st = set(), list(roots)
while st:
    f = st.pop()
    if f in hot: continue
    hot.add(f)
    st.extend(fwd[f] - hot)
bad = sorted(a for a in moved if a in hot)
print(f"per-block set (direct closure of {len(roots)} roots: per-block-named address-taken functions + audio interrupt): {len(hot)} functions")
print(f"moved functions inside that set: {len(bad)}")
for a in bad:
    print("   ", funcs[a][0], dem[a][:110], "<-", "; ".join(sorted(dem[c][:60] for c in real_callers(a)))[:300])
tk = sorted(a for a in moved if a in taken)
print(f"moved functions whose address is held somewhere: {len(tk)}")
kinds = defaultdict(int)
for a in tk:
    for sec, at, o in held[a]:
        s = dsym(at)
        k = "init_array" if "init_array" in sec or s.startswith("__init_array") else ("vtable" if s.startswith("_ZTV") else ("visit table" if "vtable" in s or "_S_vtable" in s or "__gen_vtable" in s else f"{sec}:{s[:60]}"))
        kinds[k] += 1
        if not k.startswith(("init_array", "visit table")):
            print("    held:", dem[a][:90], "in", k)
print("  where:", dict(kinds))

# --- visit tables: which functions use the tables that hold moved code, or hold thunks that call moved code
def thunks_calling_moved():
    out = set()
    for a in moved:
        for c in real_callers(a):
            if "__gen_vtable_impl" in dem[c] or "__visit_invoke" in dem[c]:
                out.add(c)
    return out
interest = {a for a in moved if a in taken} | thunks_calling_moved()
# data words in loadable sections that point into a table location holding one of those
table_locs = {}
for a in interest:
    for sec, at, o in held[a]:
        table_locs[at] = a
# the table object containing each location (by symbol)
tables = defaultdict(set)
for at, a in table_locs.items():
    tables[dsym(at)].add(a)
tab_rng = {}
for s0, sz, nm_ in syms:
    if nm_ in tables:
        tab_rng[nm_] = (s0, s0 + max(sz, 4))
users = defaultdict(set)
for m in re.finditer(r"^\s*\d+\s+(\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+\S+\n\s+([A-Z, ]+)", hdr, re.M):
    name, size, vma, off, flags = m.group(1), int(m.group(2), 16), int(m.group(3), 16), int(m.group(5), 16), m.group(6)
    if "LOAD" not in flags or "CONTENTS" not in flags or "CODE" not in flags:
        continue
    blob = raw[off:off + size]
    for i in range(0, len(blob) - 3, 2):
        w = struct.unpack_from("<I", blob, i)[0]
        for t, (lo, hi) in tab_rng.items():
            if lo <= w < hi:
                o = owner(vma + i)
                if o is not None:
                    users[t].add(o)
nonmoved_users = defaultdict(set)
for t, us in users.items():
    for u in us:
        if u not in moved:
            nonmoved_users[t].add(u)
print(f"visit tables holding moved thunks or thunks that call moved code: {len(tables)}; tables with users: {len(users)}")
print(f"tables used by a function that is NOT moved: {len(nonmoved_users)}")
for t, us in sorted(nonmoved_users.items()):
    callees = sorted({dem[x][:70] for a in tables[t] for x in ([a] if a in moved else [d for d in fwd[a] if d in moved])})
    print("  table used by:", "; ".join(sorted(dem[u][:80] + (" [ITC]" if u < 0x20000 else " [flash]") + (" [per-block set]" if u in hot else "") for u in us)))
    print("      moved code reached:", "; ".join(callees)[:300])
for t in tables:
    if t not in users:
        print("  table with no user found:", t[:120], "range", tab_rng.get(t), "entries", len(tables[t]), [dem[a][:80] for a in list(tables[t])[:2]])
print("  table symbols:", sorted(t[:50] for t in tables)[:5])
odd = defaultdict(set)
for a in bad:
    for c in real_callers(a):
        if c in moved or "ParamHelper<" in dem[c] or "__gen_vtable_impl" in dem[c] or "__visit_invoke" in dem[c]:
            continue
        odd[c].add(a)
print(f"callers of per-block-set moved code that are neither moved, a parameter handler nor a visit thunk: {len(odd)}")
for c, ms in odd.items():
    print("   ", dem[c][:100], "->", "; ".join(dem[m][:50] for m in ms))
ph = {c for a in bad for c in real_callers(a) if "ParamHelper<" in dem[c]}
pcall = defaultdict(set)
for c in ph:
    for cc in real_callers(c): pcall[dem[cc][:70]].add(1)
print(f"parameter-handler lambdas calling moved code: {len(ph)}; their direct callers: {sorted(pcall)[:6]}; held in data: {sum(1 for c in ph if c in taken)}")
