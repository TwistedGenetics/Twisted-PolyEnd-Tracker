#!/usr/bin/env python3
"""Twisted hardware test package - SHA-256 check. Run this BEFORE flashing.

    python3 4_TOOLS/verify_package.py                (checks the package folder)
    python3 4_TOOLS/verify_package.py --card <path>  (also checks the copy on the SD card)

<path> is where the SD card shows up on your computer, e.g. /Volumes/TRACKER (Mac) or
E:\\ (Windows). Every file is compared with MANIFEST.sha256. Flash only if the last line
says "ALL OK". Standard library only.
"""
import hashlib
import os
import sys


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def main(argv):
    args = [a for a in argv if not a.startswith("--")]
    recovery_card = None
    if "--recovery-card" in argv:
        recovery_card = argv[argv.index("--recovery-card") + 1]
        args = [a for a in args if a != recovery_card]
    card = None
    if "--card" in argv:
        card = argv[argv.index("--card") + 1]
        args = [a for a in args if a != card]
    pkg = args[0] if args else os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    manifest = os.path.join(pkg, "MANIFEST.sha256")
    if not os.path.exists(manifest):
        print(f"DO NOT FLASH: {manifest} not found")
        return 1
    bad = 0
    count = 0
    card_expect = {}
    recovery_expect = {}
    with open(manifest) as fh:
        for line in fh:
            digest, name = line.rstrip("\n").split("  ", 1)
            name = name[2:] if name.startswith("./") else name
            count += 1
            path = os.path.join(pkg, name)
            if not os.path.exists(path):
                print(f"MISSING  {name}")
                bad += 1
            elif sha256(path) != digest:
                print(f"CHANGED  {name}")
                bad += 1
            if name.startswith("5_RECOVERY_CARD/"):
                recovery_expect[name] = digest
            if name.startswith("3_SD_CARD/"):
                card_expect[name[len("3_SD_CARD/"):]] = digest
    print(f"package: {count} files checked, {bad} problems")
    if recovery_card:
        # Review 07: for reset-button recovery, /Firmware must hold the recovery firmware and no other .ptf
        want = {n[len("5_RECOVERY_CARD/"):]: d for n, d in recovery_expect.items()}
        fdir = os.path.join(recovery_card, "Firmware")
        found = sorted(f for f in os.listdir(fdir) if f.lower().endswith(".ptf")) if os.path.isdir(fdir) else []
        rbad = bad
        if not os.path.isdir(fdir):
            print("NO /Firmware FOLDER ON THE CARD")
            rbad += 1
        for rel, digest in sorted(want.items()):
            path = os.path.join(recovery_card, rel)
            if not os.path.exists(path):
                print(f"NOT ON CARD  /{rel}")
                rbad += 1
            elif sha256(path) != digest:
                print(f"DIFFERENT ON CARD  /{rel}")
                rbad += 1
        for f in found:
            if "Firmware/" + f not in want:
                print(f"REMOVE FROM /Firmware BEFORE RECOVERY:  {f}")
                rbad += 1
        if rbad or not want:
            print("RECOVERY CARD NOT READY - /Firmware must contain only the recovery firmware")
            return 1
        print("RECOVERY CARD OK - /Firmware contains only the recovery firmware")
        return 0
    if card:
        cbad = 0
        for rel, digest in sorted(card_expect.items()):
            path = os.path.join(card, rel)
            if not os.path.exists(path):
                print(f"NOT ON CARD  /{rel}")
                cbad += 1
            elif sha256(path) != digest:
                print(f"DIFFERENT ON CARD  /{rel}")
                cbad += 1
        print(f"card: {len(card_expect)} files checked, {cbad} problems")
        bad += cbad
    else:
        print("card: not checked (add --card <path to the SD card>)")
    if bad:
        print("DO NOT FLASH - copy the files again and re-run this check")
        return 1
    print("ALL OK - safe to flash" if card else "ALL OK (package). Now copy to the card and check again with --card")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
