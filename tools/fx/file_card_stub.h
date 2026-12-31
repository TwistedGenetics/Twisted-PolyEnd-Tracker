#pragma once
// The Tracker's FileSystem calls on FatFs, as platforms/imx/source/FileSystemImpl.cpp and sdmmc/sd/SD.cpp make them
extern "C" {
#include "ff.h"
}
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstddef>
#include <functional>
#include <tuple>
constexpr int kMaxFilePathLen = 255, kMaxFileNameLen = 80, kMaxFilesListLength = 256;
template<class T> void polystrncpy(char* to, const char* from, T n) { snprintf(to, n, "%s", from); }
struct FileSystem
{
    enum FileOpenMode { kRead, kWriteOpen, kWriteAppend, kWriteCreateNew };
    using FileHandle = FIL*;
    bool isSdCardInserted() { return true; }
    bool exists(const char* p) { FILINFO i; return f_stat(p, &i) == FR_OK; }
    bool rename(const char* a, const char* b) { return f_rename(a, b) == FR_OK; }
    bool mkdir(uint8_t, const char* p, bool = true) { return f_mkdir(p) == FR_OK; }
    bool remove(const char* p) { return f_unlink(p) == FR_OK; }
    bool removeDirWithFiles(const char* p);
    bool isSameData(const char* a, const char* b) { int s = 0; return f_samedata(a, b, &s) == FR_OK && s; }
    bool dropName(const char* p) { return f_dropname(p) == FR_OK; }
    bool getFreeSpace(uint64_t& b, uint32_t& c) { FATFS* fs; DWORD n; if (f_getfree("", &n, &fs) != FR_OK) return false; c = fs->csize * 512u; b = uint64_t(n) * c; return true; }
    size_t getFileSize(const char* p) { FILINFO i; return f_stat(p, &i) == FR_OK ? i.fsize : 0; }
    size_t getFileSize(FileHandle h) { return f_size(h); }
    std::tuple<bool, FileHandle> openFile(const char* p, FileOpenMode m = kRead)
    {
        FIL* f = new FIL{}; const BYTE mode = m == kRead ? FA_READ : m == kWriteOpen ? FA_READ | FA_WRITE | FA_OPEN_ALWAYS : FA_READ | FA_WRITE | FA_CREATE_ALWAYS;
        if (f_open(f, p, mode) != FR_OK) { delete f; return { false, nullptr }; }
        return { true, f };
    }
    int32_t readFile(void* to, size_t n, FileHandle h) { UINT r = 0; return f_read(h, to, n, &r) == FR_OK ? int32_t(r) : -1; }
    int32_t writeFile(const void* from, size_t n, FileHandle h) { UINT r = 0; return f_write(h, from, n, &r) == FR_OK ? int32_t(r) : -1; }
    bool seekFile(uint32_t p, FileHandle h) { return f_lseek(h, p) == FR_OK; }
    void closeFile(FileHandle h, bool = true) { f_close(h); delete h; }
    DIR dir{}; bool dirOpen = false;
    bool nesDir_open(const char* p) { nesDir_close(); return dirOpen = f_opendir(&dir, p) == FR_OK; }
    bool nesDir_readItem(char* name, uint8_t* isDir, uint8_t* hidden, uint32_t* size)
    {
        FILINFO i; if (!dirOpen || f_readdir(&dir, &i) != FR_OK || i.fname[0] == 0) return false;
        strcpy(name, i.fname); *isDir = (i.fattrib & AM_DIR) != 0; *hidden = 0; *size = i.fsize; return true;
    }
    enum DirContentType { kFolders, kFiles };
    void listDirContents(const char* path, DirContentType type, std::function<bool(const char*)> filter, char* names, int bytes, int longest, int& count, char** list);
    int countContainedFiles(const char* p) { DIR d; FILINFO i; int n = 0; if (f_opendir(&d, p) != FR_OK) return 0; while (f_readdir(&d, &i) == FR_OK && i.fname[0]) n++; f_closedir(&d); return n; }
    void nesDir_close() { if (dirOpen) f_closedir(&dir); dirOpen = false; }
};
struct Manager { bool changed = false; bool isProjectChanged() { return changed; } FileSystem* fs = nullptr; FileSystem* getFileSystem() { return fs; } void getCurrentProjectPathWithName(char* to, int n) { snprintf(to, n, "Projects/Live"); } void updateProjectFileMetadata(const char* dir, const char* finalPath = nullptr); void updatePtiInstrumentName(const char*, const char* = nullptr) {} };
extern Manager newFileManager;
