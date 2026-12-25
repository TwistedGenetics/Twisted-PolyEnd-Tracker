#!/usr/bin/env python3
"""Twisted release: the new Tracker+ image against the accepted one.

    image_compare.py <accepted.axf> <new.axf> <accepted.ptf> <new.ptf> <toolchain prefix>

Exit 1: a section in RAM (ITC, DTC, OC, external RAM) has another size or address, or a file cannot be read.
Reported for the review, not judged: the change in flash, functions and variables that are new, gone or of another size,
and the bytes of the firmware file that differ (the version and the build number are stored in it, so the two can never
be the same file).
"""
import subprocess
import sys

FLASH = range(0x60000000, 0x70000000)


def out(*a):
    return subprocess.run(a, check=True, capture_output=True, text=True).stdout


def sections(axf, tc):
    res = {}
    for line in out(tc + "size", "-A", "-d", axf).splitlines():
        p = line.split()
        if len(p) == 3 and p[1].isdigit() and p[2].isdigit() and int(p[1]) \
                and not p[0].startswith((".debug", ".comment", ".ARM.attributes")):
            res[p[0]] = (int(p[1]), int(p[2]))
    return res


def symbols(axf, tc):
    res = {}
    for line in out(tc + "nm", "-S", axf).splitlines():
        p = line.split(" ", 3)
        if len(p) == 4 and int(p[1], 16):
            res.setdefault(p[3], []).append(int(p[1], 16))
    return {k: sorted(v) for k, v in res.items()}


def hexfile(path):
    """The bytes of an Intel HEX file by address, every line's checksum checked."""
    mem, base = {}, 0
    for n, line in enumerate(open(path, encoding="ascii"), 1):
        b = bytes.fromhex(line.strip()[1:])
        if line[0] != ":" or sum(b) & 255 or len(b) != b[0] + 5:
            raise SystemExit(f"{path}: line {n} is damaged")
        kind, data, at = b[3], b[4:-1], int.from_bytes(b[1:3], "big")
        if kind == 0:
            for i, v in enumerate(data):
                mem[base + at + i] = v
        elif kind == 4:
            base = int.from_bytes(data, "big") << 16
        elif kind == 2:
            base = int.from_bytes(data, "big") << 4
    if not mem:
        raise SystemExit(f"{path}: no data")
    return mem


def compare_files(a, b):
    a, b = hexfile(a), hexfile(b)
    both = a.keys() & b.keys()
    diff = sorted(x for x in both if a[x] != b[x])
    runs = []
    for x in diff:
        if runs and x - runs[-1][1] <= 4:
            runs[-1][1] = x
        else:
            runs.append([x, x])
    print(f"firmware file: {len(a)} and {len(b)} bytes; {len(diff)} bytes differ in {len(runs)} places")
    for lo, hi in runs[:40]:
        old, new = (bytes(m.get(x, 0) for x in range(lo, hi + 1)) for m in (a, b))
        print(f"  {lo:08x}  {old[:16].hex()} -> {new[:16].hex()}  {old[:16]!r} -> {new[:16]!r}")
    if len(runs) > 40:
        print("  (the first 40 shown: code that moved gives many small differences)")


def main(a):
    if len(a) != 6:
        print(__doc__)
        return 2
    bad = False
    s, n = sections(a[1], a[5]), sections(a[2], a[5])
    if not s or not n:
        print("no sections read: not a valid result")
        return 1
    for k in sorted(s.keys() | n.keys()):
        if s.get(k) != n.get(k):
            flash = all(v is None or v[1] in FLASH for v in (s.get(k), n.get(k)))
            bad |= not flash
            print(f"section {k}: {s.get(k)} -> {n.get(k)} {'(flash)' if flash else 'RAM CHANGED'}")
    x, y = symbols(a[1], a[5]), symbols(a[2], a[5])
    gone, new = sorted(x.keys() - y.keys()), sorted(y.keys() - x.keys())
    for what, names in (("gone", gone), ("new", new)):
        for k in names[:20]:
            print(f"symbol {what}: {k[:120]}")
    sized = sorted(k for k in x.keys() & y.keys() if x[k] != y[k])
    print(f"symbols: {len(x)} in both images; {len(sized)} of another size")
    for k in sized[:20]:
        print(f"  {x[k]} -> {y[k]} {k[:110]}")
    compare_files(a[3], a[4])
    print("IMAGE COMPARE " + ("CHANGED" if bad else "OK"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
