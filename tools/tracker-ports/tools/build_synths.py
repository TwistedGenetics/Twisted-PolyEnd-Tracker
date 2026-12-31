#!/usr/bin/env python3
"""Builds the ported synths into .psyn plugins and writes their presets.

    python3 tools/build_synths.py --kit <tracker-ce>/synth-plugin-sdk [--toolchain <folder>/arm-none-eabi-] [-o build]

The kit is the one in Polyend's tracker-ce repository (1.1 or later).
"""
import argparse, json, os, struct, subprocess

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SYNTHS = {"rollers": ("ROLLERS", "Rollers", 1), "hoover": ("HOOVER", "Hoover", 4)}  # code, name, most voices
FLAGS = ("-std=gnu++17 -O3 -DNDEBUG -mcpu=cortex-m7 -mthumb -mfloat-abi=hard -mfpu=fpv5-sp-d16 -mword-relocations -fno-exceptions -fno-rtti -fno-use-cxa-atexit "
         "-fno-threadsafe-statics -fno-math-errno -ffunction-sections -fdata-sections -fno-common -fno-builtin-printf -Wno-psabi").split()


def includes(synth):
    return [f"-I{HERE}/{p}" for p in (f"{synth}/upstream", "shared/psyn", "shared/mpc-kit")]


def varint(n):
    out = bytearray()
    while n > 127:
        out.append(n & 127 | 128); n >>= 7
    return bytes(out + bytes([n]))


def patch(type_id, values):
    """The Tracker's preset file: 1 = synth number, 6 = one value each, in order. Macros are left at the synth's own."""
    return b"\x08" + varint(type_id) + b"".join(b"\x32\x05\x0d" + struct.pack("<f", v) for v in values)


def presets(synth, out, type_id=200):  # 200: a plugin in Twisted firmware
    code = SYNTHS[synth][0]
    folder = os.path.join(out, "Patches", "PLUG-" + code)
    os.makedirs(folder, exist_ok=True)
    for name, values in json.load(open(os.path.join(HERE, synth, "presets.json"))).items():
        open(os.path.join(folder, name.replace("/", "-") + ".patch"), "wb").write(patch(type_id, values))
    return folder


def build(synth, kit, out, toolchain="arm-none-eabi-"):
    os.makedirs(out, exist_ok=True)
    code, title, voices = SYNTHS[synth]
    elf, target = os.path.join(out, synth + ".elf"), os.path.join(out, code + ".psyn")
    subprocess.check_call([toolchain + "g++", *FLAGS, *includes(synth), f"-I{kit}/include/psyn", f"{HERE}/{synth}/{synth}.cpp",
                           "-nostartfiles", "--specs=nano.specs", f"-T{kit}/tools/psyn.ld", "-Wl,--gc-sections", "-Wl,--emit-relocs", "-lm", "-o", elf])
    subprocess.check_call(["python3", f"{kit}/tools/psyn_builder.py", "--elf", elf, "--out", target, "--code-name", code, "--display-name", title, "--patch-folder", code,
                           "--type-id-wave", "0", "--type-id-play-tracker", "0", "--default-voices", str(voices), "--max-voices", str(voices), "--output-channels", "1", "--renders-aux", "0",
                           "--has-sample-slots", "0", "--supports-idle-sleep", "1", "--has-voice-tick-idle", "1", "--has-randomize-patch", "0"])
    return target


if __name__ == "__main__":
    a = argparse.ArgumentParser(); a.add_argument("--kit", required=True); a.add_argument("--toolchain", default="arm-none-eabi-"); a.add_argument("-o", default=os.path.join(HERE, "build"))
    a = a.parse_args()
    for s in SYNTHS:
        print(build(s, os.path.abspath(a.kit), a.o, a.toolchain)); presets(s, a.o)
