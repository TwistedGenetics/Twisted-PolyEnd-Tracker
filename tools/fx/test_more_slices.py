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
#include <set>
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
    bool readFails = false; size_t getFileSize(const char* p) { return files.count(p) ? files[p].size() : 0; }
    int32_t readFile(void* to, size_t n, int h) { if (readFails) return -1; auto& x = handles.at(h); auto& f = files[x.name]; n = std::min(n, f.size() - std::min(x.at, f.size())); if (n) memcpy(to, f.data() + x.at, n); x.at += n; return (int32_t)n; }
    int32_t writeFile(const void* from, size_t n, int h) { auto* b = (const uint8_t*)from; size_t k = 0; auto& f = files[handles.at(h).name]; for (; k < n; k += 4096) { if (!step()) return -1; const size_t e = std::min(n, k + 4096); if (written + long(e - k) > room) return (int32_t)k; f.insert(f.end(), b + k, b + e); written += int(e - k); } return (int32_t)n; }
    void closeFile(int h) { handles.erase(h); } bool remove(const char* p) { return step() && files.erase(p); }
    bool rename(const char* a, const char* b) { if (!step() || files.count(b)) return false; files[b] = files[a]; files.erase(a); return true; }
};
struct Manager { FileSystem* fs; Sequencer::strPattern second; FileSystem* getFileSystem() { return fs; } Sequencer::strPattern* getScratchPattern() { return &second; } }; extern Manager newFileManager;


constexpr int kSampleInstrumentsCount = 48; constexpr int PATCHED = 1;
const char cWorkspaceMoreSlicesFilePath[] = "Workspace/patterns/twistedSlices";
@@STRUCTS@@
struct Project { strProjectInstrument instrument[48]; }; extern Project mtProject;
struct Popups { std::string last; int shown = 0; std::string why; void show(int, const char* a, const char* b = nullptr, const char* = nullptr) { last = a; why = b ? b : ""; shown++; } }; extern Popups mtPopups;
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
static strInstrument fileOf(int i) { strInstrument f = mtProject.instrument[i]; stamp(i, f); if (f.sliceNumber > 48) f.sliceNumber = 48; if (f.sliceNumber && f.selectedSlice >= f.sliceNumber) f.selectedSlice = f.sliceNumber - 1; return f; }
static bool saveOne(int i, FileSystem& c) { if (!beforeSave(i) || !c.step()) return false; const strInstrument f = fileOf(i); disk[i].assign((uint8_t*)&f, (uint8_t*)(&f + 1)); saved(i); return true; }
static bool told(const char* who) { const bool t = mtPopups.shown > 0 && mtPopups.last.find(who) != std::string::npos; mtPopups.shown = 0; return t; }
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
            else if (what == 9 && want.count(i)) { const auto v = all(i); CHECK(exportBegins(i, "/Export/Break.pti")); exported(i, "/Export/Break.pti"); CHECK(card.files.count("Export/Break.slices") == (v.size() > 49)); auto f = fileOf(i); mtProject.instrument[20] = f; mtProject.instrument[20].sliceNumber = f.sliceNumber; imported(20, "Export/Break.pti"); CHECK(all(20) == v || v.size() <= 49); }
        }
        restart(); for (auto& [n, v] : want) CHECK(all(n) == v); CHECK(power || mtPopups.shown == 0); mtPopups.shown = 0;
    }
    { // older firmware
        FileSystem card; newFileManager.fs = &card; disk.clear(); restart(); fill(2, 64); CHECK(saveOne(2, card)); const auto v = all(2); strInstrument f; memcpy((void*)&f, disk[2].data(), sizeof f); CHECK(f.sliceNumber == 48 && f.selectedSlice < 48); for (int k = 0; k < 48; k++) CHECK(f.slices[k] == v[k + 1]);
        f.slices[7]++; memcpy(disk[2].data(), &f, sizeof f); restart(); CHECK(mtProject.instrument[2].sliceNumber == 48 && told("only 48") && mtPopups.why.find("elsewhere") != std::string::npos); f.slices[7]--; f.volume = 9; memcpy(disk[2].data(), &f, sizeof f); restart(); mtProject.instrument[2].selectedSlice = uint8_t(v[0]); CHECK(all(2) == v && !mtPopups.shown); }
    { // damage
        FileSystem card; newFileManager.fs = &card; disk.clear(); restart(); for (int i : { 1, 4 }) { fill(i, 60); CHECK(saveOne(i, card)); } const auto good = card.files[cWorkspaceMoreSlicesFilePath]; const auto a = all(1), b = all(4);
        for (size_t k = 0; k < good.size() * 8; k++) { auto& f = card.files[cWorkspaceMoreSlicesFilePath]; f = good; f[k / 8] ^= 1 << k % 8; restart(); for (int i : { 1, 4 }) CHECK(mtProject.instrument[i].sliceNumber == 48 || all(i) == (i == 1 ? a : b)); } for (size_t n = 0; n < good.size(); n++) { auto& f = card.files[cWorkspaceMoreSlicesFilePath]; f = good; f.resize(n); restart(); CHECK(mtProject.instrument[1].sliceNumber == 48); } }
    { // all 48 with 64: two entries each fit
        FileSystem card; newFileManager.fs = &card; disk.clear(); restart(); for (int r = 0; r < 3; r++) for (int i = 0; i < 48; i++) { fill(i, 64); CHECK(saveOne(i, card)); } std::vector<std::vector<int>> v; for (int i = 0; i < 48; i++) v.push_back(all(i)); restart(); for (int i = 0; i < 48; i++) CHECK(all(i) == v[i]); }
    // ---- never silent (review of 1 January 2027)
    { // a full card, and one that does not read: the instrument waits, what was there stays, memory keeps all of them, and it is told
        for (int why = 0; why < 2; why++) { FileSystem card; newFileManager.fs = &card; disk.clear(); restart(); for (int i : { 1, 4 }) { fill(i, 60); CHECK(saveOne(i, card)); } const auto a = all(1), b = all(4); const auto files = card.files; const auto pti = disk; mtPopups.shown = 0;
          fill(1, 64); const auto now = all(1); (why ? card.readFails : (card.room = 0, card.readFails)) = why; CHECK(!saveOne(1, card) && told("not saved") && card.files == files && disk == pti && all(1) == now); card.room = 1 << 30; card.readFails = false;
          if (rand() % 2) { CHECK(saveOne(1, card)); restart(); CHECK(all(1) == now && all(4) == b && !mtPopups.shown); } else { restart(); CHECK(all(1) == a && all(4) == b && !mtPopups.shown); } } }
    { // the companion is missing, damaged or unreadable when the project opens: 48 play, and each time it is said why
        FileSystem card; newFileManager.fs = &card; disk.clear(); restart(); for (int i : { 1, 4 }) { fill(i, 60); CHECK(saveOne(i, card)); } const auto good = card.files[cWorkspaceMoreSlicesFilePath]; const auto a = all(1); auto& f = card.files[cWorkspaceMoreSlicesFilePath];
        card.files.erase(cWorkspaceMoreSlicesFilePath); mtPopups.shown = 0; restart(); CHECK(told("Instrument 2") && mtPopups.why.find("missing") != std::string::npos);
        for (size_t k = 0; k < good.size() * 8; k++) { auto& g = card.files[cWorkspaceMoreSlicesFilePath]; g = good; g[k / 8] ^= 1 << k % 8; mtPopups.shown = 0; restart(); const bool whole = all(1) == a; CHECK(whole || (mtProject.instrument[1].sliceNumber == 48 && told("only 48"))); if (!whole) CHECK(mtPopups.why.find("damaged") != std::string::npos); }
        for (size_t n = 0; n < good.size(); n++) { card.files[cWorkspaceMoreSlicesFilePath] = good; card.files[cWorkspaceMoreSlicesFilePath].resize(n); mtPopups.shown = 0; restart(); CHECK(told("only 48") && mtPopups.why.find("damaged") != std::string::npos); }
        card.files[cWorkspaceMoreSlicesFilePath] = good; card.readFails = true; mtPopups.shown = 0; restart(); CHECK(told("only 48") && mtPopups.why.find("can't read") != std::string::npos); card.readFails = false;
        // it was told, and the project goes on: saving the instrument unchanged does not forget it, and the file is still good
        mtProject.instrument[1].volume = 3; CHECK(saveOne(1, card) && card.files[cWorkspaceMoreSlicesFilePath] == good); restart(); CHECK(all(1).size() == 61); (void)f; }
    { // damaged while the project is open: what memory has makes a new file, the damaged one is kept aside
        FileSystem card; newFileManager.fs = &card; disk.clear(); restart(); for (int i = 0; i < 48; i++) { fill(i, 64); CHECK(saveOne(i, card)); } std::vector<std::vector<int>> v; for (int i = 0; i < 48; i++) v.push_back(all(i)); card.files[cWorkspaceMoreSlicesFilePath][300] ^= 9; fill(7, 55); v[7] = all(7); CHECK(saveOne(7, card) && card.files.count("Workspace/patterns/twistedSlices.bad")); mtPopups.shown = 0; restart(); for (int i = 0; i < 48; i++) CHECK(all(i) == v[i]); CHECK(!mtPopups.shown); }
    { // another instrument in its place, also one with the same 48 and the same length; and the player takes the others away
        FileSystem card; newFileManager.fs = &card; disk.clear(); restart(); fill(3, 64); CHECK(saveOne(3, card)); mtProject.instrument[3].sliceNumber = 48; mtProject.instrument[3].selectedSlice = 1; mtPopups.shown = 0; CHECK(saveOne(3, card)); restart(); CHECK(all(3).size() == 49 && !mtPopups.shown);
        fill(3, 62); CHECK(saveOne(3, card)); auto other = mtProject.instrument[3]; for (int k = 0; k < 64; k++) sliceAt(other, k)++; other.sliceNumber = 64; for (int k = 62; k < 64; k++) sliceAt(other, k) = 65000 + k; mtProject.instrument[3] = other; const auto want = all(3); CHECK(saveOne(3, card)); restart(); CHECK(all(3) == want); fill(3, 20); CHECK(saveOne(3, card)); restart(); CHECK(all(3).size() == 21 && !mtPopups.shown); }
    { // an export over an earlier one of the same name, cut off at any step: either the whole earlier one or the whole new one; and a copy without its companion says so
        for (int was : { 20, 64 }) for (int now : { 20, 64 }) for (int cut = -1; cut < 8; cut++) { FileSystem card; newFileManager.fs = &card; disk.clear(); restart(); strInstrument pti; const auto put = [&](int i) { if (!exportBegins(i, "E/X.pti") || !card.step()) return false; pti = fileOf(i); exported(i, "E/X.pti"); return true; };
          fill(1, was); CHECK(put(1)); const auto a = all(1); fill(2, now); const auto b = all(2); card.left = cut; (void)put(2); card.left = -1; mtPopups.shown = 0; mtProject.instrument[9] = pti; imported(9, "E/X.pti"); const auto got = all(9); CHECK((got == a || got == b) && !mtPopups.shown); cuts += cut >= 0;
          if (got.size() == 65) { card.files.erase("E/X.slices"); mtProject.instrument[9] = pti; imported(9, "E/X.pti"); CHECK(all(9).size() == 49 && told("Instrument 10")); } }
        FileSystem card; newFileManager.fs = &card; fill(1, 64); card.room = 0; mtPopups.shown = 0; CHECK(!exportBegins(1, "E/X.pti") && told("not saved") && !exportBegins(1, "no name")); }
    { // a project saved over itself, cut off after any instrument: opened again, every one is whole, as before or as now
        for (int run = 0; run < 300; run++) { FileSystem card; newFileManager.fs = &card; disk.clear(); restart(); const char* path = "Projects/A/patterns/twistedSlices"; Model project; std::vector<std::vector<int>> last(10), next(10);
          const auto save = [&](int until) { if (!toProject(path, false)) return; for (int i = 0; i < 10; i++) { if (i == until) return; project[i] = disk[i]; } if (until != 10) (void)toProject(path, true); };
          for (int i = 0; i < 10; i++) { fill(i, rand() % 2 ? 49 + rand() % 16 : 1 + rand() % 48); CHECK(saveOne(i, card)); last[i] = all(i); } save(-1); CHECK(project == disk);
          for (int i = 0; i < 10; i++) { if (rand() % 2) { fill(i, rand() % 2 ? 49 + rand() % 16 : 1 + rand() % 48); CHECK(saveOne(i, card)); } next[i] = all(i); } const int until = run % 12 - 1; if (run % 3 == 2) card.left = rand() % 4; if (until == 11) continue; save(until); card.left = -1;
          disk = project; CHECK(fromProject(path)); mtPopups.shown = 0; restart(); for (int i = 0; i < 10; i++) CHECK(all(i) == last[i] || all(i) == next[i]); CHECK(!mtPopups.shown); cuts++; } }
    // ---- second review: saving a project when its companion can't be had; another instrument with the same 48 and the same length
    { long told_ = 0, back = 0; for (int run = 0; run < 400; run++) { FileSystem card; newFileManager.fs = &card; disk.clear(); restart(); const char* path = "Projects/A/patterns/twistedSlices"; std::vector<std::vector<int>> v(6); Model project;
          for (int i = 0; i < 6; i++) { fill(i, i < 3 ? 49 + rand() % 16 : 1 + rand() % 48); CHECK(saveOne(i, card)); v[i] = all(i); } const bool hadProject = rand() % 2; if (hadProject) { CHECK(toProject(path, false)); project = disk; CHECK(toProject(path, true)); } const auto before = card.files;
          const int how = rand() % 3; auto& f = card.files[cWorkspaceMoreSlicesFilePath]; const auto good = f; if (how == 0) card.files.erase(cWorkspaceMoreSlicesFilePath); else if (how == 1) f[12 + rand() % (f.size() - 12)] ^= 1 << rand() % 8; else card.readFails = true;
          const bool open = rand() % 2; if (!open) restart(); mtPopups.shown = 0;
          if (open) { if (how == 2) { CHECK(toProject(path, false) != hadProject); card.readFails = false; } CHECK(toProject(path, false)); disk.size(); CHECK(toProject(path, true)); } // memory has them all
          else if (how == 2) { for (int k = 0; k < 3; k++) { CHECK(!toProject(path, false) && told("ot saved")); auto now = card.files; CHECK(now == before); } card.readFails = false; CHECK(toProject(path, false) && toProject(path, true)); for (int i = 0; i < 6; i++) CHECK(all(i) == v[i]); back++; } // never without them, and whole again when the card reads
          else if (hadProject) { CHECK(toProject(path, false) && toProject(path, true) && !mtPopups.shown); for (int i = 0; i < 6; i++) CHECK(all(i) == v[i]); back++; } // the project's own file still has them
          else { CHECK(!toProject(path, false) && told("Not saved: instrument 1") && !card.files.count(path)); int asks = 1; while (!toProject(path, false)) { asks++; CHECK(asks <= 3); } CHECK(asks == 3); CHECK(toProject(path, true)); told_ += asks; continue; }
          CHECK(fromProject(path)); mtPopups.shown = 0; restart(); for (int i = 0; i < 6; i++) CHECK(all(i) == v[i]); CHECK(!mtPopups.shown); } CHECK(told_ > 50 && back > 50); }
    { // the same first 48, the same length, other slices behind them: with 64, 48 or 20 of them, cut off at every step; also as a project and as an export
        for (int cut = -1; cut < 4; cut++) for (int count : { 48, 52, 64 }) { FileSystem card; newFileManager.fs = &card; disk.clear(); restart(); fill(3, 64); CHECK(saveOne(3, card)); const auto a = all(3); strInstrument ptiA = fileOf(3); CHECK(exportBegins(3, "E/X.pti")); exported(3, "E/X.pti");
          auto& in = mtProject.instrument[3]; for (int k = 48; k < 64; k++) sliceAt(in, k) = uint16_t(65500 + k - 48); in.sliceNumber = uint8_t(count); in.selectedSlice = 1; const auto b = all(3); card.left = cut; (void)saveOne(3, card); card.left = -1; mtPopups.shown = 0; restart(); auto got = all(3); got[0] = a[0]; auto bb = b; bb[0] = a[0]; CHECK((got == a || got == bb) && !mtPopups.shown); cuts++;
          in = ptiA; imported(3, "E/X.pti"); CHECK(all(3) == a); strInstrument plain = ptiA; plain.name[0] = plain.name[1] = plain.name[2] = 0; in = plain; imported(3, "E/X.pti"); CHECK(all(3).size() == 49 && !mtPopups.shown); strInstrument wrong = ptiA; wrong.name[0] ^= 1; in = wrong; imported(3, "E/X.pti"); CHECK(all(3).size() == 49 && told("only 48")); } }
    { // a project whose saving is cut off twice and three times in a row, and saved over at last
        for (int run = 0; run < 300; run++) { FileSystem card; newFileManager.fs = &card; disk.clear(); restart(); const char* path = "P/twistedSlices"; Model project; std::vector<std::set<std::vector<int>>> may(6); for (int i = 0; i < 6; i++) { fill(i, 49 + rand() % 16); CHECK(saveOne(i, card)); may[i] = { all(i) }; } CHECK(toProject(path, false)); project = disk; CHECK(toProject(path, true));
          for (int t = 0; t < 3; t++) { for (int i = 0; i < 6; i++) if (rand() % 2) { fill(i, 49 + rand() % 16); CHECK(saveOne(i, card)); may[i].insert(all(i)); } const int until = rand() % 7; CHECK(toProject(path, false)); for (int i = 0; i < until; i++) project[i] = disk[i]; }
          const Model now = disk; disk = project; const auto ws = card.files[cWorkspaceMoreSlicesFilePath]; CHECK(fromProject(path)); mtPopups.shown = 0; restart(); for (int i = 0; i < 6; i++) CHECK(may[i].count(all(i))); CHECK(!mtPopups.shown); cuts += 3;
          disk = now; card.files[cWorkspaceMoreSlicesFilePath] = ws; restart(); CHECK(toProject(path, false) && toProject(path, true) && card.files[path].size() == 12 + 6 * 40); } }
    printf("more slices: 400 histories, %ld power cuts, copies, exports, older firmware, every damaged bit: passed\n", cuts);
}
"""
with tempfile.TemporaryDirectory() as d:
    s = open(ROOT + "/core/source/mtStructs.h").read(); i = s.index("constexpr uint8_t kFileSlices"); j = s.index("struct strInstrument\n"); k = s.index("inline uint16_t& sliceAt(strInstrument& in, int i)"); more = s[s.index("// Twisted (TG-013): an instrument of the open project"):s.index("\n", k) + 1]
    structs = s[i:s.index("#endif", i) + 6] + "\nstruct strInstrument { uint8_t isActive; char name[4]; struct { uint32_t length; } sample; uint16_t slices[kFileSlices]; uint8_t sliceNumber, selectedSlice, volume; };\n" + more
    for name, text in { "mtStructs.h": STUB.replace("@@STRUCTS@@", structs), "core/interfacePopups.h": "", "fileManager.h": "", "fileManagerDefs.h": "", "cr_section_macros.h": "#define __NOINIT(x)\n", "fileManager/FileRecovery.h": "" }.items():
        os.makedirs(os.path.dirname(os.path.join(d, name)), exist_ok=True); open(os.path.join(d, name), "w").write(text)
    for name in ("MoreSlices.cpp", "MoreSlices.h", "MoreSlicesCheck.h"): open(os.path.join(d, name), "w").write(open(ROOT + "/core/FileManager/" + name).read())
    open(d + "/t.cpp", "w").write(TEST)
    subprocess.check_call(["g++", "-std=gnu++20", "-O1", "-g", "-w", "-DPLATFORM_IMX", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-I" + d, d + "/t.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
