#!/usr/bin/env python3
"""Twisted (TG-179): Safe Boot. The start's own functions (interface.cpp, interfaceMisc.cpp) with a folder as the card: which starts
open the last project, which ask, and that its files are never changed or deleted."""
import os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
def fn(path, name):
    s = open(f"{ROOT}/{path}").read().replace("\r\n", "\n")
    return re.search(r"(?ms)^[\w ]+ Interface::" + name + r"\([^)]*\)\n\{.*?^\}", s).group(0)
M = "core/interface/core/interfaceMisc.cpp"
code = "\n".join(fn(M, n) for n in ("openStartupProject", "keepWorkspace", "openNewProject", "startSafeBoot", "processSafeBoot", "detectProjectLoadState")) + "\n" + fn("core/interface/core/interface.cpp", "processOperatingMode")
start = re.search(r"(?ms)^void Interface::doStartTasks.*?^\}", open(ROOT + "/core/interface/core/interface.cpp").read().replace("\r\n", "\n")).group(0)
assert "setWorkspaceSaveSuspended(true)" in start
with tempfile.TemporaryDirectory() as d:
    open(d + "/functions.h", "w").write(code)
    subprocess.check_call(["g++", "-std=gnu++20", "-Wall", "-Wextra", "-Wno-format-truncation", "-fsanitize=address,undefined", "-I" + d, ROOT + "/tools/perf/test_safe_boot.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t", d]))
