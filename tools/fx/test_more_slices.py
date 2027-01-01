#!/usr/bin/env python3
"""Twisted (TG-013): MoreSlices.cpp, the slices 49 to 64 of a project on the card: every copy, power cuts between the two files,
older firmware that changes the first 48, damage, exports."""
import os, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
STUB = r"""
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <map>
#include <string>
#include <tuple>
#include <vector>
#include <algorithm>
constexpr int kMaxFilePathLen = 255;
#define PATCH_SIZE 256
constexpr int kAllTracks = 16;
struct alignas(4) Word {}; struct Sequencer { static constexpr int MAXSTEP = 127; struct strPattern { alignas(4) uint8_t b[0x4030]; }; };
namespace PatternTools { using Pattern = Sequencer::strPattern; struct Area { uint8_t firstTrack, lastTrack, firstStep, lastStep; }; }
const char cWorkspacePath[] = "Workspace";
struct FileSystem
{
    enum FileOpenMode { kRead, kWriteCreateNew }; using Bytes = std::vector<uint8_t>; struct Handle { std::string name; size_t at; };
    std::map<std::string, Bytes> files; std::map<int, Handle> handles; int next = 1, left = -1, written = 0; long room = 1 << 30;
    bool step() { if (left == 0) return false; if (left > 0) left--; return true; } // false: the power is gone
    bool exists(const char* p) { return files.count(p); }
    std::tuple<bool, int> openFile(const char* p, FileOpenMode m = kRead) { if (m == kRead) { if (!files.count(p)) return { false, 0 }; } else { if (!step()) return { false, 0 }; files[p] = {}; } handles[next] = { p, 0 }; return { true, next++ }; }
    int32_t readFile(void* to, size_t n, int h) { auto& x = handles.at(h); auto& f = files[x.name]; n = std::min(n, f.size() - std::min(x.at, f.size())); if (n) memcpy(to, f.data() + x.at, n); x.at += n; return (int32_t)n; }
    int32_t writeFile(const void* from, size_t n, int h) { auto* b = (const uint8_t*)from; size_t k = 0; auto& f = files[handles.at(h).name]; for (; k < n; k += 4096) { if (!step()) return -1; const size_t e = std::min(n, k + 4096); if (written + long(e - k) > room) return (int32_t)k; f.insert(f.end(), b + k, b + e); written += int(e - k); } return (int32_t)n; }
    void closeFile(int h) { handles.erase(h); } bool remove(const char* p) { return step() && files.erase(p); }
    bool rename(const char* a, const char* b) { if (!step() || files.count(b)) return false; files[b] = files[a]; files.erase(a); return true; }
};
struct Manager { FileSystem* fs; Sequencer::strPattern second; FileSystem* getFileSystem() { return fs; } Sequencer::strPattern* getScratchPattern() { return &second; } }; extern Manager newFileManager;


constexpr int kSampleInstrumentsCount = 48; constexpr int PATCHED = 1;
const char cWorkspaceMoreSlicesFilePath[] = "Workspace/patterns/twistedSlices";
@@STRUCTS@@
struct Project { strProjectInstrument instrument[48]; }; extern Project mtProject;
struct Popups { std::string last; int shown = 0; void show(int, const char* a, const char* = nullptr) { last = a; shown++; } }; extern Popups mtPopups;
namespace FileRecovery { inline bool replaceFile(FileSystem* fs, const char* p, const void* d, size_t n) { if (!fs->step() || long(n) > fs->room) return false; fs->files[p].assign((const uint8_t*)d, (const uint8_t*)d + n); return true; } } // its own test: test_file_powercut
"""
TEST = r"""
#include "MoreSlices.cpp"
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
Manager newFileManager; Project mtProject; Popups mtPopups; using namespace MoreSlices;
using Model = std::map<int, std::vector<uint8_t>>; // the instrument files: 48 slices, as writeInstrumentToFileStruct() writes them
static Model disk;
static strInstrument fileOf(int i) { strInstrument f = mtProject.instrument[i]; f.sliceNumber = std::min<int>(f.sliceNumber, 48); if (f.sliceNumber && f.selectedSlice >= f.sliceNumber) f.selectedSlice = f.sliceNumber - 1; return f; }
static bool saveOne(int i, FileSystem& c) { beforeSave(i); if (!c.step()) return false; const strInstrument f = fileOf(i); disk[i].assign((uint8_t*)&f, (uint8_t*)(&f + 1)); saved(i); return true; }
static void restart() { for (int i = 0; i < 48; i++) { memset((void*)&mtProject.instrument[i], 0xA5, sizeof(strProjectInstrument)); mtProject.instrument[i].isActive = 0; mtProject.instrument[i].sliceNumber = 0; if (disk.count(i)) { memcpy((void*)static_cast<strInstrument*>(&mtProject.instrument[i]), disk[i].data(), sizeof(strInstrument)); } } opened(); }
static std::vector<int> all(int i) { std::vector<int> v{ mtProject.instrument[i].selectedSlice }; for (int k = 0; k < mtProject.instrument[i].sliceNumber; k++) v.push_back(sliceAt(mtProject.instrument[i], k)); return v; }
static void fill(int i, int n) { auto& in = mtProject.instrument[i]; in.isActive = 1; in.sample.length = 50000 + i; in.sliceNumber = uint8_t(n); in.selectedSlice = uint8_t(n ? rand() % n : 0); int at = 0; for (int k = 0; k < 64; k++) { at += 1 + rand() % 900; if (k < n) sliceAt(in, k) = uint16_t(at); else if (k < 48) in.slices[k] = uint16_t(rand()); } }
int main()
{
    srand(3); long cuts = 0;
    for (int run = 0; run < 400; run++)
    {
        FileSystem card; newFileManager.fs = &card; disk.clear(); mtPopups.shown = 0; restart(); std::map<int, std::vector<int>> want; const bool power = run % 2;
        for (int step = 0; step < 30; step++)
        {
            const int i = rand() % 6, what = rand() % 10;
            if (what < 6) { const auto before = want.count(i) ? want[i] : std::vector<int>{}; fill(i, rand() % 3 ? 49 + rand() % 16 : rand() % 49); const auto after = all(i); const bool cut = power && rand() % 4 == 0; if (cut) card.left = rand() % 3; const bool whole = saveOne(i, card); card.left = -1; if (whole) want[i] = after; else { cuts++; restart(); if (want.count(i)) { const auto got = all(i); CHECK(got == before || (got == after && std::equal(before.begin() + 1, before.begin() + std::min<size_t>(49, before.size()), after.begin() + 1))); want[i] = got; } } }
            else if (what == 6 && want.count(i)) { const int j = 6 + rand() % 3; mtProject.instrument[j] = mtProject.instrument[i]; CHECK(all(j) == all(i)); CHECK(saveOne(j, card)); want[j] = all(j); }
            else if (what == 7) { restart(); for (auto& [n, v] : want) CHECK(all(n) == v); }
            else if (what == 8 && want.count(i)) { memset((void*)&mtProject.instrument[i], 0, sizeof(strInstrument)); memcpy((void*)static_cast<strInstrument*>(&mtProject.instrument[i]), disk[i].data(), sizeof(strInstrument)); reloaded(i); CHECK(all(i) == want[i]); }
            else if (what == 9 && want.count(i)) { const auto v = all(i); CHECK(exported(i, "/Export/Break.pti") && card.files.count("Export/Break.slices") == (v.size() > 49)); auto f = fileOf(i); mtProject.instrument[20] = f; mtProject.instrument[20].sliceNumber = f.sliceNumber; imported(20, "Export/Break.pti"); CHECK(all(20) == v || v.size() <= 49); }
        }
        restart(); for (auto& [n, v] : want) CHECK(all(n) == v); CHECK(power || mtPopups.shown == 0); mtPopups.shown = 0;
    }
    { // older firmware
        FileSystem card; newFileManager.fs = &card; disk.clear(); restart(); fill(2, 64); CHECK(saveOne(2, card)); const auto v = all(2); strInstrument f; memcpy((void*)&f, disk[2].data(), sizeof f); CHECK(f.sliceNumber == 48 && f.selectedSlice < 48); for (int k = 0; k < 48; k++) CHECK(f.slices[k] == v[k + 1]);
        f.slices[7]++; memcpy(disk[2].data(), &f, sizeof f); restart(); CHECK(mtProject.instrument[2].sliceNumber == 48 && mtPopups.shown == 1); f.slices[7]--; f.volume = 9; memcpy(disk[2].data(), &f, sizeof f); restart(); mtProject.instrument[2].selectedSlice = uint8_t(v[0]); CHECK(all(2) == v && mtPopups.shown == 1); }
    { // damage
        FileSystem card; newFileManager.fs = &card; disk.clear(); restart(); for (int i : { 1, 4 }) { fill(i, 60); CHECK(saveOne(i, card)); } const auto good = card.files[cWorkspaceMoreSlicesFilePath]; const auto a = all(1), b = all(4);
        for (size_t k = 0; k < good.size() * 8; k++) { auto& f = card.files[cWorkspaceMoreSlicesFilePath]; f = good; f[k / 8] ^= 1 << k % 8; restart(); for (int i : { 1, 4 }) CHECK(mtProject.instrument[i].sliceNumber == 48 || all(i) == (i == 1 ? a : b)); } for (size_t n = 0; n < good.size(); n++) { auto& f = card.files[cWorkspaceMoreSlicesFilePath]; f = good; f.resize(n); restart(); CHECK(mtProject.instrument[1].sliceNumber == 48); } }
    { // all 48 with 64: two entries each fit
        FileSystem card; newFileManager.fs = &card; disk.clear(); restart(); for (int r = 0; r < 3; r++) for (int i = 0; i < 48; i++) { fill(i, 64); CHECK(saveOne(i, card)); } std::vector<std::vector<int>> v; for (int i = 0; i < 48; i++) v.push_back(all(i)); restart(); for (int i = 0; i < 48; i++) CHECK(all(i) == v[i]); }
    printf("more slices: 400 histories, %ld power cuts, copies, exports, older firmware, every damaged bit: passed\n", cuts);
}
"""
with tempfile.TemporaryDirectory() as d:
    s = open(ROOT + "/core/source/mtStructs.h").read(); i = s.index("constexpr uint8_t kFileSlices"); j = s.index("struct strInstrument\n"); k = s.index("inline uint16_t& sliceAt(strInstrument& in, int i)"); more = s[s.index("// Twisted (TG-013): an instrument of the open project"):s.index("\n", k) + 1]
    structs = s[i:s.index("#endif", i) + 6] + "\nstruct strInstrument { uint8_t isActive; struct { uint32_t length; } sample; uint16_t slices[kFileSlices]; uint8_t sliceNumber, selectedSlice, volume; };\n" + more
    for name, text in { "mtStructs.h": STUB.replace("@@STRUCTS@@", structs), "core/interfacePopups.h": "", "fileManager.h": "", "fileManagerDefs.h": "", "cr_section_macros.h": "#define __NOINIT(x)\n", "fileManager/FileRecovery.h": "" }.items():
        os.makedirs(os.path.dirname(os.path.join(d, name)), exist_ok=True); open(os.path.join(d, name), "w").write(text)
    for name in ("MoreSlices.cpp", "MoreSlices.h"): open(os.path.join(d, name), "w").write(open(ROOT + "/core/FileManager/" + name).read())
    open(d + "/t.cpp", "w").write(TEST)
    subprocess.check_call(["g++", "-std=gnu++20", "-O1", "-g", "-w", "-DPLATFORM_IMX", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-I" + d, d + "/t.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
