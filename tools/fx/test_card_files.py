#!/usr/bin/env python3
"""Twisted: the code that reads and writes effect presets, second samples and .pti files, taken from the firmware's
source and run on a computer against a card in memory that can fail at any call (test_card_files.cpp)."""
import os, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def source(path):
    return open(os.path.join(ROOT, path), newline="").read().replace("\r\n", "\n")


def function(text, start):
    i = text.index(start)
    return text[i:text.index("\n}\n", i) + 3]


loader = source("core/effector/ptfx_loader.cpp")
editor = source("core/interface/sampleEditor/fSampleEdit.cpp")
instrument = source("core/FileManager/fileManagerInstrument.cpp")
i = editor.index("struct PtfxPresetFileHeader")
parts = [function(loader, s) for s in ("static int32_t hostReadFile", "static int32_t hostWriteFile", "bool PtfxLoader::loadSecondaryWavFile",
                                       "const int16_t* PtfxLoader::getSecondarySample", "void PtfxLoader::setSelectedFilePath",
                                       "const char* PtfxLoader::getSelectedFilePath", "void PtfxLoader::clearSelectedFiles")]
parts += [editor[i:editor.index("static const char* loadModularPreset")], function(editor, "static const char* loadModularPreset"),
          function(editor, "static const char* saveModularPreset"), function(instrument, "bool cFileManager::saveInstrumentToPtiFile")]
with tempfile.TemporaryDirectory() as d:
    open(d + "/firmware_parts.inc", "w").write("\n".join(parts))
    subprocess.check_call(["g++", "-std=gnu++20", "-O1", "-g", "-Wall", "-Wextra", "-Wno-missing-field-initializers", "-fsanitize=address,undefined",
                           "-fno-sanitize-recover=undefined", "-I" + d, os.path.join(ROOT, "tools/fx/test_card_files.cpp"), "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
