#!/usr/bin/env python3
"""Twisted (TG-157 to 163, 165, 178): Project Check, Collect All and Restore with the firmware's own CRAFTY and DX7 engines, on the
Tracker's card library and cards in memory. test_archive.cpp has the tests. --all: every power cut instead of a sample."""
import glob, os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FF, C, HERE = ROOT + "/platforms/imx/fatfs/source", ROOT + "/core", ROOT + "/tools/archive"
with tempfile.TemporaryDirectory() as d:
    conf = open(ROOT + "/platforms/imx/config/ffconf.h").read()
    open(d + "/ffconf.h", "w").write(re.sub(r'#include\s+"(?!ffconf)[^"]*"', "", conf))
    for f in ("ff.c", "ff.h", "ffunicode.c", "diskio.h"):
        open(f"{d}/{f}", "w").write(open(f"{FF}/{f}", errors="replace").read())
    open(d + "/fileManager.h", "w").write('#pragma once\n#include "Platform.h"\nstruct Manager { bool updateProjectFileMetadata(const char*, const char* = nullptr) { return true; } void updatePtiInstrumentName(const char*, const char* = nullptr) {} };\nextern Manager newFileManager;\n')
    open(d + "/Tracker.h", "w").write('#pragma once\n#include "Platform.h"\nextern unsigned testMs; extern FileSystem* testCard;\nstruct Clock { uint32_t millis() { return testMs; } uint32_t micros() { return testMs * 1000u + 1; } };\nstruct Tracker { Clock c; static Tracker* getInstance() { static Tracker t; return &t; } Tracker* getPlatform() { return this; } FileSystem* getFileSystem() { return testCard; } Clock* getTimer() { return &c; } };\n')
    inc = [f"-I{d}"] + [f"-I{C}/{p}" for p in ("include", "config", "source", "synth", "synth/engines", "synth/crafty", "synth/dreadnought", "libs", "libs/crafty", "interface", "interface/fileManager", "FileManager")] + [f"-I{ROOT}/{p}" for p in ("util/include", "util/3rdparty", "synth/include")]
    defs = ["-DFMT_HEADER_ONLY", "-DFEATURE_SYNTH", "-DTWISTED_HOST_TEST", "-DPLATFORM_IMX", "-ffp-contract=off", "-g", "-O1"]
    san = ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
    jobs, objects = [], []
    def add(src, cpp=True, own=False):
        o = f"{d}/{len(objects)}.o"; objects.append(o)
        cmd = (["g++", "-std=gnu++20"] if cpp else ["gcc"]) + defs + inc + (["-Wall", "-Wextra", "-Wno-misleading-indentation", "-Wno-format-truncation"] + san if own else ["-w"]) + ["-c", src, "-o", o]
        jobs.append(subprocess.Popen(cmd))
    for f in ("ff.c", "ffunicode.c"): add(f"{d}/{f}", False)
    for f in sorted(glob.glob(C + "/synth/crafty/*.c")) + [C + "/synth/dreadnought/dn_fm.c"]: add(f, False)
    for f in ("CraftySynthVoice", "FmSynthVoice", "CraftyTables", "CraftyTableRefs", "CraftyBanks", "Favourites"): add(f"{C}/synth/engines/{f}.cpp")
    add(C + "/synth/engines/ProjectEngines.cpp", own=True)
    add(C + "/synth/engines/ProjectSounds.cpp", own=True)
    add(C + "/synth/psyn/PluginParts.cpp", own=True)
    for f in ("ProjectJob", "FileOpsWorker", "FileRecovery"): add(f"{C}/interface/fileManager/{f}.cpp", own=True)
    for f in ("FileManager/instrumentFileValidation", "source/SubfolderList", "source/OneCallBuffer"): add(f"{C}/{f}.cpp")
    add(ROOT + "/platforms/imx/source/util_string.cpp")
    add(HERE + "/test_archive.cpp", own=True)
    if any([j.wait() for j in jobs]): sys.exit("does not compile")
    subprocess.check_call(["g++"] + san + objects + ["-lm", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"] + sys.argv[1:]))
