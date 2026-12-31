#!/usr/bin/env python3
"""Twisted release: the memory that an image uses, against the numbers that were reviewed.
memory_check.py <image.axf> <toolchain prefix> <region=bytes> ...   regions: ITC, DTC, OC, EXT (external RAM)
Fails unless each is exactly the number given, or in the range given (low..high)."""
import subprocess
import sys

REGIONS = {"ITC": (0x00000008, 0x00020000), "DTC": (0x20000000, 0x20060000), "OC": (0x20200000, 0x20210000), "EXT": (0x80000000, 0x84000000)}


def used(axf, tc):
    """From the start of the region to the end of its last section, as the linker counts it."""
    end = dict.fromkeys(REGIONS, 0)
    for line in subprocess.run([tc + "size", "-A", "-d", axf], check=True, capture_output=True, text=True).stdout.splitlines():
        p = line.split()
        if len(p) != 3 or not p[1].isdigit() or not p[2].isdigit() or int(p[1]) == 0 or p[0].startswith((".debug", ".comment", ".ARM.attributes", ".stab")):
            continue
        for name, (lo, hi) in REGIONS.items():
            if lo <= int(p[2]) < hi:
                end[name] = max(end[name], int(p[2]) + int(p[1]) - lo)
    return end


def main(a):
    if len(a) < 4:
        print(__doc__)
        return 2
    have, bad = used(a[1], a[2]), False
    for want in a[3:]:
        name, n = want.split("=")
        low, _, high = n.partition("..")
        ok = int(low) <= have[name] <= int(high or low)
        bad |= not ok
        print(f"{name}: {have[name]} B, reviewed {n} B{'' if ok else '  DIFFERENT'}")
    print("MEMORY " + ("DIFFERS" if bad else "AS REVIEWED"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
