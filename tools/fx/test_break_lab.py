#!/usr/bin/env python3
"""Twisted: builds Break Lab's screen on a computer against stand-ins (break_lab_stub.h) and runs test_break_lab.cpp."""
import os, shutil, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HERE = os.path.join(ROOT, "tools/fx")
with tempfile.TemporaryDirectory() as d:
    pads = open(os.path.join(ROOT, "core/AudioEngine/padToBeatNoteConverter.cpp")).read(); pads = pads[pads.index("constexpr uint8_t kPads"):pads.index("uint8_t PadToBeatNoteConverter::firstSlice()")]
    open(d + "/test_break_lab.cpp", "w").write(open(os.path.join(HERE, "test_break_lab.cpp")).read().replace("@@PADS@@", pads))
    for name in ("breakLab.cpp", "breakLab.h", "breakLabMemory.cpp", "breakLabMemory.h"):
        shutil.copy(os.path.join(ROOT, "core/interface/breakLab", name), d)
    for line in open(os.path.join(d, "breakLab.cpp")).read().splitlines() + open(os.path.join(d, "breakLabMemory.cpp")).read().splitlines() + ['#include "core/modulesBase.h"']:
        name = line.replace("<", '"').replace(">", '"').split('"')[1] if line.startswith("#include") else ""
        if name.endswith(".h") and name not in ("breakLab.h", "breakLabMemory.h", "sliceShape.h", "breakDrums.h", "breakLayer.h", "KeepStreaming.h"):
            path = os.path.join(d, name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            open(path, "w").write('#include "break_lab_stub.h"\n')
    subprocess.check_call(["g++", "-std=gnu++20", "-fno-access-control", "-DPLATFORM_IMX", "-O1", "-g", "-Wall", "-Wextra", "-Wno-class-memaccess", "-Wno-misleading-indentation", "-Wno-format-security", "-Wno-missing-field-initializers",
                           "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-I" + d, "-I" + HERE,
                           "-I" + os.path.join(ROOT, "core/effector"), "-I" + os.path.join(ROOT, "core/include"), d + "/test_break_lab.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
