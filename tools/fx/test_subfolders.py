#!/usr/bin/env python3
"""Twisted (CE-029): SubfolderList.cpp on a computer, on a made-up card."""
import os, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
STUB = r"""
#pragma once
#include <algorithm>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>
struct FileSystem // lists like FileSystemImpl::listDirContents: a name that is too long is left out, folders start with a slash
{
    enum DirContentType { kFolders, kFiles };
    std::map<std::string, std::vector<std::string>> folders, files;
    void listDirContents(const char* dir, DirContentType type, std::function<bool(const char*)> want, char* names, int size, int longest, int& count, char** list)
    {
        const int most = count; count = 0;
        for (auto& n : (type == kFolders ? folders : files)[dir])
        {
            const int length = (int)n.size() + (type == kFolders ? 2 : 1);
            if (!want(n.c_str())) continue;
            if (count == most || length > size) break;
            if (length > longest) continue;
            list[count++] = names; if (type == kFolders) *names++ = '/', size--;
            memcpy(names, n.c_str(), n.size() + 1); names += n.size() + 1; size -= (int)n.size() + 1;
        }
        std::sort(list, list + count, [](const char* a, const char* b) { return strcasecmp(a, b) < 0; });
    }
};
"""
TEST = r"""
#include "SubfolderList.h"
#include "OneCallBuffer.h"
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
using List = std::vector<std::string>;
static List read(FileSystem& fs, const char* dir, const char* end, int longest = 48, size_t stop = 9999)
{
    List r; SubfolderList::forEach(&fs, dir, end, longest, [&](const char* path, const char* name) {
        const std::string p = path; CHECK(p.size() > strlen(name) && p.substr(p.size() - strlen(name)) == name); r.push_back(p); return r.size() < stop; });
    return r;
}
int main()
{
    FileSystem fs; const std::string e = "System/Effects";
    CHECK(read(fs, "none", ".ptfx").empty());
    fs.files[e] = { "b.ptfx", "A.PTFX", "readme.txt", ".ptfx" };
    const List flat = read(fs, e.c_str(), ".ptfx");
    CHECK((flat == List{ e + "/A.PTFX", e + "/b.ptfx" }));
    fs.folders[e] = { "Reverb", "Delay", ".hidden", "Presets", std::string(60, 'x') };
    fs.files[e + "/Reverb"] = { "a.ptfx", "hall.ptfx" }; fs.files[e + "/Delay"] = { "tape.ptfx" }; fs.files[e + "/.hidden"] = { "no.ptfx" };
    fs.files[e + "/Presets"] = { "x.preset" }; fs.files[e + "/" + std::string(60, 'x')] = { "no.ptfx" };
    fs.folders[e + "/Reverb"] = { "Deep" }; fs.files[e + "/Reverb/Deep"] = { "no.ptfx" };
    const List all = read(fs, e.c_str(), ".ptfx");
    CHECK((all == List{ e + "/A.PTFX", e + "/b.ptfx", e + "/Delay/tape.ptfx", e + "/Reverb/a.ptfx", e + "/Reverb/hall.ptfx" }));
    CHECK(std::equal(flat.begin(), flat.end(), all.begin()));                 // earlier numbers stay
    CHECK(read(fs, e.c_str(), ".ptfx", 48, 3).size() == 3);                   // stops when told, also inside a folder
    fs.files[e + "/Delay"].push_back(std::string(43, 'n') + ".ptfx");         // 48 with the end: does not fit in 47
    CHECK(read(fs, e.c_str(), ".ptfx").size() == 5);
    fs.files[e + "/Delay"].back() = std::string(42, 'n') + ".ptfx";
    CHECK(read(fs, e.c_str(), ".ptfx").size() == 6);
    fs.folders[e].clear(); for (int i = 0; i < 40; i++) { const std::string f = "f" + std::to_string(100 + i); fs.folders[e].push_back(f); for (int k = 0; k < 140; k++) fs.files[e + "/" + f].push_back(std::to_string(k) + ".ptfx"); }
    CHECK(read(fs, e.c_str(), ".ptfx", 48, 99999).size() == 2 + 32 * 128);    // the limits hold
    // the shared block: one user at a time, also for lists inside lists
    { int inner = 0; bool refused = false; fs.folders[e].clear(); SubfolderList::forEach(&fs, e.c_str(), ".ptfx", 48, [&](const char* path, const char*) {
          const std::string was = path; OneCallUse second; refused = !second && second.as<int>() == nullptr; SubfolderList::forEach(&fs, e.c_str(), ".ptfx", 48, [&](const char*, const char*) { return ++inner > 0; }); CHECK(was == path); return true; });
      CHECK(refused && inner == 0); }
    { OneCallUse a; CHECK(a && a.as<int>()); { OneCallUse b; CHECK(!b); } OneCallUse c; CHECK(!c); a.release(); CHECK(!a); OneCallUse d; CHECK(d); }
    { OneCallUse again; CHECK(again); }
    printf("subfolders: all passed\n");
}
"""
with tempfile.TemporaryDirectory() as d:
    open(d + "/Platform.h", "w").write(STUB); open(d + "/cr_section_macros.h", "w").write("#define __NOINIT(x)\n"); open(d + "/t.cpp", "w").write(TEST)
    for n in ("include/SubfolderList.h", "include/OneCallBuffer.h", "source/SubfolderList.cpp", "source/OneCallBuffer.cpp"):
        open(os.path.join(d, os.path.basename(n)), "w").write(open(os.path.join(ROOT, "core", n)).read())
    subprocess.check_call(["g++", "-std=gnu++20", "-O1", "-g", "-Wall", "-Wextra", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-I" + d, d + "/t.cpp", d + "/SubfolderList.cpp", d + "/OneCallBuffer.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
