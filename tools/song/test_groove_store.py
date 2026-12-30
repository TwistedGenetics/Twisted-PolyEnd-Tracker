#!/usr/bin/env python3
"""Twisted (TG-074): GrooveStore.cpp on a card that is switched off after any step, is full or holds a damaged file."""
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
#define TW_PATTERN_TOOLS 1
#define __NOINIT(x)
namespace PatternTools { constexpr int kTicks = 48; struct Groove { static constexpr int kPlaces = 16; static constexpr uint8_t kNothing = 255; uint8_t late[16], accent[16]; }; }
struct FileSystem
{
    enum FileOpenMode { kRead, kWriteCreateNew }; using Bytes = std::vector<uint8_t>; std::map<std::string, Bytes> files; std::string open; size_t at = 0; int left = -1, room = 1 << 20; bool folder = false;
    bool step() { if (left == 0) return false; if (left > 0) left--; return true; } // false: the power is gone
    bool exists(const char* p) { return files.count(p); }
    std::tuple<bool, void*> openFile(const char* p, FileOpenMode m = kRead) { if (m == kRead) { if (!files.count(p)) return { false, nullptr }; } else { if (!folder || !step()) return { false, nullptr }; files[p] = {}; } open = p; at = 0; return { true, this }; }
    int32_t readFile(void* to, size_t n, void*) { auto& f = files[open]; n = std::min(n, f.size() - at); memcpy(to, f.data() + at, n); at += n; return (int32_t)n; }
    int32_t writeFile(const void* from, size_t n, void*) { auto* b = (const uint8_t*)from; size_t k = 0; auto& f = files[open]; for (; k < n && k < (size_t)room; k += 16) { if (!step()) return -1; f.insert(f.end(), b + k, b + std::min(n, k + 16)); } return (int32_t)std::min(k, n); }
    void closeFile(void*) {} bool remove(const char* p) { return step() && files.erase(p); }
    bool rename(const char* a, const char* b) { if (!step() || files.count(b)) return false; files[b] = files[a]; files.erase(a); return true; }
};
struct Manager { FileSystem* fs; FileSystem* getFileSystem() { return fs; } }; extern Manager newFileManager;
namespace SdPaths { inline void ensureDir(FileSystem* fs, const char*) { if (fs->step()) fs->folder = true; } }
"""
TEST = r"""
#include "GrooveStore.cpp"
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
Manager newFileManager;
using PatternTools::Groove;
static Groove any(int n) { Groove g; for (int i = 0; i < 16; i++) { g.late[i] = uint8_t((n * 7 + i) % 48); g.accent[i] = uint8_t(1 + (n * 13 + i * 5) % 200); } if (n % 3 == 0) g.late[4] = g.accent[4] = 255; return g; }
static bool is(int slot, const Groove& g) { const Groove* p = GrooveStore::get(slot); return p && !memcmp(p, &g, sizeof(g)); }
static void restart() { GrooveStore::ready = false; memset(&GrooveStore::store, 0xA5, sizeof(GrooveStore::store)); GrooveStore::load(); }
int main()
{
    int cuts = 0;
    for (int cut = 0; cut < 40; cut++)
    {
        FileSystem card; newFileManager.fs = &card; restart(); CHECK(GrooveStore::firstEmpty() == 0 && !GrooveStore::get(0) && !GrooveStore::get(-1) && !GrooveStore::get(4));
        CHECK(GrooveStore::put(0, any(1)) && GrooveStore::firstEmpty() == 1); restart(); CHECK(is(0, any(1)) && !GrooveStore::get(1));
        card.left = cut; const bool done = GrooveStore::put(1, any(2)) && GrooveStore::put(0, any(3)); const bool gone = card.left == 0; cuts += !done; card.left = -1; CHECK(done || gone);
        restart(); CHECK(is(0, any(1)) || is(0, any(3))); if (GrooveStore::get(1)) CHECK(is(1, any(2))); if (is(0, any(3))) CHECK(is(1, any(2))); if (done) CHECK(is(0, any(3)));
        CHECK(GrooveStore::put(2, any(4))); restart(); CHECK(is(2, any(4)) && (is(0, any(1)) || is(0, any(3)))); // goes on after the cut
    }
    { FileSystem card; newFileManager.fs = &card; restart(); CHECK(GrooveStore::put(0, any(1))); card.room = 60; CHECK(!GrooveStore::put(1, any(2)) && is(1, any(2))); restart(); CHECK(is(0, any(1)) && !GrooveStore::get(1)); }
    { FileSystem card; newFileManager.fs = &card; restart(); for (int i = 0; i < 4; i++) CHECK(GrooveStore::put(i, any(i))); CHECK(GrooveStore::firstEmpty() == -1 && !GrooveStore::put(4, any(1))); auto& f = card.files["Grooves/My Grooves.twg"]; const auto good = f; int refused = 0;
      for (size_t i = 0; i < good.size(); i++) { f = good; f[i] ^= uint8_t(1 + i % 255); restart(); refused += !GrooveStore::get(0); } CHECK(refused == (int)good.size()); f = good; f.resize(50); restart(); CHECK(!GrooveStore::get(0)); f = good; restart(); for (int i = 0; i < 4; i++) CHECK(is(i, any(i))); }
    printf("groove store: all passed, %d power cuts\n", cuts);
}
"""
with tempfile.TemporaryDirectory() as d:
    open(d + "/PatternTools.h", "w").write(STUB); open(d + "/t.cpp", "w").write(TEST)
    for n in ("SdPaths.h", "fileManager.h", "cr_section_macros.h"):
        open(os.path.join(d, n), "w").write('#include "PatternTools.h"\n')
    for n in ("GrooveStore.h", "GrooveStore.cpp"):
        open(os.path.join(d, n), "w").write(open(os.path.join(ROOT, "core/FileManager", n)).read())
    subprocess.check_call(["g++", "-std=gnu++20", "-O1", "-g", "-Wall", "-Wextra", "-fno-access-control", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-I" + d, d + "/t.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
