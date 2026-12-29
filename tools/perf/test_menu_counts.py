#!/usr/bin/env python3
"""Twisted: a Config menu drops, without a word, every item past the number of places it was made with. Counts them."""
import re, subprocess, sys, tempfile, os
root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
src = open(root + "/core/interface/configEditor/configMenu.cpp", encoding="utf-8", errors="replace").read()
bad = 0
for name, flags in (("Tracker+", ["-DPLATFORM_IMX"]), ("Mini", ["-DPLATFORM_IMX", "-DTRACKER_MINI"]), ("Original", [])):
    body = "\n".join(l for l in src.splitlines() if not l.lstrip().startswith("#include"))
    out = subprocess.run(["g++", "-x", "c++", "-E", "-P", *flags, "-"], input=body, capture_output=True, text=True, check=True).stdout
    const = {m[1]: int(m[2]) for m in re.finditer(r"constexpr uint8_t (\w+) = (\d+);", out)}
    for m in re.finditer(r"cMenuGroup (\w+)\((\w+), [^,]+, (\w+)\);", out):
        room = const.get(m[3]) or int(m[3])
        items = len(re.findall(r"cMenuItem \w+\(\s*%s\s*," % m[1], out)) + len(
            [g for g in re.finditer(r"cMenuGroup (\w+)\((\w+),", out) if g[2] == m[1] and g[1] != m[1]])
        if items != room:
            bad += 1
            print(f"FAIL  {name}: {m[1]} has {items} items and {room} places")
print(f"menu counts: {bad} failed")
sys.exit(bad > 0)
