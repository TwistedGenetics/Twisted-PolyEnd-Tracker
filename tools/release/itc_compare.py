#!/usr/bin/env python3
"""Twisted: the ITC (fast RAM) scans of a candidate against a baseline build, both Tracker+ images.

    itc_compare.py <baseline.axf> <candidate.axf> <toolchain prefix> <scan tools dir>

Each .axf needs its .map beside it. Prints the ITC section and region sizes, the totals of itc_cold_scan.py and every
flash function that ITC code calls in one image and not the other (itc_hot_scan.py). Exit 1: a new call from ITC into
flash, more ITC callers of one, or an ITC section of another size.
"""
import re
import subprocess
import sys


def out(*a):
    return subprocess.run(a, check=True, capture_output=True, text=True).stdout


def scan(axf, tc, tools):
    hot = out(sys.executable, "-I", f"{tools}/itc_hot_scan.py", axf, axf[:-4] + ".map", tc + "objdump", tc + "nm", "--list")
    calls = {}
    for line in hot.splitlines():
        m = re.match(r"\s*(\d+) (?:own|src)\s+flash-callees \d+ itc-callers\s+(\d+)\s\s(.*?)\s\s<- (.*)", line)
        if m:
            n, c, who = calls.get(m[3], (0, 0, ""))
            calls[m[3]] = (n + 1, c + int(m[2]), m[4])
    if not calls:
        raise SystemExit(f"{axf}: the hot scan found nothing: not a valid result")
    cold = out(sys.executable, "-I", f"{tools}/itc_cold_scan.py", axf, tc + "objdump", tc + "nm").splitlines()[0]
    size = {}
    for line in out(tc + "size", "-A", "-d", axf).splitlines():
        p = line.split()
        if len(p) == 3 and p[1].isdigit() and p[2].isdigit() and int(p[1]) and not p[0].startswith((".debug", ".comment", ".ARM.attributes")):
            size[p[0]] = (int(p[1]), int(p[2]))
    return calls, cold, size


def main(a):
    any_size = "--any-size" in a  # another version: only the calls are judged, memory_check.py judges the size
    a = [x for x in a if x != "--any-size"]
    if len(a) != 5:
        print(__doc__)
        return 2
    base, cand = scan(a[1], a[3], a[4]), scan(a[2], a[3], a[4])
    bad = 0
    itc = [sum(s for s, addr in x[2].values() if addr < 0x20000 and s) for x in (base, cand)]
    print(f"sections at ITC addresses: baseline {itc[0]} B, candidate {itc[1]} B, change {itc[1] - itc[0]:+d} B")
    bad += itc[0] != itc[1] and not any_size
    for name in sorted(set(base[2]) | set(cand[2])):
        b, c = base[2].get(name, (0, 0))[0], cand[2].get(name, (0, 0))[0]
        if b != c:
            print(f"  section {name}: {b} -> {c} ({c - b:+d} B)")
    print("baseline:  " + base[1])
    print("candidate: " + cand[1])
    new = 0
    for f in sorted(set(base[0]) | set(cand[0])):
        b, c = base[0].get(f, (0, 0, "")), cand[0].get(f, (0, 0, ""))
        if b[:2] != c[:2]:
            worse = c[1] > b[1]
            new += worse
            print(f"  {'NEW ' if worse else 'gone'} ITC callers {b[1]} -> {c[1]}: {f}  <- {c[2] or b[2]}")
    print(f"flash functions called from ITC: baseline {len(base[0])}, candidate {len(cand[0])}; new or more callers: {new}")
    bad += new
    print("ITC COMPARE " + ("DIFFERS" if bad else "UNCHANGED"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
