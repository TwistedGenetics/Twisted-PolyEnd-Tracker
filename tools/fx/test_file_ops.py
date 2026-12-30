#!/usr/bin/env python3
"""Twisted (CE-026 to 028): the file manager's copy engine on a computer, with a card in memory that fails at every call."""
import os, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
with tempfile.TemporaryDirectory() as d:
    for h in ("Platform.h", "config.h", "fileManager.h", "util_string.h"):
        open(f"{d}/{h}", "w").write('#include "file_ops_stub.h"\n')
    subprocess.check_call(["g++", "-std=gnu++20", "-O1", "-g", "-Wall", "-Wextra", "-Wno-format-truncation", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined",
                           "-I" + d, "-I" + ROOT + "/tools/fx", "-I" + ROOT + "/core/interface/fileManager", ROOT + "/tools/fx/test_file_ops.cpp",
                           ROOT + "/core/interface/fileManager/FileOpsWorker.cpp", ROOT + "/core/interface/fileManager/FileRecovery.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
