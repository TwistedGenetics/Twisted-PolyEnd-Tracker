#!/usr/bin/env python3
"""Twisted (TG-086, 087): PatternStore.cpp (snapshots, clips) on a card that is switched off after any step, is full or damaged."""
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
#define TW_PATTERN_TOOLS 1
#define PATCH_SIZE 256
constexpr int kAllTracks = 16, kSampleInstrumentsCount = 48;
struct Sequencer { static constexpr int MAXSTEP = 127; struct strPattern { uint8_t b[0x4030]; }; };
namespace PatternTools { using Pattern = Sequencer::strPattern; struct Area { uint8_t firstTrack, lastTrack, firstStep, lastStep; }; }
const char cWorkspacePath[] = "Workspace", cWorkspaceSamplesFilesFormat[] = "Workspace/samples/instr%02d.wav";
struct SynthPartSettings { float gainDb; int32_t v[2]; float p; char patchName[32]; float r, d; uint8_t m[6]; }; inline void keepStreaming() {}
struct FileSystem
{
    enum FileOpenMode { kRead, kWriteCreateNew }; using Bytes = std::vector<uint8_t>; struct Handle { std::string name; size_t at; };
    std::map<std::string, Bytes> files; std::map<int, Handle> handles; int next = 1, left = -1, written = 0; long room = 1 << 30;
    bool step() { if (left == 0) return false; if (left > 0) left--; return true; } // false: the power is gone
    bool exists(const char* p) { return files.count(p); }
    std::tuple<bool, int> openFile(const char* p, FileOpenMode m = kRead) { if (m == kRead) { if (!files.count(p)) return { false, 0 }; } else { if (!step()) return { false, 0 }; files[p] = {}; } handles[next] = { p, 0 }; return { true, next++ }; }
    int32_t readFile(void* to, size_t n, int h) { auto& x = handles.at(h); auto& f = files[x.name]; n = std::min(n, f.size() - std::min(x.at, f.size())); if (n) memcpy(to, f.data() + x.at, n); x.at += n; return (int32_t)n; }
    int32_t writeFile(const void* from, size_t n, int h) { auto* b = (const uint8_t*)from; size_t k = 0; auto& f = files[handles.at(h).name]; for (; k < n; k += 4096) { if (!step()) return -1; const size_t e = std::min(n, k + 4096); if (written + long(e - k) > room) return (int32_t)k; f.insert(f.end(), b + k, b + e); written += int(e - k); } return (int32_t)n; }
    bool seekFile(size_t at, int h) { handles.at(h).at = at; return true; } long getFileSize(int h) { return (long)files[handles.at(h).name].size(); } long getFileSize(const char* p) { return (long)files[p].size(); }
    void closeFile(int h) { handles.erase(h); } bool remove(const char* p) { return step() && files.erase(p); }
    bool rename(const char* a, const char* b) { if (!step() || files.count(b)) return false; files[b] = files[a]; files.erase(a); return true; }
};
struct Manager { FileSystem* fs; Sequencer::strPattern second; FileSystem* getFileSystem() { return fs; } Sequencer::strPattern* getSecondScratchPattern() { return &second; } }; extern Manager newFileManager;
namespace SdPaths { inline void ensureDir(FileSystem*, const char*) {} }
"""
TEST = r"""
#include "PatternStore.cpp"
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
Manager newFileManager;
bool BreakLabMemory::copyFile(const char* from, const char* to) { auto& f = newFileManager.fs->files; if (!f.count(from)) { f.erase(to); return true; } newFileManager.fs->written++; f[to] = f[from]; return true; }
using namespace PatternStore; using PatternTools::Pattern; using PatternTools::Area;
static Pattern any(int n) { Pattern p; for (size_t i = 0; i < sizeof(p); i++) p.b[i] = uint8_t(i * 7 + (i >> 8) * n + n); return p; }
static Area area(int n) { return { uint8_t(n % 8), uint8_t(8 + n % 8), uint8_t(n % 64), uint8_t(64 + n % 64) }; }
static bool is(Shelf s, int slot, int n) { Pattern p; Area a; const Pattern w = any(n); const Area b = area(n); return get(s, slot, p, a) && !memcmp(&p, &w, sizeof(p)) && !memcmp(&a, &b, sizeof(a)); }
int main()
{
    int cuts = 0;
    for (Shelf s : { Shelf::snapshots, Shelf::clips }) for (int first = 0; first < 2; first++) for (int cut = 0; cut < 12; cut++)
    {
        FileSystem card; newFileManager.fs = &card; open(s); CHECK(firstEmpty(s) == 0 && !has(s, -1) && !has(s, 8) && !put(s, 8, any(1), area(1)));
        if (first) CHECK(put(s, 3, any(1), area(1)));
        card.left = cut; const bool done = put(s, 3, any(2), area(2)); const bool gone = card.left == 0; cuts += !done; card.left = -1; CHECK(done || gone);
        open(s); if (first) CHECK(is(s, 3, 1) || is(s, 3, 2)); else CHECK(has(s, 3) == is(s, 3, 2)); if (done) CHECK(is(s, 3, 2));
        CHECK(put(s, 3, any(5), area(5))); open(s); CHECK(is(s, 3, 5) && handles_empty(card)); CHECK(put(s, 0, any(6), area(6)) && firstEmpty(s) == 1 && is(s, 3, 5));
    }
    { FileSystem card; newFileManager.fs = &card; open(Shelf::clips); CHECK(put(Shelf::clips, 0, any(1), area(1))); card.room = card.written + 5000; CHECK(!put(Shelf::clips, 0, any(2), area(2)) && is(Shelf::clips, 0, 1)); CHECK(!put(Shelf::clips, 1, any(2), area(2)) && !has(Shelf::clips, 1)); CHECK(card.files.size() == 1); }
    { FileSystem card; newFileManager.fs = &card; open(Shelf::clips); CHECK(put(Shelf::clips, 0, any(1), area(1))); auto& f = card.files["Pattern Clips/Clip 1.twp"]; const auto good = f; int refused = 0, tried = 0; Pattern p; Area a;
      for (size_t i = 0; i < good.size(); i += i < 40 ? 1 : 37) { f = good; f[i] ^= uint8_t(1 + i % 255); tried++; refused += !get(Shelf::clips, 0, p, a) || i >= 5 && i < 8 && false; } CHECK(refused == tried); f = good; f.resize(9000); CHECK(!get(Shelf::clips, 0, p, a)); f.clear(); CHECK(!get(Shelf::clips, 0, p, a)); f = good; CHECK(is(Shelf::clips, 0, 1)); }
    { FileSystem card; newFileManager.fs = &card; open(Shelf::snapshots); for (int i = 0; i < 8; i++) CHECK(put(Shelf::snapshots, i, any(i), area(i))); CHECK(firstEmpty(Shelf::snapshots) == -1);
      copySnapshots("Workspace", "Projects/A"); CHECK(card.files.size() == 16); card.written = 0; copySnapshots("Workspace", "Projects/A"); CHECK(card.written == 0); CHECK(put(Shelf::snapshots, 2, any(9), area(9))); card.written = 0; copySnapshots("Workspace", "Projects/A"); CHECK(card.written == 1 && card.files["Projects/A/patterns/snapshot_3"] == card.files["Workspace/patterns/snapshot_3"]);
      card.files["Workspace/patterns/snapshot_5.new"] = card.files["Workspace/patterns/snapshot_5"]; card.files.erase("Workspace/patterns/snapshot_5"); copySnapshots("Workspace", "Projects/B"); CHECK(card.files.count("Projects/B/patterns/snapshot_5") && !card.files.count("Projects/B/patterns/snapshot_5.new"));
      for (auto i = card.files.begin(); i != card.files.end();) i = i->first.rfind("Workspace/", 0) == 0 ? card.files.erase(i) : std::next(i);
      copySnapshots("Workspace", "Projects/A"); CHECK(!card.files.count("Projects/A/patterns/snapshot_1")); }
    const auto froze = [](int n) { Frozen f; f.mark = 0x12345678u + n; f.length = 1000 + n; f.instrument = uint8_t(n % 48); f.track = 3; f.step = 5; f.synths = 2; f.part[1].gainDb = float(n); return f; };
    const auto isF = [&](int slot, int n) { Frozen f; const Frozen w = froze(n); Pattern p; Area a; Frozen g; return frozenAt(slot, f) && !memcmp(&f, &w, sizeof(f)) && get(Shelf::frozen, slot, p, a, &g) && !memcmp(&g, &w, sizeof(g)) && is(Shelf::frozen, slot, n); };
    { FileSystem card; newFileManager.fs = &card; open(Shelf::frozen); for (int i = 0; i < 48; i++) { Frozen f = froze(i); CHECK(!has(Shelf::frozen, i) && !frozenAt(i, f) && put(Shelf::frozen, i, any(i), area(i), &f)); } open(Shelf::frozen); for (int i = 0; i < 48; i++) CHECK(isF(i, i)); CHECK(!put(Shelf::frozen, 48, any(1), area(1)));
      char n[48]; const auto file = [&](int slot, int part) { frozenPatch(n, slot, part); return std::string("Workspace/") + n + ".patch"; }; for (int i : { 0, 7, 47 }) for (int p = 0; p < 3; p += 2) card.files[file(i, p)] = { uint8_t(i), uint8_t(p), 9 }; frozenSounds(n, 7); card.files[std::string("Workspace/") + n] = { 1, 2, 3 }; card.files[std::string("Workspace/") + n + ".bak"] = { 1, 2, 3 };
      copySnapshots("Workspace", "Projects/F"); int all = 0; for (auto& [k, v] : card.files) if (k.rfind("Workspace/", 0) == 0) { all++; CHECK(card.files["Projects/F" + k.substr(9)] == v); } CHECK(all == 48 + 6 + 2); card.written = 0; copySnapshots("Workspace", "Projects/F"); CHECK(card.written == 0);
      card.files[file(7, 0)][2] = 8; card.files.erase(file(47, 2)); copySnapshots("Workspace", "Projects/F"); CHECK(card.written == 1 && card.files["Projects/F/patterns/frozen_8_1.patch"][2] == 8 && !card.files.count("Projects/F/patterns/frozen_48_3.patch")); // the same size, other bytes
      for (int cut = 0; cut < 12; cut++) { Frozen f = froze(70), g = froze(9); card.left = cut; (void)put(Shelf::frozen, 9, any(70), area(70), &f); card.left = -1; open(Shelf::frozen); CHECK(isF(9, 9) || isF(9, 70)); if (isF(9, 70)) CHECK(put(Shelf::frozen, 9, any(9), area(9), &g)); cuts++; }
      auto& f = card.files["Workspace/patterns/frozen_5"]; const auto good = f; for (size_t i = f.size() - sizeof(Frozen); i < f.size(); i++) { f = good; f[i] ^= 4; Pattern p; Area a; Frozen g; CHECK(!get(Shelf::frozen, 4, p, a, &g)); } f = good; }
    // A sample is known by its sound: not by its length, its name or what else is in its file
    { FileSystem card; newFileManager.fs = &card; static uint8_t io[4096]; const auto wav = [](int n, int seed, bool more) { std::vector<uint8_t> b(12); memcpy(&b[0], "RIFF", 4); memcpy(&b[8], "WAVE", 4); const auto chunk = [&](const char* id, uint32_t size) { const size_t at = b.size(); b.resize(at + 8); memcpy(&b[at], id, 4); memcpy(&b[at + 4], &size, 4); }; if (more) { chunk("LIST", 7); b.resize(b.size() + 8, 0x61); } chunk("fmt ", 16); b.resize(b.size() + 16, 1); chunk("data", uint32_t(n)); for (int i = 0; i < n; i++) b.push_back(uint8_t(i * 31 + (i >> 7) * seed)); if (more) { chunk("smpl", 4); b.resize(b.size() + 4, 3); } return b; };
      const auto mark = [&](const std::vector<uint8_t>& b) { card.files["Workspace/samples/instr03.wav"] = b; return soundMark(2, io, sizeof(io)); }; const uint32_t a = mark(wav(30000, 1, false)); CHECK(a != 0 && a == mark(wav(30000, 1, true))); CHECK(a != mark(wav(30000, 2, false)) && a != mark(wav(30002, 1, false)));
      for (int i : { 0, 1, 4095, 4096, 29998, 29999 }) { auto b = wav(30000, 1, false); b[44 + i] ^= 1; CHECK(mark(b) != a && mark(b) != 0); } for (int n : { 0, 3, 11, 12, 20, 43, 44 }) { auto b = wav(30000, 1, false); b.resize(n); CHECK(mark(b) == 0); } CHECK(soundMark(3, io, sizeof(io)) == 0 && handles_empty(card)); }
    printf("pattern store: all passed, %d power cuts\n", cuts);
}
"""
TEST = TEST.replace("static Pattern any(", "static bool handles_empty(const FileSystem& c) { return c.handles.empty(); }\nstatic Pattern any(", 1).replace(" || i >= 5 && i < 8 && false", "")
with tempfile.TemporaryDirectory() as d:
    open(d + "/PatternTools.h", "w").write(STUB); open(d + "/t.cpp", "w").write(TEST); os.mkdir(d + "/breakLab")
    open(d + "/breakLab/breakLabMemory.h", "w").write("#pragma once\nstruct BreakLabMemory { static bool copyFile(const char*, const char*); };\n")
    for n in ("KeepStreaming.h", "SdPaths.h", "fileManager.h", "fileManagerDefs.h"):
        open(os.path.join(d, n), "w").write('#include "PatternTools.h"\n')
    for n in ("PatternStore.h", "PatternStore.cpp"):
        open(os.path.join(d, n), "w").write(open(os.path.join(ROOT, "core/FileManager", n)).read())
    subprocess.check_call(["g++", "-std=gnu++20", "-O1", "-g", "-Wall", "-Wextra", "-fno-access-control", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-I" + d, d + "/t.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
