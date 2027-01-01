#!/usr/bin/env python3
"""Twisted (TG-157 to 163, 165, 178): Project Check, Collect All and Restore with the firmware's own CRAFTY and DX7 engines, on the
Tracker's card library and cards in memory. test_archive.cpp has the tests. --all: every power cut instead of a sample."""
import glob, io, os, random, re, shutil, subprocess, sys, tempfile, zipfile, zlib
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FF, C, HERE = ROOT + "/platforms/imx/fatfs/source", ROOT + "/core", ROOT + "/tools/archive"
def zips(d):
    """TG-176: the Tracker's ZIP read by Python and unzip; ZIPs as computers write them read by the Tracker; damaged and hostile ones"""
    z = d + "/zip"; os.mkdir(z)
    if subprocess.call([d + "/t", "zipout", z]): return 1
    own = zipfile.ZipFile(z + "/own.zip"); assert own.testzip() is None; names = own.namelist(); files = {n: own.read(n) for n in names}
    assert names[0] == "Jungle One/archive.txt" and len(names) > 8 and all(i.compress_type == 0 for i in own.infolist())
    if shutil.which("unzip"): subprocess.check_call(["unzip", "-tqq", z + "/own.zip"])
    listed = [l.split("\t") for l in files[names[0]].decode().splitlines() if l.startswith("file\t")]
    assert len(listed) == len(names) - 1 and all(zlib.crc32(files["Jungle One/" + l[3]]) == int(l[1], 16) for l in listed)
    def make(name, level=6, top="Jungle One/", junk=False, stream=False, comment=b"", strategy=None, order=None, add=()):
        class Pipe(io.RawIOBase): # no seeking: sizes follow the data, as the Mac writes them
            def __init__(self): self.b = bytearray()
            def writable(self): return True
            def write(self, x): self.b += x; return len(x)
        out = Pipe() if stream else io.BytesIO()
        with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED if level else zipfile.ZIP_STORED, compresslevel=level or None) as f:
            if top: f.writestr(top, b"")
            for n in order or names:
                f.writestr(top + n.split("/", 1)[1], files[n])
                if junk: f.writestr("__MACOSX/" + top + "._" + n.rsplit("/", 1)[1], b"\0\5\x16\7" * 20)
            if junk: f.writestr(top + ".DS_Store", b"Bud1")
            for n, v in add: f.writestr(n, v)
            f.comment = comment
        open(f"{z}/{name}", "wb").write(bytes(out.b) if stream else out.getvalue())
    make("good_best.zip", 9); make("good_fast.zip", 1); make("good_stored.zip", 0); make("good_mac.zip", 6, junk=True, stream=True); make("good_flat.zip", 6, top=""); make("good_note.zip", 6, comment=b"PK\5\6 a note " * 40); make("good_order.zip", 6, order=names[::-1])
    big = os.urandom(70000) + bytes(200000) + bytes(random.Random(5).choices(b"abcdef", k=300000)) + os.urandom(66000) + b"ab" * 90000 # stored blocks inside deflate, long distances, runs
    make("good_big.zip", 6, add=[("Jungle One/big.bin", big)]); open(z + "/big.bin", "wb").write(big)
    plain = {"project.mt": files["Jungle One/project.mt"]}
    for l in listed:
        if not l[3].startswith("Assets/"): plain[l[3]] = files["Jungle One/" + l[3]]
    with zipfile.ZipFile(z + "/plain.zip", "w", zipfile.ZIP_DEFLATED) as f:
        for n, v in plain.items(): f.writestr("My Tune/" + n, v)
    good = open(z + "/good_best.zip", "rb").read(); rnd = random.Random(1)
    for name, n in (("../x", "up"), ("/abs", "abs"), ("a/../../x", "mid"), ("C:\\x", "drive"), ("a\x07", "bell"), ("x" * 300, "long")): make(f"bad_{n}.zip", add=[(name, b"x")])
    with zipfile.ZipFile(z + "/bad_none.zip", "w") as f: f.writestr("a.txt", "x")
    with zipfile.ZipFile(z + "/bad_lzma.zip", "w", zipfile.ZIP_LZMA) as f: f.writestr("project.mt", files["Jungle One/project.mt"])
    open(z + "/bad_empty.zip", "wb").write(b""); open(z + "/bad_cut.zip", "wb").write(good[:-30]); open(z + "/bad_text.zip", "wb").write(b"hello " * 5000)
    crypt = bytearray(good); at = crypt.find(b"PK\1\2"); at = crypt.find(b"PK\1\2", at + 1); crypt[at + 8] |= 1; open(z + "/bad_secret.zip", "wb").write(crypt)
    for i in range(160): # any byte of it: refused, or what comes out is right all the same (a date, say)
        b = bytearray(good); k = rnd.randrange(len(b) - 1500, len(b)) if i % 3 == 0 else rnd.randrange(len(b)); b[k] ^= 1 << rnd.randrange(8); open(f"{z}/any_{i:03}.zip", "wb").write(b)
    return subprocess.call([d + "/t", "zipin", z] + (["--all"] if "--all" in sys.argv else []))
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
    for f in ("ProjectJob", "ProjectZip", "AutoBackup", "FileOpsWorker", "FileRecovery"): add(f"{C}/interface/fileManager/{f}.cpp", own=True)
    for f in ("FileManager/instrumentFileValidation", "source/SubfolderList", "source/OneCallBuffer"): add(f"{C}/{f}.cpp")
    add(ROOT + "/platforms/imx/source/util_string.cpp")
    add(HERE + "/test_archive.cpp", own=True)
    if any([j.wait() for j in jobs]): sys.exit("does not compile")
    subprocess.check_call(["g++"] + san + objects + ["-lm", "-o", d + "/t"])
    bad = 0
    if len(sys.argv) < 2 or sys.argv[1] in ("zip", "--all"): bad += zips(d)
    if sys.argv[1:] != ["zip"]: bad += subprocess.call([d + "/t"] + sys.argv[1:])
    sys.exit(bad != 0)
