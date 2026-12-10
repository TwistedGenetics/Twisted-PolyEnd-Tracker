#!/usr/bin/env python3
"""Twisted (OD-011): small flash functions that ITC code calls through a veneer.

    itc_hot_scan.py <firmware.axf> <firmware.map> <objdump> <nm> [--ld MAXBYTES] [--list]

ITC code that calls a function in flash goes through an 8-byte veneer in ITC (a load into pc) and fetches
the callee through the I-cache from QSPI flash. For a small callee the veneer costs about what the callee
itself would cost in ITC. Lists every such callee with its size, the ITC functions that call it, its own
flash callees and the input section it is in.
--ld MAXBYTES prints linker-script lines (for the ITC section) for callees of at most MAXBYTES that
  - are in a section of their own (.text.<name>, -ffunction-sections), so the linker can place them,
  - call nothing else in flash (moving one never adds a veneer), and
  - are not error or start-up paths.
Callees in a shared section (.audio_flash_functions: AUDIO_CORE_FLASH in the source) are listed with
"source" instead: only a change of attribute can move them.
"""
import bisect, re, subprocess, sys
from collections import defaultdict

axf, mapf, objdump, nm = sys.argv[1:5]
maxld = int(sys.argv[sys.argv.index("--ld") + 1]) if "--ld" in sys.argv else None
# fabsf: libm's has an unwind-table entry in flash, which cannot reach ITC (R_ARM_PREL31)
DENY = re.compile(r"abort|__throw|atexit|_GLOBAL__sub_I|__cxa|twPerf|twCrash|assert|_exit|_sbrk|malloc|free|^fabsf$")

def is_itc(a): return a < 0x20000

funcs, demangled = {}, {}
for flag, store in (([], funcs), (["-C"], demangled)):
    out = subprocess.run([nm, "-S"] + flag + [axf], capture_output=True, text=True).stdout
    for line in out.splitlines():
        p = line.split(" ", 3)
        if len(p) == 4 and p[2] in "TtWw":
            a, s = int(p[0], 16) & ~1, int(p[1], 16)
            if s and (a not in store or store[a][0] < s):
                store[a] = (s, p[3])
starts = sorted(funcs)
byname = {v[1]: a for a, v in funcs.items()}

def owner(a):
    i = bisect.bisect_right(starts, a) - 1
    if i >= 0 and a < starts[i] + funcs[starts[i]][0]:
        return starts[i]
    return None

def target_of_veneer(a):
    n = funcs[a][1]
    if n.startswith("__") and n.endswith("_veneer"):
        return byname.get(n[2:-len("_veneer")])
    return None

# input sections from the map: (start, size, section name, file)
secs = []
pending = None
sec_re = re.compile(r"^ (\.[^\s]+)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)")
name_only = re.compile(r"^ (\.[^\s]+)$")
cont_re = re.compile(r"^\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)")
for line in open(mapf):
    m = sec_re.match(line)
    if m:
        secs.append((int(m.group(2), 16), int(m.group(3), 16), m.group(1), m.group(4))); pending = None; continue
    m = name_only.match(line)
    if m:
        pending = m.group(1); continue
    if pending:
        m = cont_re.match(line)
        if m:
            secs.append((int(m.group(1), 16), int(m.group(2), 16), pending, m.group(3)))
        pending = None
secs = [s for s in secs if s[1] > 0]
secs.sort()
sec_starts = [s[0] for s in secs]

def section_of(a):
    i = bisect.bisect_right(sec_starts, a) - 1
    if i >= 0 and a < secs[i][0] + secs[i][1]:
        return secs[i]
    return None

calls = defaultdict(set)  # caller -> callees (veneers resolved)
ins = re.compile(r"^\s*([0-9a-f]+):\s+(bl|blx|b|b\.w|b\.n|b[a-z]{2}(?:\.w|\.n)?)\s+([0-9a-f]+)\s")
dis = subprocess.run([objdump, "-d", "--no-show-raw-insn", axf], capture_output=True, text=True).stdout
for line in dis.splitlines():
    m = ins.match(line)
    if not m:
        continue
    src, dst = owner(int(m.group(1), 16)), owner(int(m.group(3), 16))
    if src is None or dst is None or src == dst:
        continue
    t = target_of_veneer(dst)
    calls[src].add(t if t is not None else dst)

itc_callers = defaultdict(set)
for src, ds in calls.items():
    if is_itc(src) and target_of_veneer(src) is None:
        for d in ds:
            if not is_itc(d):
                itc_callers[d].add(src)

rows = []
for f, cs in itc_callers.items():
    size, name = funcs[f]
    flash_callees = sorted(d for d in calls[f] if not is_itc(d))
    sec = section_of(f)
    own = sec is not None and sec[2].startswith(".text.") and sec[0] == f and sec[1] <= size + 3
    rows.append((size, f, name, cs, flash_callees, sec, own))
rows.sort()

if "--list" in sys.argv or maxld is None:
    for size, f, name, cs, fc, sec, own in rows:
        print(f"{size:5d} {'own ' if own else 'src '} flash-callees {len(fc)} itc-callers {len(cs):2d}  "
              f"{demangled.get(f, (0, name))[1][:90]}  <- {', '.join(demangled.get(c, (0, funcs[c][1]))[1][:40] for c in sorted(cs)[:3])}")
if maxld is not None:
    total = 0
    for size, f, name, cs, fc, sec, own in rows:
        if size > maxld or fc or DENY.search(name):
            continue
        dm = demangled.get(f, (0, name))[1].replace("*/", "* /")
        if own:
            print(f"        *({sec[2]}) /* {size} {dm} */")
            total += size
        else:
            print(f"        /* source: {size} {dm} ({sec[2] if sec else '?'}) */")
    print(f"        /* {total} B by section */")
