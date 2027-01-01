#!/usr/bin/env python3
"""Twisted (CE-025): the file manager's screen against stand-ins, with the real engine, file browser and card library.
Buttons at random; what was not chosen to go must still be there, whole, and no text or list may point nowhere."""
import os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FF = ROOT + "/platforms/imx/fatfs/source"
with tempfile.TemporaryDirectory() as d:
    names = set()
    for f in ("core/interface/fileManager/FileManagerModule.cpp", "core/interface/fileManager/FileManagerModule.h", "core/interface/fileManager/FileOpsWorker.cpp", "core/interface/fileManager/FileRecovery.h", "core/source/FileBrowser.cpp", "core/interface/fileManager/SystemFolder.cpp"):
        names |= set(re.findall(r'#include "([^"]+)"', open(f"{ROOT}/{f}").read()))
    for h in names - {"ProjectJob.h", "SdPaths.h", "SystemFolder.h", "FileManagerModule.h", "FileOpsWorker.h", "FileRecovery.h", "FileBrowser.h"}:
        os.makedirs(os.path.dirname(f"{d}/{h}"), exist_ok=True)
        open(f"{d}/{h}", "w").write('#include "file_screen_stub.h"\n')
    for h in ("Platform.h", "config.h", "util_string.h"):
        open(f"{d}/{h}", "w").write('#include "file_screen_stub.h"\n')
    open(d + "/cr_section_macros.h", "w").write("")
    open(d + "/SdPaths.h", "w").write(open(ROOT + "/core/include/SdPaths.h").read())
    open(d + "/FileBrowser.h", "w").write(open(ROOT + "/core/source/FileBrowser.h").read())
    conf = open(ROOT + "/platforms/imx/config/ffconf.h").read()  # the Tracker's settings
    conf = re.sub(r'#include\s+"(?!ffconf)[^"]*"', "", conf)
    open(d + "/ffconf.h", "w").write(conf)
    for f in ("ff.c", "ff.h", "ffunicode.c", "diskio.h"):
        open(f"{d}/{f}", "w").write(open(f"{FF}/{f}", errors="replace").read())
    san = ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"] 
    for f in ("ff.c", "ffunicode.c"):
        subprocess.check_call(["gcc", "-O2", "-g", "-w", "-I" + d, "-c", f"{d}/{f}", "-o", f"{d}/{f}.o"] + san[:1])
    subprocess.check_call(["g++", "-std=gnu++20", "-DTW_HOST_TEST", "-DFEATURE_SYNTH", "-O2", "-g", "-Wall", "-Wextra", "-Wno-missing-field-initializers", "-Wno-unused-variable", "-Wno-class-memaccess", "-Wno-unused-parameter", "-Wno-format-truncation", "-Wno-format-truncation", "-Wno-misleading-indentation"] + san + ["-I" + d, "-I" + ROOT + "/tools/fx",
                           "-I" + ROOT + "/core/synth", "-I" + ROOT + "/core/synth/engines", "-I" + ROOT + "/core/interface", "-I" + ROOT + "/core/FileManager", "-I" + ROOT + "/core/include", ROOT + "/tools/fx/project_engines_stub.cpp", ROOT + "/core/interface/fileManager/ProjectJob.cpp", ROOT + "/core/interface/fileManager/ProjectZip.cpp", ROOT + "/core/synth/engines/ProjectSounds.cpp", ROOT + "/core/synth/psyn/PluginParts.cpp", ROOT + "/core/FileManager/instrumentFileValidation.cpp", "-I" + ROOT + "/core/interface/fileManager", ROOT + "/tools/fx/test_file_screen.cpp", ROOT + "/core/interface/fileManager/FileOpsWorker.cpp",
                           ROOT + "/core/interface/fileManager/FileRecovery.cpp", ROOT + "/core/interface/fileManager/FileManagerModule.cpp", ROOT + "/core/source/FileBrowser.cpp", ROOT + "/core/interface/fileManager/SystemFolder.cpp", ROOT + "/core/source/SdPaths.cpp", d + "/ff.c.o", d + "/ffunicode.c.o", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"] + [a for a in sys.argv[1:] if a != "--slow"]))
