#!/usr/bin/env python3
"""Twisted (TG-120): a multisample saved as a folder, loaded into a project again, doubled: on a card that is full, fails after any
step or has files missing. What fails leaves the project as it was."""
import os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
STUB = r"""
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <strings.h>
#include <tuple>
#include <vector>
#define __NOINIT(x) static
#define EXTERNAL_RAM
#define AUDIO_CORE_RAM
#define AudioNoInterrupts()
#define AudioInterrupts()
constexpr int kSampleInstrumentsCount = 48; constexpr uint32_t SAMPLE_MEMORY_SIZE = 24000000; const char cWorkspaceInstrumentFileFormatNew[] = "Workspace/instruments/instrument_%02d.pti", cWorkspaceTwistedZonesFilePath[] = "Workspace/patterns/twistedZones";
struct strInstrument { int isActive = 0; struct { char file_name[32] = ""; uint32_t length = 0; } sample; int tune = 0, many = 0; }; struct strProjectInstrument : strInstrument { uint16_t moreSlices[16] = {}; }; struct strInstrumentFile { char id[4]; strInstrument in; }; struct Project { strProjectInstrument instrument[48]; std::vector<uint8_t> audio[48]; }; extern Project mtProject;
struct elapsedMillis { operator int() const { return 9999; } void operator=(int) {} }; inline void keepStreaming() {} namespace Sequencer { struct strPattern { char b[12288]; }; }
struct FileSystem
{
    enum FileOpenMode { kRead, kWriteCreateNew }; enum DirContentType { kFolders, kFiles }; using Bytes = std::vector<uint8_t>; struct Handle { std::string name; size_t at; }; std::map<std::string, Bytes> files; std::map<int, Handle> handles; int next = 1, left = -1;
    bool step() { if (left == 0) return false; if (left > 0) left--; return true; } bool exists(const char* p) { return files.count(p) || files.count(std::string(p) + "/"); } void mkdir(int, const char* p) { if (step()) files[std::string(p) + "/"]; }
    std::tuple<bool, int> openFile(const char* p, FileOpenMode m = kRead) { if (m == kRead) { if (!files.count(p)) return { false, 0 }; } else { if (!step()) return { false, 0 }; files[p] = {}; } handles[next] = { p, 0 }; return { true, next++ }; }
    int32_t readFile(void* to, size_t n, int h) { auto& x = handles.at(h); auto& f = files[x.name]; n = std::min(n, f.size() - std::min(x.at, f.size())); if (n) memcpy(to, f.data() + x.at, n); x.at += n; return (int32_t)n; } int32_t writeFile(const void* d, size_t n, int h) { if (!step()) return -1; auto& f = files[handles.at(h).name]; f.insert(f.end(), (const uint8_t*)d, (const uint8_t*)d + n); return (int32_t)n; }
    size_t getFileSize(int h) { return files[handles.at(h).name].size(); } size_t getFileSize(const char* p) { return files[p].size(); } void closeFile(int h) { handles.erase(h); } bool remove(const char* p) { return files.erase(p); } bool rename(const char* a, const char* b) { if (!step()) return false; files[b] = files[a]; files.erase(a); return true; }
    void removeDirWithFiles(const char* p) { const std::string d = std::string(p) + "/"; for (auto i = files.begin(); i != files.end();) i = i->first.rfind(d, 0) == 0 ? files.erase(i) : std::next(i); }
    void listDirContents(const char* p, DirContentType t, std::function<bool(const char*)> f, char*, int, int, int& n, char** list) { if (n == 0 || list == nullptr) abort(); const std::string d = std::string(p) + "/"; for (auto& [k, v] : files) { if (k.rfind(d, 0) != 0 || k == d) continue; std::string r = k.substr(d.size()); const size_t s = r.find('/'); if (t == kFolders ? s == r.size() - 1 : s == std::string::npos) if (f(r.substr(0, s).c_str())) abort(); } n = 0; }
};
struct Manager { FileSystem fs; Sequencer::strPattern scratch; FileSystem* getFileSystem() { return &fs; } Sequencer::strPattern* getScratchPattern() { return &scratch; } void setInstrumentStructChanged(uint8_t) {} void setProjectStructChanged() {} uint32_t getSampleMemorySize(int a, int b) { uint32_t n = 0; for (; a <= b; a++) n += mtProject.instrument[a].isActive ? mtProject.audio[a].size() : 0; return n; }
  bool saveInstrumentToPtiFile(uint8_t i, const char* path) { strInstrumentFile f; memset((void*)&f, 0, sizeof f); memcpy(f.id, "TI10", 4); f.in = mtProject.instrument[i]; std::string n = path; n = n.substr(n.rfind('/') + 1); n = n.substr(0, n.size() - 4); snprintf(f.in.sample.file_name, 32, "%s", n.c_str()); auto [o, h] = fs.openFile(path, FileSystem::kWriteCreateNew); if (!o) return false; const bool ok = fs.writeFile(&f, sizeof f, h) == (int)sizeof f && fs.writeFile(mtProject.audio[i].data(), mtProject.audio[i].size(), h) == (int)mtProject.audio[i].size(); fs.closeFile(h); if (!ok) fs.files.erase(path); if (ok && mtProject.instrument[i].many) { std::string s = path; s = s.substr(0, s.size() - 4) + ".slices"; const auto* m = (const uint8_t*)mtProject.instrument[i].moreSlices; fs.files[s] = FileSystem::Bytes(m, m + 32); } return ok; }
  bool loadInstrumentFormFileStruct(strInstrument* to, strInstrumentFile* f, uint32_t size, uint32_t& off) { if (memcmp(f->id, "TI10", 4) || size <= sizeof *f) return false; off = sizeof *f; *to = f->in; return true; } }; extern Manager newFileManager;
namespace MoreSlices { inline std::map<int, std::vector<uint8_t>> companion; inline bool beforeSave(int i) { if (!mtProject.instrument[i].many) return true; if (!newFileManager.fs.step()) return false; memset(newFileManager.getScratchPattern(), 0xEE, sizeof(Sequencer::strPattern)); const auto* m = (const uint8_t*)mtProject.instrument[i].moreSlices; companion[i].assign(m, m + 32); return true; } inline void imported(int i, const char* p) { std::string s = p; s = s.substr(0, s.size() - 4) + ".slices"; if (mtProject.instrument[i].many && newFileManager.fs.files.count(s)) memcpy(mtProject.instrument[i].moreSlices, newFileManager.fs.files[s].data(), 32); } }
struct Popups { void show(int, const char*, const char* = "") {} }; extern Popups mtPopups;
struct BreakLabMemory { static bool copyFile(const char* a, const char* b) { auto& fs = newFileManager.fs; if (!fs.files.count(a) || !fs.step()) return false; fs.files[b] = fs.files[a]; return true; } };
"""
TEST = r"""
Project mtProject; Manager newFileManager; Popups mtPopups; using namespace key_zones;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static auto& fs = newFileManager.fs; static uint32_t seed = 1; static int rnd(int n) { seed = seed * 1664525u + 1013904223u; return int((seed >> 8) % n); }
static void sample(int i, const char* name, int n) { auto& in = mtProject.instrument[i]; in.isActive = 1; snprintf(in.sample.file_name, 32, "%s", name); in.sample.length = n; in.tune = i; mtProject.audio[i].assign(n, uint8_t(i + n)); if (i == 5) { in.many = 1; for (int k = 0; k < 16; k++) in.moreSlices[k] = uint16_t(1000 + k); } }
static void reload() { for (int i = 0; i < 48; i++) { char p[64]; snprintf(p, 64, cWorkspaceInstrumentFileFormatNew, i + 1); if (mtProject.instrument[i].isActive && fs.files.count(p)) mtProject.audio[i].assign(fs.files[p].begin() + sizeof(strInstrumentFile), fs.files[p].end()); } }
static Map fresh() { mtProject = Project(); newFileManager.fs = FileSystem(); clearAll(); sample(0, "Kick", 100); sample(4, "Piano C2 pp", 5000); sample(5, "Piano C2 ff", 6000); sample(9, "Piano C4", 7000); Map m{}; m.count = 4; m.zone[0] = { 0, 47, 0, 50, 36, 4 }; m.zone[1] = { 0, 47, 51, 100, 36, 5 }; m.zone[2] = { 48, 100, 0, 100, 60, 9 }; m.zone[3] = { 101, 127, 0, 100, 110, 4 }; set(4, m); return m; }
static bool same(int a, int b) { return mtProject.audio[a] == mtProject.audio[b] && mtProject.instrument[a].tune == mtProject.instrument[b].tune && !strcmp(mtProject.instrument[a].sample.file_name, mtProject.instrument[b].sample.file_name); }
static bool isCopy(const Map& m, int first) { const Map& n = get(first); if (n.count != 4) return false; const int to[4] = { first, first + 1, first + 2, first }; for (int i = 0; i < 4; i++) { Zone z = m.zone[i]; z.instrument = uint8_t(to[i]); if (memcmp(&z, &n.zone[i], sizeof z)) return false; } if (MoreSlices::companion[first + 1].size() != 32 || memcmp(MoreSlices::companion[first + 1].data(), mtProject.instrument[5].moreSlices, 32)) return false; return same(4, first) && same(5, first + 1) && same(9, first + 2); }
int main()
{
    char name[multisample::kNameSize]; Map m = fresh(); CHECK(multisample::onCard(0, name) == 0 && !*name);
    auto r = multisample::save(4, name); CHECK(r.ok && !strcmp(name, "Piano") && fs.files.count("Instruments/Multisamples/Piano/01 Piano C2 pp.pti") && fs.files.count("Instruments/Multisamples/Piano/03 Piano C4.pti") && fs.files.count("Instruments/Multisamples/Piano/zones")); CHECK(multisample::save(4, name).ok && !strcmp(name, "Piano 2")); CHECK(multisample::onCard(0, name) == 2 && !strcmp(name, "Piano 2"));
    r = multisample::load("Piano", 5); CHECK(r.ok && r.head == 6); reload(); CHECK(isCopy(m, 6) && get(4).count == 4); r = multisample::duplicate(4); CHECK(r.ok && r.head == 10); reload(); CHECK(isCopy(m, 10));
    r = multisample::duplicate(0); reload(); CHECK(r.ok && r.head == 1 && get(1).count == 0 && same(0, 1)); mtProject.instrument[1].isActive = 0; CHECK(multisample::save(0, name).ok && !strcmp(name, "Kick")); r = multisample::load("Kick", 0); CHECK(r.ok && r.head == 1 && get(1).count == 0); reload(); CHECK(same(0, 1));
    // another project, nothing else on the card changed
    { const auto card = fs.files; fresh(); const auto was = mtProject.instrument[4]; (void)was; for (auto& i : mtProject.instrument) i.isActive = 0; clearAll(); fs.files = card; r = multisample::load("Piano 2", 0); CHECK(r.ok && r.head == 0); reload(); CHECK(get(0).count == 4 && mtProject.audio[2].size() == 7000); }
    const auto untouched = [&](int active) { int n = 0; for (auto& i : mtProject.instrument) n += i.isActive; for (auto& [k, v] : fs.files) if (k.rfind("Workspace/instruments/", 0) == 0) return false; return n == active && get(4).count == 4; };
    int steps = 0; for (int cut = 0; cut < 30; cut++) { fresh(); fs.left = cut; r = multisample::save(4, name); fs.left = -1; CHECK(r.ok || !fs.exists("Instruments/Multisamples/Piano")); if (!r.ok) steps++; else break; } CHECK(steps > 8);
    steps = 0; for (int cut = 0; cut < 30; cut++) { fresh(); CHECK(multisample::save(4, name).ok); fs.left = cut; r = multisample::load("Piano", 0); fs.left = -1; if (r.ok) break; steps++; CHECK(untouched(4)); } CHECK(steps >= 3); steps = 0; for (int cut = 0; cut < 30; cut++) { fresh(); fs.left = cut; r = multisample::duplicate(4); fs.left = -1; if (r.ok) break; steps++; CHECK(untouched(4)); } CHECK(steps >= 6);
    const auto refused = [&](const char* why, auto change) { fresh(); CHECK(multisample::save(4, name).ok); change(); int n = 0; for (auto& i : mtProject.instrument) n += i.isActive; const auto x = multisample::load("Piano", 0); int k = 0; for (auto& i : mtProject.instrument) k += i.isActive; CHECK(!x.ok && !strcmp(x.why, why) && k == n); };
    refused("One of its samples is missing", [] { fs.files.erase("Instruments/Multisamples/Piano/02 Piano C2 ff.pti"); }); refused("Its zones can't be read", [] { fs.files["Instruments/Multisamples/Piano/zones"][30] ^= 1; }); refused("Its zones can't be read", [] { fs.files.erase("Instruments/Multisamples/Piano/zones"); }); refused("Not enough free instruments in a row", [] { for (int i = 0; i < 48; i += 3) mtProject.instrument[i].isActive = 1; }); refused("Not enough sample memory", [] { mtProject.audio[0].resize(SAMPLE_MEMORY_SIZE - 20000); }); refused("Card full or faulty", [] { fs.files["Instruments/Multisamples/Piano/03 Piano C4.pti"][0] = 0; });
    CHECK(!multisample::save(7, name).ok && !multisample::duplicate(7).ok); { Map g = fresh(); g.count = 4; mtProject.instrument[9].isActive = 0; r = multisample::duplicate(4); CHECK(r.ok && get(r.head).count == 3); } CHECK(fs.handles.empty());
    printf("multisample on the card: all passed\n");
}
"""
strip = lambda t: re.sub(r'^#include .*\n|^#pragma once\n', "", t, flags=re.M)
with tempfile.TemporaryDirectory() as d:
    R = lambda f: strip(open(ROOT + "/core/" + f).read())
    open(d + "/stub.h", "w").write(STUB)
    open(d + "/t.cpp", "w").write('#define PLATFORM_IMX\n#include "stub.h"\n' + "".join(R(f) for f in ("AudioEngine/KeyZones.h", "FileManager/KeyZoneStore.h", "FileManager/Multisample.h", "AudioEngine/KeyZones.cpp", "FileManager/KeyZoneStore.cpp", "FileManager/Multisample.cpp")) + TEST)
    subprocess.check_call(["g++", "-std=gnu++20", "-O1", "-g", "-w", "-fsanitize=address,undefined", "-I" + d, d + "/t.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
