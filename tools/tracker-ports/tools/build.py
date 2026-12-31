#!/usr/bin/env python3
"""Builds the ported effects into .ptfx files with the fork's own ptfx_builder.py.

    python3 tools/build.py --sdk <repo>/editor-fx-sdk [--toolchain <folder>/arm-none-eabi-] [-o build]
"""
import argparse, os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PORTS = {"horizon": "horizon.cpp", "warp": "warp.cpp"}
# Lines altered in the copy that is compiled. Each must be found exactly once, or the build stops: then the
# original has changed there and the port needs a look.
EDITS = {"horizon": [("horizon_engine.h", "static constexpr int kLineLen = 61440;", "static constexpr int kLineLen = HORIZON_LINE_LEN;")]}
# Short calls (the files are far below 16 MB): long ones go through a table of fixed addresses.
CXX = "-mno-long-calls -std=gnu++14 -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-unwind-tables -fno-asynchronous-unwind-tables -fsingle-precision-constant -fvisibility=hidden".split()


def prepare(port, work):
    src = os.path.join(work, port + "_src")
    shutil.rmtree(src, ignore_errors=True)
    shutil.copytree(os.path.join(HERE, port, "upstream"), src)
    for name, old, new in EDITS.get(port, []):
        path = os.path.join(src, name)
        text = open(path).read()
        if text.count(old) != 1:
            sys.exit(f"{port}: '{old}' is no longer in {name}. The original changed there; update EDITS in tools/build.py")
        open(path, "w").write(text.replace(old, new))
    return src


def check_object(gcc, obj):
    """The file must work at any address: no table of fixed addresses, no constructors, nothing missing."""
    text = subprocess.check_output([gcc[:-3] + "objdump", "-r", obj], text=True) + subprocess.check_output([gcc[:-3] + "objdump", "-h", obj], text=True)
    if "R_ARM_GOT32" in text or ".init_array" in text or ".ARM.ex" in text:
        sys.exit(f"{obj}: would not work where the Tracker loads it (fixed addresses or start-up code)")


def build(port, sdk, out, toolchain=""):
    sys.path.insert(0, sdk)
    import ptfx_builder
    os.makedirs(out, exist_ok=True)
    src, real = prepare(port, out), subprocess.run

    def run(cmd, **kw):  # the builder is made for C; these files are C++
        if any(str(c).endswith(".cpp") for c in cmd):
            cmd = cmd[:-4] + CXX + [f"-I{src}", "-I" + os.path.join(HERE, "shared")] + cmd[-4:]
        res = real(cmd, **kw)
        if any(str(c).endswith(".cpp") for c in cmd) and res.returncode == 0:
            check_object(cmd[0], cmd[-1])
        return res
    ptfx_builder.subprocess.run = run
    try:
        target = os.path.join(out, port + ".ptfx")
        ptfx_builder.build_ptfx(os.path.join(HERE, port, PORTS[port]), target, toolchain_prefix=toolchain)
    finally:
        ptfx_builder.subprocess.run = real
    return target


if __name__ == "__main__":
    a = argparse.ArgumentParser()
    a.add_argument("--sdk", required=True); a.add_argument("--toolchain", default=""); a.add_argument("-o", default=os.path.join(HERE, "build"))
    a = a.parse_args()
    for p in PORTS:
        build(p, os.path.abspath(a.sdk), a.o, a.toolchain)
