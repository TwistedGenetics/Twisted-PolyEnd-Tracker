#!/usr/bin/env python3
"""Twisted (TWP-088): a key held while the Tracker starts. The real Keys.cpp against a model of the TCA8418 keypad chip.
[git ref]: that version's driver, which must miss the key (as v1.23.1 did)."""
import os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); ref = sys.argv[1] if len(sys.argv) > 1 else None
def text(p): return (subprocess.check_output(["git", "-C", ROOT, "show", f"{ref}:{p}"], text=True) if ref else open(f"{ROOT}/{p}").read()).replace("\r\n", "\n")
with tempfile.TemporaryDirectory() as d:
    for n in ("Keys.h", "Keys.cpp"): open(f"{d}/{n}", "w").write(re.sub(r'(?m)^#include ".*$', "", text("platforms/imx/source/Drivers/" + n)))
    subprocess.check_call(["g++", "-std=gnu++20", "-w", "-fsanitize=address,undefined", "-I" + d, ROOT + "/tools/perf/test_keys_at_start.cpp", "-o", d + "/t"])
    r = subprocess.call([d + "/t"])
    if ref: print("ok: that version misses the key" if r else "FAIL: that version should miss it"); r = 0 if r else 1
    sys.exit(r)
