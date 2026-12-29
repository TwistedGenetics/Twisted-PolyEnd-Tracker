#!/usr/bin/env python3
"""Twisted (CE-026 to 030): the file manager on the Tracker's own card library (FatFs, FAT32 and exFAT) and a card in memory.
The power goes after every single sector written; then the next start: every file must be whole, and safe to go on with."""
import os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FF = ROOT + "/platforms/imx/fatfs/source"
with tempfile.TemporaryDirectory() as d:
    for h in ("Platform.h", "config.h", "fileManager.h", "util_string.h"):
        open(f"{d}/{h}", "w").write('#include "file_card_stub.h"\n')
    conf = open(ROOT + "/platforms/imx/config/ffconf.h").read()  # the Tracker's settings
    conf = re.sub(r'#include\s+"(?!ffconf)[^"]*"', "", conf)
    open(d + "/ffconf.h", "w").write(conf)
    for f in ("ff.c", "ff.h", "ffunicode.c", "diskio.h"):
        open(f"{d}/{f}", "w").write(open(f"{FF}/{f}", errors="replace").read())
    san = ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"] if "--slow" in sys.argv else []
    for f in ("ff.c", "ffunicode.c"):
        subprocess.check_call(["gcc", "-O2", "-g", "-w", "-I" + d, "-c", f"{d}/{f}", "-o", f"{d}/{f}.o"] + san[:1])
    subprocess.check_call(["g++", "-std=gnu++20", "-O2", "-g", "-Wall", "-Wextra", "-Wno-format-truncation", "-Wno-misleading-indentation"] + san + ["-I" + d, "-I" + ROOT + "/tools/fx",
                           "-I" + ROOT + "/core/interface/fileManager", ROOT + "/tools/fx/test_file_powercut.cpp", ROOT + "/core/interface/fileManager/FileOpsWorker.cpp",
                           ROOT + "/core/interface/fileManager/FileRecovery.cpp", d + "/ff.c.o", d + "/ffunicode.c.o", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"] + [a for a in sys.argv[1:] if a != "--slow"]))
