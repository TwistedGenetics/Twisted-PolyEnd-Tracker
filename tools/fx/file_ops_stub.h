#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <tuple>
#include <vector>
constexpr int kMaxFilePathLen = 255, kMaxFileNameLen = 80, kMaxFilesListLength = 256;
template<class T> void polystrncpy(char* to, const char* from, T n) { snprintf(to, n, "%s", from); }
struct FileSystem
{
    enum FileOpenMode { kRead, kWriteOpen, kWriteAppend, kWriteCreateNew };
    struct Open { std::string name; size_t at; };
    using FileHandle = Open*;
    std::map<std::string, std::vector<uint8_t>> files;
    std::map<std::string, int> dirs;
    int failAt = -1, calls = 0, open = 0; // from call number failAt on, the card fails
    bool gone = false;                    // power cut: from then on nothing changes
    size_t room = ~size_t(0);
    bool works() { return failAt < 0 || calls++ < failAt; }
    size_t used() { size_t n = 0; for (auto& f : files) n += f.second.size(); return n; }
    static std::string c(const char* p) { while (*p == '/') p++; std::string s = p; for (auto& x : s) x = tolower(x); return s; }
    bool exists(const char* p) { return files.count(c(p)) || dirs.count(c(p)); }
    bool rename(const char* a, const char* b);
    bool mkdir(uint8_t, const char* p, bool = true) { if (!works() || exists(p)) return false; dirs[c(p)]; return true; }
    bool remove(const char* p) { return works() && files.erase(c(p)); }
    bool removeDirWithFiles(const char* p);
    bool isSameData(const char*, const char*) { return false; }
    bool dropName(const char*) { return false; }
    bool asks = true;
    bool getFreeSpace(uint64_t& b, uint32_t& c) { b = room > used() ? room - used() : 0; c = 1; return asks; }
    size_t getFileSize(const char* p) { return files.count(c(p)) ? files[c(p)].size() : 0; }
    size_t getFileSize(FileHandle h) { return files[h->name].size(); }
    std::tuple<bool, FileHandle> openFile(const char* p, FileOpenMode m = kRead);
    int32_t readFile(void* to, size_t n, FileHandle h);
    int32_t writeFile(const void* from, size_t n, FileHandle h);
    void closeFile(FileHandle h, bool = true) { open--; delete h; }
    std::vector<std::tuple<std::string, bool, size_t>> list; size_t at = 0;
    bool nesDir_open(const char* p);
    bool nesDir_readItem(char* name, uint8_t* isDir, uint8_t* hidden, uint32_t* size);
    void nesDir_close() {}
};
struct Manager { int projects = 0, instruments = 0; void updateProjectFileMetadata(const char*, const char* = nullptr) { projects++; } void updatePtiInstrumentName(const char*, const char* = nullptr) { instruments++; } };
extern Manager newFileManager;
