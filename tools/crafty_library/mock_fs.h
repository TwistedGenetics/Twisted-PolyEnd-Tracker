#pragma once
#include "Platform.h"

#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

// Twisted: the SD card for the host tests: a host folder. Writes can be made to stop at the n-th change (power lost): that change is half done
// (a write writes half its bytes) and nothing after it happens.
class MockFs : public FileSystem
{
  public:
    std::string root;
    long ops = 0, stopAt = -1; // changes so far; the change at which the power goes (-1: never)
    explicit MockFs(std::string r) : root(std::move(r)) {}
    std::string P(const char* p) const { return root + p; }
    bool dead() const { return stopAt >= 0 && ops > stopAt; }
    bool change() // false: this change does not happen
    {
        ops++;
        return !dead();
    }
    struct H
    {
        FILE* f;
    };

    bool exists(const char* path) override
    {
        struct stat st;
        return stat(P(path).c_str(), &st) == 0;
    }
    bool rename(const char* a, const char* b) override
    {
        if (!change() || exists(b)) // FatFs: no rename onto an existing name
            return false;
        return ::rename(P(a).c_str(), P(b).c_str()) == 0;
    }
    bool mkdir(uint8_t, const char* path, bool) override { return change() && ::mkdir(P(path).c_str(), 0777) == 0; }
    bool remove(const char* path) override { return change() && ::remove(P(path).c_str()) == 0; }
    size_t getFileSize(const char* path) override
    {
        struct stat st;
        return stat(P(path).c_str(), &st) == 0 ? st.st_size : 0;
    }
    size_t getFileSize(FileHandle h) override
    {
        FILE* f = static_cast<H*>(h)->f;
        long at = ftell(f);
        fseek(f, 0, SEEK_END);
        long n = ftell(f);
        fseek(f, at, SEEK_SET);
        return n;
    }
    std::tuple<bool, FileHandle> openFile(const char* path, FileOpenMode mode, FileHandle*) override
    {
        if (mode != kRead && !change())
            return { false, nullptr };
        FILE* f = fopen(P(path).c_str(), mode == kRead ? "rb" : mode == kWriteCreateNew ? "w+b" : "r+b");
        if (!f)
            return { false, nullptr };
        if (mode == kWriteAppend)
            fseek(f, 0, SEEK_END);
        return { true, new H{ f } };
    }
    long reads = 0, readFails = -1; // the read that fails (-1: none)
    int32_t readFile(void* b, size_t n, FileHandle h) override
    {
        if (reads++ == readFails)
            return -1;
        return fread(b, 1, n, static_cast<H*>(h)->f);
    }
    int32_t writeFile(const void* b, size_t n, FileHandle h) override
    {
        const bool ok = change();
        if (!ok && ops - 1 != stopAt)
            return -1;
        const size_t w = ok ? n : n / 2; // the change the power stops: half written
        fwrite(b, 1, w, static_cast<H*>(h)->f);
        return ok ? static_cast<int32_t>(n) : -1;
    }
    bool seekFile(uint32_t pos, FileHandle h) override { return fseek(static_cast<H*>(h)->f, pos, SEEK_SET) == 0; }
    void closeFile(FileHandle h, bool) override
    {
        fclose(static_cast<H*>(h)->f);
        delete static_cast<H*>(h);
    }
    void listDirContents(const char* dir, DirContentType, std::function<bool(const char*)> filter, char* names,
                         int namesSize, int, int& count, char** list) override
    {
        DIR* d = opendir(P(dir).c_str());
        int n = 0, used = 0;
        if (d)
        {
            while (dirent* e = readdir(d))
            {
                if (e->d_name[0] == '.' || e->d_type != DT_REG || (filter && !filter(e->d_name)) || n >= count)
                    continue;
                const int len = std::strlen(e->d_name) + 1;
                if (used + len > namesSize)
                    break;
                std::memcpy(names + used, e->d_name, len);
                list[n++] = names + used;
                used += len;
            }
            closedir(d);
        }
        count = n;
    }
    // the rest are not used by CraftyBanks
    bool isSdCardInserted() override { return true; }
    void setMountEventCallback(CardStateChangeCallback) override {}
    bool remount() override { return {}; }
    bool removeDirWithFiles(const char*) override { return {}; }
    bool removeOnlyDirFiles(const char*) override { return {}; }
    bool isSameData(const char*, const char*) override { return false; }
    bool dropName(const char*) override { return false; }
    bool getFreeSpace(uint64_t&, uint32_t&) override { return false; }
    size_t getFileAvailable(FileHandle) override { return {}; }
    bool seekFileCur(int, FileHandle) override { return {}; }
    void endFile(FileHandle) override {}
    bool isFileOpen(FileHandle) override { return {}; }
    bool enableFastSeek(FileHandle, uint32_t*, uint32_t, uint32_t*, uint32_t*) override { return {}; }
    bool readSectorsAsync(uint8_t*, uint32_t, uint32_t) override { return {}; }
    bool pollAsyncRead(bool*) override { return {}; }
    bool waitAsyncRead() override { return {}; }
    bool isAsyncReadBusy() override { return {}; }
    int createInstrumentsList(const char*, char**, uint8_t, uint32_t*) override { return {}; }
    int countContainedFiles(const char*) override { return {}; }
    int createFilesList(const char*, uint16_t, char**, uint16_t, uint16_t, enListFileFilter, uint16_t, uint16_t,
                        enListFileFilter, uint32_t*) override
    {
        return {};
    }
    int readNbFiles(const char*) override { return {}; }
    DIR* nes = nullptr;
    bool nesDir_open(const char* p) override { return (nes = opendir(P(p).c_str())) != nullptr; }
    bool nesDir_readItem(char* name, uint8_t* isDir, uint8_t* hid, uint32_t* size) override
    {
        dirent* e = readdir(nes);
        if (!e)
            return false;
        std::strcpy(name, e->d_name);
        *isDir = e->d_type == DT_DIR;
        *hid = e->d_name[0] == '.';
        *size = 0;
        return true;
    }
    void nesDir_close() override { closedir(nes); }
    DIR* scan = nullptr;
    long scanned = 0, scanFails = -1; // the folder entry whose read fails (-1: none)
    int openScans = 0;
    bool scanDir_open(const char* p) override
    {
        scanDir_close();
        scan = opendir(P(p).c_str());
        openScans += scan != nullptr;
        return scan != nullptr;
    }
    DirRead scanDir_next(char* name, bool& isDir, bool& isHidden) override
    {
        if (!scan || scanned++ == scanFails)
            return DirRead::kError;
        dirent* e = readdir(scan);
        if (!e)
            return DirRead::kEnd;
        std::strcpy(name, e->d_name);
        isDir = e->d_type == DT_DIR;
        isHidden = e->d_name[0] == '.';
        return DirRead::kItem;
    }
    void scanDir_close() override
    {
        if (scan)
        {
            closedir(scan);
            openScans--;
        }
        scan = nullptr;
    }
};
