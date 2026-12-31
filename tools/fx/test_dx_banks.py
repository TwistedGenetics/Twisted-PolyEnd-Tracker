#!/usr/bin/env python3
"""Twisted (CE-029): the DX7 bank service of FmSynthVoice.cpp on a made-up card: the folder's own banks keep their numbers, banks in
subfolders take the places that are left, at most eight."""
import os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
src = open(os.path.join(ROOT, "core/synth/engines/FmSynthVoice.cpp"), newline="").read().replace("\r", "")
def part(a, b): return src[src.index(a):src.index(b, src.index(a))]
CODE = r"""
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <strings.h>
#include <tuple>
#define DN_FM_PACKED 128
#define __NOINIT(x)
struct FileSystem
{
    enum F { enListFileFilter_all }; enum FileOpenMode { kRead }; using FileHandle = std::string*;
    std::map<std::string, std::string> files; size_t at = 0;
    bool isAsyncReadBusy() { return false; } bool exists(const char*) { return true; } void mkdir(int, const char*) {}
    int createFilesList(const char* d, int, char** l, int n, int, F, int, int, F, uint32_t* sig)
    {
        int c = 0; *sig = 1;
        for (auto& [p, t] : files) { const std::string r = p.substr(strlen(d) + 1); if (r.find('/') != r.npos || c == n) continue;
            l[c] = new char[r.size() + 1]; strcpy(l[c++], r.c_str()); for (char x : r) *sig = *sig * 31 + x; }
        return c;
    }
    std::tuple<bool, FileHandle> openFile(const char* p, FileOpenMode) { at = 0; auto f = files.find(p); if (f == files.end()) return { false, nullptr }; return { true, &f->second }; }
    size_t getFileSize(FileHandle h) { return h->size(); } bool seekFile(int, FileHandle) { at = 0; return true; } void closeFile(FileHandle) {}
    size_t readFile(void* b, size_t n, FileHandle h) { n = std::min(n, h->size() - at); memcpy(b, h->data() + at, n); at += n; return n; }
} card;
struct Tracker { static Tracker* getInstance() { static Tracker t; return &t; } Tracker* getPlatform() { return this; } FileSystem* getFileSystem() { return &card; } };
struct SubfolderList { static void forEach(FileSystem* fs, const char* d, const char*, int, const std::function<bool(const char*, const char*)>& v)
{
    for (int deep = 0; deep < 2; deep++) for (auto& [p, t] : fs->files) { const std::string r = p.substr(strlen(d) + 1); if ((r.find('/') != r.npos) != (deep == 1)) continue; if (!v(p.c_str(), "")) return; }
} };
@@A@@
@@B@@
int bad = 0;
void ask() { dxScanRequested = true; for (int i = 0; i < 100; i++) dxService(); }
void want(const char* s) { std::string g; for (int i = 0; i < dxBankCount; i++) g += (char)dxBanks[i][0]; if (g != s) { bad++; printf("banks %s, expected %s\n", g.c_str(), s); } }
int main()
{
    auto bank = [](char c) { return std::string(4096, c); };
    card.files["/DX7/b.syx"] = bank('B'); card.files["/DX7/A.SYX"] = bank('A'); card.files["/DX7/readme.txt"] = "x"; ask(); want("AB");
    card.files["/DX7/Aaa/1.syx"] = bank('1'); card.files["/DX7/Zzz/2.syx"] = bank('2'); card.files["/DX7/Zzz/bad.syx"] = "short"; ask(); want("AB12"); // A and B stay
    for (char c = 'c'; c < 'g'; c++) card.files[std::string("/DX7/Zzz/") + c + ".syx"] = bank(c); ask(); want("AB12cdef");
    for (char c = 'C'; c < 'I'; c++) card.files[std::string("/DX7/") + c + ".syx"] = bank(c); ask(); want("ABCDEFGH"); // the folder's own come first
    for (char c = 'C'; c < 'I'; c++) card.files.erase(std::string("/DX7/") + c + ".syx"); card.files.erase("/DX7/Zzz/c.syx"); ask(); want("AB12def");
    for (int i = 0; i < 64; i++) if (dxNames[i]) bad++; // all given back
    printf("dx7 banks: %d failed\n", bad); return bad != 0;
}
"""
code = CODE.replace("@@A@@", part("constexpr int kBanks", "int factoryCount()") + part("bool dxNameLess", "enum class FmParamId")).replace("@@B@@", part("void dxService()", "} // namespace polysynth"))
with tempfile.TemporaryDirectory() as t:
    open(t + "/t.cpp", "w").write(code)
    if subprocess.run(["g++", "-std=gnu++20", "-g", "-fsanitize=address,undefined", "-w", t + "/t.cpp", "-o", t + "/t"]).returncode: sys.exit(1)
    sys.exit(subprocess.run([t + "/t"]).returncode)
