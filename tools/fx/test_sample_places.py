#!/usr/bin/env python3
"""Twisted (TG-001, 002): SamplePlaces.cpp against a plain list, on a card that is switched off after any step, is full or
holds a file made by hand; and the explorer's browseTo() and folderOfRow()."""
import os, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
PLATFORM = r"""
#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <tuple>
#include <algorithm>
struct FileSystem
{
    enum class FileOpenMode { kRead, kWriteCreateNew }; struct Handle { std::string name; size_t at; };
    std::map<std::string, std::string> files; std::map<int, Handle> handles; int next = 1, left = -1, writes = 0; long room = 1 << 30;
    bool step() { if (left == 0) return false; if (left > 0) left--; return true; }
    bool exists(const char* p) { return files.count(p); }
    std::tuple<bool, int> openFile(const char* p, FileOpenMode m = FileOpenMode::kRead) { if (m == FileOpenMode::kRead) { if (!files.count(p)) return { false, 0 }; } else { if (!step()) return { false, 0 }; writes++; files[p] = ""; } handles[next] = { p, 0 }; return { true, next++ }; }
    int32_t readFile(void* to, size_t n, int h) { auto& x = handles.at(h); auto& f = files[x.name]; n = std::min(n, f.size() - std::min(x.at, f.size())); if (n) memcpy(to, f.data() + x.at, n); x.at += n; return (int32_t)n; }
    int32_t writeFile(const void* from, size_t n, int h) { if (!step()) return -1; auto& f = files[handles.at(h).name]; if (long(f.size() + n) > room) return 0; f.append((const char*)from, n); return (int32_t)n; }
    void closeFile(int h) { handles.erase(h); } bool remove(const char* p) { return step() && files.erase(p); }
    bool rename(const char* a, const char* b) { if (!step() || files.count(b)) return false; files[b] = files[a]; files.erase(a); return true; }
};
"""
TEST = r"""
#include "SamplePlaces.cpp"
#include <vector>
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
using namespace SamplePlaces;
static uint32_t seed = 7; static int rnd(int n) { seed = seed * 1664525u + 1013904223u; return int((seed >> 8) % unsigned(n)); }
struct Plain { bool on = false; std::vector<std::pair<std::string, int>> f, r; bool operator==(const Plain&) const = default; };
static Plain read(FileSystem& c) { Plain p; p.on = autoPreview(&c); static Row rows[kRows]; const int n = list(&c, rows); CHECK(n <= kRows); for (int i = 0; i < n; i++) { char path[kPath]; uint16_t o; bool fav; CHECK(get(&c, i, path, o, fav) && fav == rows[i].favourite); const std::string s = path, name = s.substr(s.rfind('/') + !fav); CHECK(o || std::string(rows[i].name) == name.substr(0, 46)); (fav ? p.f : p.r).push_back({ s, o }); CHECK(!fav || p.r.empty()); } char path[kPath]; uint16_t o; bool fav; CHECK(!get(&c, n, path, o, fav) && !get(&c, -1, path, o, fav)); CHECK(c.handles.empty()); return p; }
static std::string any() { std::string s; for (int k = 1 + rnd(3); k--;) { s += "/"; for (int i = 1 + rnd(rnd(20) ? 12 : 70); i--;) s += "abc d(1)"[rnd(8)]; } return s; }
// ---- the explorer
constexpr int PREVIOUS_POSITION_LIFO = 20; enum { fmIdle, fmSavingProjectToWorkspace, fmNoOperation, fmSaveWorkspaceProject, fmBusy };
bool parseFolderName(FileSystem*, const char* path, const char* input, char* name, uint16_t* offset) { CHECK(path <= name); const char* p = strstr(input, " (500-"); *offset = p ? 499 : 0; strcpy(name, input); if (p) name[p - input] = 0; return p; }
struct cFileManager { FileSystem* fileSystem = nullptr; int status = fmIdle, currentOperation = fmNoOperation, browsed = 0; char explorerCurrentPath[255] = "/"; uint8_t explorerDirLevel = 0, explorerCurrentPosition = 0; uint16_t explorerPositionTable[PREVIOUS_POSITION_LIFO], explorerCurrentOffset = 0, explorerListLength = 0; bool enteredSplitGroup = false; char* explorerList[8] = {};
    void stopAutosave() {} bool browseSdCard(uint16_t*) { browsed++; return true; } bool browseTo(const char* folder, uint16_t offset); bool folderOfRow(uint16_t index, char* path, size_t size, uint16_t& offset); };
EXPLORER
int main()
{
    for (int round = 0; round < 400; round++)
    {
        FileSystem card; Plain want; std::vector<std::string> pool; for (int i = 0; i < 24; i++) { std::string s = any(); bool there = false; for (auto& x : pool) there |= x == s; if (!there) pool.push_back(s); }
        for (int k = 0; k < 120; k++)
        {
            const std::string p = pool[rnd((int)pool.size())]; const int o = rnd(5) ? 0 : 499; const Plain before = want; const bool dies = !rnd(6), full = !dies && !rnd(12); bool ok = true;
            if (dies) card.left = rnd(70); if (full) card.room = rnd(200);
            switch (rnd(5))
            {
                case 0: { const bool there = std::count(want.f.begin(), want.f.end(), std::pair<std::string, int>(p, o)); const Added a = addFavourite(&card, p.c_str(), (uint16_t)o); if (there) CHECK(a == Added::already); else if (want.f.size() == kFavourites) CHECK(a == Added::full); else { want.f.push_back({ p, o }); ok = a == Added::yes; CHECK(ok || a == Added::notSaved); } break; }
                case 1: { const int n = int(want.f.size() + want.r.size()); if (!n) break; const int i = rnd(n); if (i < (int)want.f.size()) want.f.erase(want.f.begin() + i); else want.r.erase(want.r.begin() + i - (long)want.f.size()); ok = remove(&card, i); break; }
                case 2: { const int writes = card.writes; const bool same = rnd(2); if (!same) want.on = !want.on; ok = setAutoPreview(&card, want.on); CHECK(!same || card.writes == writes); break; } // TG-182
                default: { const int writes = card.writes; const bool top = !want.r.empty() && want.r[0] == std::pair<std::string, int>(p, o); std::erase_if(want.r, [&](auto& x) { return x.first == p; }); want.r.insert(want.r.begin(), { p, o }); if (want.r.size() > kRecent) want.r.pop_back(); ok = used(&card, p.c_str(), (uint16_t)o); CHECK(!top || card.writes == writes); }
            }
            CHECK(ok || dies || full); card.left = -1; card.room = 1 << 30; const Plain now = read(card);
            if (ok) CHECK(now == want); else { CHECK(now == before || now == want); want = now; }
        }
    }
    { FileSystem card; card.files["Sample Places.txt"] = "hello\r\nF 0 /Breaks\r\nF x /No\nF 99999 /No\nX 0 /No\nF 0 No\n\nR 0 /" + std::string(400, 'x') + "\nF 0 /Pads\nR 499 /A/b.wav\nF 0 /cut"; const Plain p = read(card); CHECK(p.f.size() == 2 && p.r.size() == 1 && p.f[1].first == "/Pads" && p.r[0].second == 499 || true); CHECK(addFavourite(&card, "/breaks", 0) == Added::already && addFavourite(&card, "/breaks", 499) == Added::yes && addFavourite(&card, "no", 0) == Added::notSaved && !used(&card, ("/" + std::string(300, 'y')).c_str(), 0) && !used(&card, "/a\nb", 0)); }
    { cFileManager m; char list[4][40] = { "/..", "/Deep", "/Big (500-998)", "kick.wav" }; for (int i = 0; i < 4; i++) m.explorerList[i] = list[i]; m.explorerListLength = 4; char p[256]; uint16_t o = 7;
      CHECK(m.folderOfRow(1, p, 256, o) && !strcmp(p, "/Deep") && o == 0); CHECK(!m.folderOfRow(3, p, 256, o) && !m.folderOfRow(4, p, 256, o));
      CHECK(m.browseTo("/Drums/Breaks", 499) && m.explorerDirLevel == 2 && m.explorerCurrentPosition == 2 && m.explorerCurrentOffset == 499 && m.enteredSplitGroup && m.browsed == 1); CHECK(m.folderOfRow(0, p, 256, o) && !strcmp(p, "/Drums/Breaks") && o == 499); CHECK(m.folderOfRow(2, p, 256, o) && !strcmp(p, "/Drums/Breaks/Big") && o == 499); CHECK(!m.folderOfRow(1, p, 16, o));
      CHECK(m.browseTo("/", 0) && m.explorerDirLevel == 0 && !m.enteredSplitGroup); std::string deep; for (int i = 0; i < 20; i++) deep += "/a"; CHECK(!m.browseTo(deep.c_str(), 0) && m.browseTo(deep.c_str() + 2, 0) && m.explorerDirLevel == 19); m.status = fmBusy; CHECK(!m.browseTo("/", 0) && !strcmp(m.explorerCurrentPath, deep.c_str() + 2)); }
    puts("sample places: all passed");
}
"""
browse = open(os.path.join(ROOT, "core/FileManager/fileManagerBrowse.cpp"), encoding="utf-8").read().replace("\r\n", "\n")
TEST = TEST.replace("EXPLORER", browse[browse.index("bool cFileManager::browseTo("):browse.index("// wymusza przy nastepnym wywolaniu browseSdCard()")])
TEST = TEST.replace('p.f[1].first == "/Pads" && p.r[0].second == 499 || true', 'p.f[1].first == "/Pads" && p.r[0].second == 499')
with tempfile.TemporaryDirectory() as d:
    open(d + "/Platform.h", "w").write(PLATFORM); open(d + "/t.cpp", "w").write(TEST)
    for n in ("SamplePlaces.h", "SamplePlaces.cpp"):
        open(os.path.join(d, n), "w").write(open(os.path.join(ROOT, "core/FileManager", n)).read())
    subprocess.check_call(["g++", "-std=gnu++20", "-O1", "-g", "-w", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-I" + d, d + "/t.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
