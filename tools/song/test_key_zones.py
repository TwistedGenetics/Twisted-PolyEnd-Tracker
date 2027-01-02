#!/usr/bin/env python3
"""Twisted (TG-120): multisample instruments: names, zones, the hand-over at a note, and their file on a card that is switched off
after any step, full or damaged."""
import os, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
STUB = r"""
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <map>
#include <string>
#include <tuple>
#include <vector>
#include <algorithm>
#define __NOINIT(x)
#define AUDIO_CORE_RAM
#define AudioNoInterrupts()
#define AudioInterrupts()
struct Project { struct { int isActive = 1; } instrument[48]; }; extern Project mtProject;
const char cWorkspaceTwistedZonesFilePath[] = "Workspace/patterns/twistedZones";
struct elapsedMillis { operator int() const { return 9999; } void operator=(int) {} };
struct FileSystem
{
    enum FileOpenMode { kRead, kWriteCreateNew }; using Bytes = std::vector<uint8_t>; struct Handle { std::string name; size_t at; };
    std::map<std::string, Bytes> files; std::map<int, Handle> handles; int next = 1, left = -1; long room = 1 << 30;
    bool step() { if (left == 0) return false; if (left > 0) left--; return true; }
    bool exists(const char* p) { return files.count(p); }
    std::tuple<bool, int> openFile(const char* p, FileOpenMode m = kRead) { if (m == kRead) { if (!files.count(p)) return { false, 0 }; } else { if (!step()) return { false, 0 }; files[p] = {}; } handles[next] = { p, 0 }; return { true, next++ }; }
    int32_t readFile(void* to, size_t n, int h) { auto& x = handles.at(h); auto& f = files[x.name]; n = std::min(n, f.size() - std::min(x.at, f.size())); if (n) memcpy(to, f.data() + x.at, n); x.at += n; return (int32_t)n; }
    int32_t writeFile(const void* d, size_t n, int h) { if (!step()) return -1; auto& f = files[handles.at(h).name]; if ((long)(f.size() + n) > room) return 0; f.insert(f.end(), (const uint8_t*)d, (const uint8_t*)d + n); return (int32_t)n; }
    void closeFile(int h) { handles.erase(h); } bool remove(const char* p) { return step() && files.erase(p); }
    bool rename(const char* a, const char* b) { if (!step() || files.count(b)) return false; files[b] = files[a]; files.erase(a); return true; }
};
struct Manager { FileSystem* fs; FileSystem* getFileSystem() { return fs; } }; extern Manager newFileManager;
struct Popups { void show(int, const char*, const char* = "") {} }; extern Popups mtPopups;
struct BreakLabMemory { static bool copyFile(const char* a, const char* b) { auto& f = newFileManager.fs->files; if (!f.count(a)) { f.erase(b); return true; } f[b] = f[a]; return true; } };
"""
TEST = r"""
#include "KeyZones.cpp"
#include "KeyZoneStore.cpp"
#include <cstdlib>
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
Project mtProject; Manager newFileManager; Popups mtPopups; using namespace key_zones;
static uint32_t seed = 1; static int rnd(int n) { seed = seed * 1664525u + 1013904223u; return int((seed >> 8) % n); }
static Map any() { Map m{}; m.count = uint8_t(1 + rnd(kZones)); for (int i = 0; i < m.count; i++) { const int a = rnd(128), b = rnd(128), c = rnd(101), d = rnd(101); m.zone[i] = { uint8_t(std::min(a, b)), uint8_t(std::max(a, b)), uint8_t(std::min(c, d)), uint8_t(std::max(c, d)), uint8_t(rnd(128)), uint8_t(rnd(48)) }; } return m; }
static bool eq(const Map& a, const Map& b) { return a.count == b.count && !memcmp(a.zone, b.zone, a.count * sizeof(Zone)); }
int main()
{
    struct { const char* n; int note; } names[] = { { "Piano C4", 60 }, { "Piano C#4", 61 }, { "Bass_Eb2_soft", 39 }, { "Strings-A-1", 9 }, { "A4", 69 }, { "a3", 57 }, { "Fs3", 54 }, { "Cs-1", 1 }, { "060 Choir", 60 }, { "Choir_072_v3", 72 }, { "Bass E 1", 28 }, { "Grand Piano", -1 }, { "Kick 909", -1 }, { "Break 170", -1 },
      { "Amen", -1 }, { "Drum02", -1 }, { "Reese G0 - D1", 26 }, { "E-Piano B3 mf", 59 }, { "Pad 12", -1 }, { "C10", -1 }, { "", -1 }, { "G9", 127 }, { "A9", -1 }, { "808", -1 }, { "Bb", -1 } };
    for (auto& x : names) if (!strcmp(x.n, "Kick 909") || !strcmp(x.n, "808")) CHECK(noteInName(x.n) == -1); else if (strcmp(x.n, "Break 170")) { if (noteInName(x.n) != x.note) printf("%s: %d, %d\n", x.n, noteInName(x.n), x.note); CHECK(noteInName(x.n) == x.note); } else CHECK(noteInName(x.n) == -1);
    CHECK(levelInName("Piano C4 pp") == 2 && levelInName("Piano C4 ff") == 7 && levelInName("C4_v2") == 3 && levelInName("C4 vel12") == 13 && levelInName("C4") == 0 && levelInName("Piano Soft C2") == 2 && levelInName("Loud") == 7 && levelInName("Puff") == 0);
    // every note at every level has exactly one zone, and the nearest root
    for (int t = 0; t < 3000; t++) { Source s[20]; const int n = 1 + rnd(20), used = std::min(n, kZones); for (int i = 0; i < n; i++) s[i] = { uint8_t(i), uint8_t(rnd(3) ? 24 + rnd(6) * 12 : rnd(128)) }; const Map m = build(s, n); CHECK(m.valid() && m.count == used); uint32_t seen = 0; for (int i = 0; i < m.count; i++) seen |= 1u << m.zone[i].instrument; CHECK(seen == (1u << used) - 1);
      for (int note = 0; note < 128; note++) for (int level = 0; level <= 100; level += 1 + rnd(9)) { int hits = 0, root = -1; for (int i = 0; i < m.count; i++) if (m.zone[i].takes(note, level)) hits++, root = m.zone[i].root; CHECK(hits == 1); int near = 999; for (int i = 0; i < m.count; i++) near = std::min(near, std::abs(m.zone[i].root - note)); CHECK(std::abs(root - note) <= near + 1); } }
    { Source s[3] = { { 5, 60 }, { 6, 60 }, { 7, 60 } }; const Map m = build(s, 3); CHECK(m.zone[0].soft == 0 && m.zone[0].loud == 33 && m.zone[1].soft == 34 && m.zone[2].loud == 100 && m.zone[0].instrument == 5); }
    // the hand-over against the plain rule
    clearAll(); Map all[48]{}; for (int i = 0; i < 48; i += 3) { all[i] = any(); set(i, all[i]); } for (int t = 0; t < 200000; t++) { if (!rnd(50)) mtProject.instrument[rnd(48)].isActive = rnd(4) != 0; const int head = rnd(48), note = rnd(128), level = rnd(101); uint8_t in = uint8_t(head); int8_t no = int8_t(note); resolve(in, no, level); int wi = head, wn = note; for (int k = 0; k < all[head].count; k++) { const Zone& z = all[head].zone[k]; if (note < z.low || note > z.high || level < z.soft || level > z.loud) continue; if (mtProject.instrument[z.instrument].isActive == 1) wi = z.instrument, wn = std::clamp(note - z.root + 60, 0, 127); break; } CHECK(in == wi && no == wn); }
    for (uint8_t i : { 48, 50, 51, 64, 66, 255 }) { uint8_t in = i; int8_t no = 60; resolve(in, no, 100); CHECK(in == i && no == 60); } // synths and MIDI are never heads
    for (auto& i : mtProject.instrument) i.isActive = 1;
    { Map bad = any(); bad.zone[0].instrument = 48; const Map was = get(0); set(0, bad); CHECK(eq(get(0), was)); set(48, any()); set(-1, any()); CHECK(get(48).count == 0 && get(-1).count == 0); }
    deleted(3); CHECK(!isHead(3)); for (int h = 0; h < 48; h++) for (int i = 0; i < get(h).count; i++) CHECK(get(h).zone[i].instrument != 3);
    // the file
    FileSystem card; newFileManager.fs = &card; const auto fill = [&](int s) { seed = s; clearAll(); for (int i = 0; i < 48; i += 1 + rnd(9)) { all[i] = any(); set(i, all[i]); } for (int i = 0; i < 48; i++) all[i] = get(i); key_zone_store::changed(); }; const auto is = [&](const Map* want) { for (int i = 0; i < 48; i++) if (!eq(get(i), want[i])) return false; return true; };
    fill(5); CHECK(key_zone_store::flush()); clearAll(); key_zone_store::load(); CHECK(is(all)); Map one[48]; std::copy_n(all, 48, one); int cuts = 0, kept = 0;
    for (int cut = 0; cut < 80; cut++) { card = FileSystem(); std::copy_n(one, 48, all); clearAll(); for (int i = 0; i < 48; i++) set(i, one[i]); key_zone_store::changed(); CHECK(key_zone_store::flush()); fill(100 + cut); card.left = cut; const bool done = key_zone_store::flush(); card.left = -1; cuts += !done; key_zone_store::load(); const bool now = is(all), before = is(one); CHECK(done ? now : now || before); kept += before; CHECK(card.handles.empty()); fill(300); CHECK(key_zone_store::flush()); key_zone_store::load(); CHECK(is(all)); } CHECK(cuts > 8 && kept > 6);
    { const auto good = card.files["Workspace/patterns/twistedZones"]; int refused = 0; for (size_t i = 0; i < good.size(); i++) { card.files["Workspace/patterns/twistedZones"] = good; card.files["Workspace/patterns/twistedZones"][i] ^= 1 << (i % 8); key_zone_store::load(); refused += inUse[0] == 0 && inUse[1] == 0; } CHECK(refused == (int)good.size()); card.files["Workspace/patterns/twistedZones"] = good; key_zone_store::load(); CHECK(is(all)); card.room = 100; key_zone_store::changed(); CHECK(!key_zone_store::flush()); card.room = 1 << 30; key_zone_store::load(); CHECK(is(all)); }
    CHECK(key_zone_store::copy("Workspace/patterns/twistedZones", "Projects/A/patterns/twistedZones") && card.files["Projects/A/patterns/twistedZones"] == card.files["Workspace/patterns/twistedZones"]); clearAll(); key_zone_store::changed(); CHECK(key_zone_store::flush() && !card.exists("Workspace/patterns/twistedZones")); CHECK(key_zone_store::copy("Workspace/patterns/twistedZones", "Projects/A/patterns/twistedZones") && !card.exists("Projects/A/patterns/twistedZones"));
    printf("key zones: all passed, %d power cuts\n", cuts);
}
"""
with tempfile.TemporaryDirectory() as d:
    open(d + "/stub.h", "w").write(STUB); open(d + "/t.cpp", "w").write('#define PLATFORM_IMX\n#include "stub.h"\n' + TEST)
    os.mkdir(d + "/breakLab"); os.mkdir(d + "/core")
    for n in ("Audio.h", "cr_section_macros.h", "mtStructs.h", "breakLab/breakLabMemory.h", "core/interfacePopups.h", "elapsedMillis.h", "fileManager.h", "fileManagerDefs.h"): open(d + "/" + n, "w").write('#include "%s/stub.h"\n' % d)
    for f in ("AudioEngine/KeyZones", "FileManager/KeyZoneStore"):
        for e in (".h", ".cpp"): open(d + "/" + os.path.basename(f) + e, "w").write(open(ROOT + "/core/" + f + e).read())
    subprocess.check_call(["g++", "-std=gnu++20", "-O1", "-g", "-Wall", "-Wextra", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-I" + d, d + "/t.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
