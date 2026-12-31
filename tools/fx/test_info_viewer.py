#!/usr/bin/env python3
"""Twisted (CE-031): builds the text viewer on a computer against stand-ins (info_viewer_stub.h) and runs test_info_viewer.cpp.
test_info_viewer.py [picture.ppm]: also saves what the screen shows of a text picture."""
import os, shutil, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HERE = os.path.join(ROOT, "tools/fx")
OWN = ("AnsiRenderer.h", "AnsiRenderer.cpp", "AnsiFonts.cpp", "infoViewer.h", "fInfoViewer.cpp", "gInfoViewer.cpp")
with tempfile.TemporaryDirectory() as d:
    for name in OWN:
        text = open(os.path.join(ROOT, "core/interface/infoViewer", name)).read().replace("extern uint8_t externalRamScratchBuff[];", "")
        text = text.replace('"infoViewer/infoViewer.h"', '"infoViewer.h"')
        open(os.path.join(d, name), "w").write(text)
        for line in text.splitlines():
            inc = line.split('"')[1] if line.startswith('#include "') else "cr_section_macros.h" if "cr_section" in line else ""
            if inc and inc not in OWN:
                os.makedirs(os.path.dirname(os.path.join(d, inc)), exist_ok=True)
                open(os.path.join(d, inc), "w").write('#include "info_viewer_stub.h"\n')
    subprocess.check_call(["g++", "-std=gnu++20", "-DPLATFORM_IMX", "-fno-access-control", "-O1", "-g", "-Wall", "-Wextra", "-Wno-unused-function", "-Wno-unused-variable", "-Wno-missing-field-initializers",
                           "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-I" + d, "-I" + HERE, os.path.join(HERE, "test_info_viewer.cpp"), "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"] + sys.argv[1:]))
