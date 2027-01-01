#pragma once
// Twisted: the firmware's FileSystem interface on the Tracker's own card library and cards in memory, as FileSystemImpl.cpp and
// SD.cpp make the calls. The power can go after any sector.
#include "Platform.h"
#include "config.h"
extern "C" {
#include "ff.h"
#include "diskio.h"
}
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <strings.h>
#include <vector>
struct Image { uint32_t sectors = 0; std::vector<uint8_t> bytes; };
struct Undo { uint32_t sector; uint8_t data[512]; };
inline Image* inserted = nullptr;
inline std::vector<Undo>* undoLog = nullptr;
inline long failIn = -1, failFor = 1; // writes until the card refuses some, and how many; -1: none
inline long powerFor = -1, sectorsWritten = 0; // sectors until the power goes; -1: it stays
extern "C" {
DSTATUS disk_initialize(BYTE) { return 0; }
DSTATUS disk_status(BYTE) { return 0; }
DRESULT disk_read(BYTE, BYTE* to, LBA_t s, UINT n) { if (powerFor == 0) return RES_ERROR; memcpy(to, &inserted->bytes[s * 512ull], n * 512ull); return RES_OK; }
DRESULT disk_write(BYTE, const BYTE* from, LBA_t s, UINT n)
{
    if (failIn > 0) failIn--; else if (failIn == 0 && failFor > 0) { failFor--; return RES_ERROR; }
    for (UINT i = 0; i < n; i++)
    {
        if (powerFor == 0) return RES_ERROR;
        if (powerFor > 0) powerFor--;
        sectorsWritten++;
        uint8_t* const at = &inserted->bytes[(s + i) * 512ull];
        if (undoLog) { Undo u; u.sector = s + i; memcpy(u.data, at, 512); undoLog->push_back(u); }
        memcpy(at, from + i * 512, 512);
    }
    return RES_OK;
}
DRESULT disk_ioctl(BYTE, BYTE cmd, void* to)
{
    if (cmd == GET_SECTOR_COUNT) *(LBA_t*)to = inserted->sectors;
    if (cmd == GET_SECTOR_SIZE) *(WORD*)to = 512;
    if (cmd == GET_BLOCK_SIZE) *(DWORD*)to = 1;
    return powerFor == 0 ? RES_ERROR : RES_OK;
}
}
class FatCard : public FileSystem
{
  public:
    FATFS volume; DIR dir{}, scan{}; bool dirOpen = false, scanOpen = false; int openFiles = 0; long longestStep = 0;
    static void format(Image& i, uint32_t sectors, int kind, uint32_t cluster) { i.sectors = sectors; i.bytes.assign(sectors * 512ull, 0); inserted = &i; std::vector<uint8_t> work(65536); MKFS_PARM p{ (BYTE)(kind | FM_SFD), 1, 1, 512, cluster }; if (f_mkfs("", &p, work.data(), work.size()) != FR_OK) { printf("mkfs\n"); abort(); } }
    void insert(Image& i) { inserted = &i; dirOpen = scanOpen = false; openFiles = 0; memset(&volume, 0, sizeof volume); if (f_mount(&volume, "", 1) != FR_OK) { printf("FAIL mount\n"); exit(1); } }
    bool isSdCardInserted() override { return true; }
    void setMountEventCallback(CardStateChangeCallback) override {}
    bool remount() override { return true; }
    bool exists(const char* p) override { FILINFO i; return f_stat(p, &i) == FR_OK; }
    bool rename(const char* a, const char* b) override { return f_rename(a, b) == FR_OK; }
    bool mkdir(uint8_t, const char* p, bool) override { std::string s = p; for (size_t k = 1; (k = s.find('/', k)) != std::string::npos; k++) f_mkdir(s.substr(0, k).c_str()); return f_mkdir(p) == FR_OK; }
    bool remove(const char* p) override { return f_unlink(p) == FR_OK; }
    bool removeDirWithFiles(const char* p) override { std::vector<std::pair<std::string, bool>> in; DIR d; FILINFO i; if (f_opendir(&d, p) != FR_OK) return false; FRESULT r; while ((r = f_readdir(&d, &i)) == FR_OK && i.fname[0]) in.push_back({ std::string(p) + "/" + i.fname, (i.fattrib & AM_DIR) != 0 }); f_closedir(&d); if (r != FR_OK) return false; for (auto& [n, sub] : in) if (!(sub ? removeDirWithFiles(n.c_str()) : f_unlink(n.c_str()) == FR_OK)) return false; return f_unlink(p) == FR_OK; }
    bool removeOnlyDirFiles(const char*) override { return false; }
    bool isSameData(const char* a, const char* b) override { int s = 0; return f_samedata(a, b, &s) == FR_OK && s; }
    bool dropName(const char* p) override { return f_dropname(p) == FR_OK; }
    bool getFreeSpace(uint64_t& b, uint32_t& c) override { FATFS* fs; DWORD n; if (f_getfree("", &n, &fs) != FR_OK) return false; c = fs->csize * 512u; b = uint64_t(n) * c; return true; }
    size_t getFileSize(const char* p) override { FILINFO i; return f_stat(p, &i) == FR_OK ? i.fsize : 0; }
    size_t getFileSize(FileHandle h) override { return f_size((FIL*)h); }
    size_t getFileAvailable(FileHandle h) override { return f_size((FIL*)h) - f_tell((FIL*)h); }
    std::tuple<bool, FileHandle> openFile(const char* p, FileOpenMode m, FileHandle*) override
    {
        FIL* f = new FIL{}; const BYTE mode = m == kRead ? FA_READ : m == kWriteOpen ? FA_READ | FA_WRITE | FA_OPEN_ALWAYS : m == kWriteAppend ? FA_READ | FA_WRITE | FA_OPEN_APPEND : FA_READ | FA_WRITE | FA_CREATE_ALWAYS;
        if (f_open(f, p, mode) != FR_OK) { delete f; return { false, nullptr }; }
        openFiles++; return { true, f };
    }
    int32_t readFile(void* to, size_t n, FileHandle h) override { UINT r = 0; return f_read((FIL*)h, to, n, &r) == FR_OK ? int32_t(r) : -1; }
    int32_t writeFile(const void* from, size_t n, FileHandle h) override { UINT r = 0; return f_write((FIL*)h, from, n, &r) == FR_OK ? int32_t(r) : -1; }
    bool seekFileCur(int o, FileHandle h) override { return f_lseek((FIL*)h, f_tell((FIL*)h) + o) == FR_OK; }
    bool seekFile(uint32_t p, FileHandle h) override { return f_lseek((FIL*)h, p) == FR_OK; }
    void closeFile(FileHandle h, bool) override { f_close((FIL*)h); delete (FIL*)h; openFiles--; }
    void endFile(FileHandle) override {}
    bool isFileOpen(FileHandle h) override { return h != nullptr; }
    bool enableFastSeek(FileHandle, uint32_t*, uint32_t, uint32_t*, uint32_t*) override { return false; }
    bool readSectorsAsync(uint8_t*, uint32_t, uint32_t) override { return false; }
    bool pollAsyncRead(bool*) override { return false; }
    bool waitAsyncRead() override { return true; }
    bool isAsyncReadBusy() override { return false; }
    int createInstrumentsList(const char*, char**, uint8_t, uint32_t*) override { return 0; }
    int countContainedFiles(const char*) override { return 0; }
    int createFilesList(const char* path, uint16_t, char** list, uint16_t most, uint16_t bytes, enListFileFilter filter, uint16_t, uint16_t, enListFileFilter, uint32_t* signature) override
    {
        DIR d; FILINFO i; int n = 0; uint32_t used = 0, hash = 2166136261u; if (f_opendir(&d, path) != FR_OK) return kListError;
        while (n < most && used < bytes && f_readdir(&d, &i) == FR_OK && i.fname[0])
        {
            if ((i.fattrib & (AM_DIR | AM_HID)) || i.fname[0] == '.') continue; const size_t len = strlen(i.fname);
            if (filter == enListFileFilter_wave && (len < 5 || strcasecmp(i.fname + len - 4, ".wav"))) continue;
            list[n] = new char[len + 1]; strcpy(list[n++], i.fname); used += len + 1; for (const char* c = i.fname; *c; c++) hash = (hash ^ (uint8_t)*c) * 16777619u; hash = (hash ^ (uint32_t)i.fsize) * 16777619u;
        }
        f_closedir(&d); if (signature) *signature = hash; return n;
    }
    void listDirContents(const char* path, DirContentType type, std::function<bool(const char*)> filter, char* names, int bytes, int longest, int& count, char** list) override
    {
        DIR d; FILINFO i; int n = 0; if (f_opendir(&d, path) != FR_OK) { count = 0; return; }
        while (n < count && f_readdir(&d, &i) == FR_OK && i.fname[0])
        {
            const bool sub = i.fattrib & AM_DIR; if (sub != (type == kFolders) || i.fname[0] == '.' || (filter && !filter(i.fname))) continue;
            const int len = strlen(i.fname) + 1 + sub; if (len > bytes) break; if (len > longest) continue;
            list[n++] = names; if (sub) *names = '/'; strcpy(names + sub, i.fname); names += len; bytes -= len;
        }
        f_closedir(&d); count = n; std::sort(list, list + n, [](const char* a, const char* b) { return strcasecmp(a, b) < 0; });
    }
    int readNbFiles(const char*) override { return 0; }
    bool nesDir_open(const char* p) override { nesDir_close(); return dirOpen = f_opendir(&dir, p) == FR_OK; }
    bool nesDir_readItem(char* name, uint8_t* isDir, uint8_t* hidden, uint32_t* size) override { FILINFO i; if (!dirOpen || f_readdir(&dir, &i) != FR_OK || i.fname[0] == 0) return false; strcpy(name, i.fname); *isDir = (i.fattrib & AM_DIR) != 0; *hidden = (i.fattrib & AM_HID) != 0; *size = i.fsize; return true; }
    void nesDir_close() override { if (dirOpen) f_closedir(&dir); dirOpen = false; }
    bool scanDir_open(const char* p) override { scanDir_close(); return scanOpen = f_opendir(&scan, p) == FR_OK; }
    DirRead scanDir_next(char* name, bool& isDir, bool& isHidden) override { FILINFO i; if (!scanOpen || f_readdir(&scan, &i) != FR_OK) return DirRead::kError; if (!i.fname[0]) return DirRead::kEnd; strcpy(name, i.fname); isDir = i.fattrib & AM_DIR; isHidden = i.fattrib & AM_HID; return DirRead::kItem; }
    void scanDir_close() override { if (scanOpen) f_closedir(&scan); scanOpen = false; }
};
using Tree = std::map<std::string, std::vector<uint8_t>>;
inline void readTree(const std::string& dir, Tree& t)
{
    DIR d; FILINFO i; if (f_opendir(&d, dir.c_str()) != FR_OK) { printf("FAIL can't open %s\n", dir.c_str()); return; }
    std::vector<std::pair<std::string, bool>> in; while (f_readdir(&d, &i) == FR_OK && i.fname[0]) in.push_back({ dir + (dir.empty() ? "" : "/") + i.fname, (i.fattrib & AM_DIR) != 0 }); f_closedir(&d);
    for (auto& [n, sub] : in) { if (sub) { readTree(n, t); continue; } FIL f; if (f_open(&f, n.c_str(), FA_READ) != FR_OK) { printf("FAIL can't open file %s\n", n.c_str()); continue; } std::vector<uint8_t> v(f_size(&f)); UINT r; if (f_read(&f, v.data(), v.size(), &r) != FR_OK || r != v.size()) printf("FAIL can't read %s\n", n.c_str()); f_close(&f); t[n] = v; }
}
