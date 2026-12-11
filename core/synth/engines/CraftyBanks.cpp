// Twisted (Phase 2, TWP-F02): CRAFTY preset banks on the SD card (CraftyBanks.h).
#include "config.h"
#ifdef FEATURE_SYNTH

#include "CraftyBanks.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace crafty_banks
{
namespace
{
constexpr char kMagic[4] = { 'T', 'W', 'C', 'B' };
constexpr int kPath = 200;

void suffixed(char* out, const char* path, const char* suffix)
{
    snprintf(out, kPath, "%s%s", path, suffix);
}

bool entryOk(const Entry& e)
{
    if (e.patch.magic != CR_PATCH_MAGIC || e.patch.ver != CR_PATCH_VER || e.base >= CR_NFACTORY)
        return false;
    cr_patch_t p = e.patch;
    if (cr_patch_check(&p) != 0)
        return false;
    return std::memcmp(&p, &e.patch, sizeof p) == 0; // nothing out of range (check clamps silently)
}

bool headerOk(const Header& h)
{
    return std::memcmp(h.magic, kMagic, 4) == 0 && h.version == kVersion && h.headerBytes == kHeaderBytes &&
           h.entryBytes == kEntryBytes && h.count <= kMaxEntries;
}

struct File // an open file, closed on scope exit
{
    FileSystem* fs;
    FileSystem::FileHandle fh = nullptr;
    bool open = false;
    File(FileSystem* f, const char* path, FileSystem::FileOpenMode mode) : fs(f)
    {
        auto [ok, h] = fs->openFile(path, mode);
        open = ok;
        fh = h;
    }
    ~File()
    {
        if (open)
            fs->closeFile(fh);
    }
    bool read(void* p, uint32_t n) { return fs->readFile(p, n, fh) == static_cast<int32_t>(n); }
    bool write(const void* p, uint32_t n) { return fs->writeFile(p, n, fh) == static_cast<int32_t>(n); }
};

uint32_t freshId(uint32_t seed)
{
    static uint32_t s = 0;
    if (s == 0)
        s = seed | 1u;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}
} // namespace

const char* statusText(Status s)
{
    switch (s)
    {
        case Status::kOk: return "OK";
        case Status::kMissing: return "Bank not found";
        case Status::kBadSize: return "Bank damaged (size)";
        case Status::kBadHeader: return "Not a CRAFTY bank";
        case Status::kBadCrc: return "Bank damaged (check failed)";
        case Status::kBadEntry: return "Bank has a damaged preset";
        case Status::kIoError: return "SD card error";
        case Status::kFull: return "Bank is full";
    }
    return "?";
}

uint32_t crc32(const void* data, uint32_t len, uint32_t crc)
{
    const uint8_t* p = static_cast<const uint8_t*>(data);
    crc = ~crc;
    for (uint32_t i = 0; i < len; i++)
    {
        crc ^= p[i];
        for (int k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

Status check(FileSystem* fs, const char* path, Header* header)
{
    if (!fs->exists(path))
        return Status::kMissing;
    File f(fs, path, FileSystem::kRead);
    if (!f.open)
        return Status::kIoError;
    Header h;
    const size_t size = fs->getFileSize(f.fh);
    if (size < kHeaderBytes || !f.read(&h, sizeof h))
        return Status::kBadSize;
    if (!headerOk(h))
        return Status::kBadHeader;
    if (size != static_cast<size_t>(kHeaderBytes) + static_cast<size_t>(h.count) * kEntryBytes)
        return Status::kBadSize;
    uint32_t crc = 0;
    bool entriesOk = true;
    for (int i = 0; i < h.count; i++)
    {
        Entry e;
        if (!f.read(&e, sizeof e))
            return Status::kIoError;
        crc = crc32(&e, sizeof e, crc);
        entriesOk = entriesOk && entryOk(e);
    }
    if (crc != h.crc) // damage: the CRC says so first
        return Status::kBadCrc;
    if (!entriesOk) // a bank written wrongly
        return Status::kBadEntry;
    if (header)
        *header = h;
    return Status::kOk;
}

Status readEntry(FileSystem* fs, const char* path, int index, Entry& out)
{
    File f(fs, path, FileSystem::kRead);
    if (!f.open)
        return Status::kMissing;
    Header h;
    if (!f.read(&h, sizeof h) || !headerOk(h))
        return Status::kBadHeader;
    if (index < 0 || index >= h.count)
        return Status::kBadSize;
    if (!fs->seekFile(kHeaderBytes + static_cast<uint32_t>(index) * kEntryBytes, f.fh) || !f.read(&out, sizeof out))
        return Status::kIoError;
    return entryOk(out) ? Status::kOk : Status::kBadEntry;
}

int findEntry(FileSystem* fs, const char* path, bool (*match)(const Entry&, const void* ctx), const void* ctx)
{
    File f(fs, path, FileSystem::kRead);
    if (!f.open)
        return -1;
    Header h;
    if (!f.read(&h, sizeof h) || !headerOk(h))
        return -1;
    for (int i = 0; i < h.count; i++)
    {
        Entry e;
        if (!f.read(&e, sizeof e))
            return -1;
        if (entryOk(e) && match(e, ctx))
            return i;
    }
    return -1;
}

int readNames(FileSystem* fs, const char* path, int first, int max, char (*names)[13])
{
    File f(fs, path, FileSystem::kRead);
    if (!f.open)
        return 0;
    Header h;
    if (!f.read(&h, sizeof h) || !headerOk(h) || first >= h.count)
        return 0;
    if (!fs->seekFile(kHeaderBytes + static_cast<uint32_t>(first) * kEntryBytes, f.fh))
        return 0;
    int n = 0;
    for (int i = first; i < h.count && n < max; i++, n++)
    {
        Entry e;
        if (!f.read(&e, sizeof e))
            break;
        for (int c = 0; c < 12; c++)
        {
            const char ch = e.patch.name[c];
            names[n][c] = ch == 0 ? 0 : (ch >= 32 && ch < 127 ? ch : '?');
        }
        names[n][12] = 0;
        if (names[n][0] == 0)
            std::snprintf(names[n], 13, "PRESET %d", (i + 1) % 10000);
    }
    return n;
}

void recover(FileSystem* fs, const char* path)
{
    char tmp[kPath], bak[kPath];
    suffixed(tmp, path, ".tmp");
    suffixed(bak, path, ".bak");
    if (fs->exists(tmp)) // an unfinished or unchecked new bank
        fs->remove(tmp);
    if (fs->exists(bak))
    {
        if (!fs->exists(path) || check(fs, path, nullptr) != Status::kOk)
        {
            if (fs->exists(path))
                fs->remove(path);
            fs->rename(bak, path); // the write stopped after the old bank was moved aside: it comes back
        }
        else
        {
            fs->remove(bak); // the new bank is in place and good
        }
    }
}

void makeFolders(FileSystem* fs)
{
    for (const char* d : { "/Crafty", kRoot, kLibraryDir, kUserDir, kExportDir })
        if (!fs->exists(d))
            fs->mkdir(0, d);
}

namespace
{
// the new bank `entries of from` (+ `extra`) to <path>.tmp, read back and checked, then put in place
Status replace(FileSystem* fs, const char* path, const char* bankName, uint32_t bankId, const char* from,
               int fromCount, const Entry* extra)
{
    char tmp[kPath], bak[kPath];
    suffixed(tmp, path, ".tmp");
    suffixed(bak, path, ".bak");
    // the CRC first (one read of the old entries), then the file
    uint32_t crc = 0;
    if (from && fromCount > 0)
    {
        File f(fs, from, FileSystem::kRead);
        if (!f.open || !fs->seekFile(kHeaderBytes, f.fh))
            return Status::kIoError;
        for (int i = 0; i < fromCount; i++)
        {
            Entry e;
            if (!f.read(&e, sizeof e))
                return Status::kIoError;
            crc = crc32(&e, sizeof e, crc);
        }
    }
    if (extra)
        crc = crc32(extra, sizeof *extra, crc);
    Header h{};
    std::memcpy(h.magic, kMagic, 4);
    h.version = kVersion;
    h.headerBytes = kHeaderBytes;
    h.entryBytes = kEntryBytes;
    h.count = static_cast<uint16_t>(fromCount + (extra ? 1 : 0));
    h.bankId = bankId;
    std::strncpy(h.name, bankName, sizeof h.name - 1);
    h.crc = crc;
    if (fs->exists(tmp))
        fs->remove(tmp);
    {
        File out(fs, tmp, FileSystem::kWriteCreateNew);
        if (!out.open || !out.write(&h, sizeof h))
            return Status::kIoError;
        if (from && fromCount > 0)
        {
            File in(fs, from, FileSystem::kRead);
            if (!in.open || !fs->seekFile(kHeaderBytes, in.fh))
                return Status::kIoError;
            for (int i = 0; i < fromCount; i++)
            {
                Entry e;
                if (!in.read(&e, sizeof e) || !out.write(&e, sizeof e))
                    return Status::kIoError;
            }
        }
        if (extra && !out.write(extra, sizeof *extra))
            return Status::kIoError;
    }
    const Status s = check(fs, tmp, nullptr); // read back: only a good bank replaces the old one
    if (s != Status::kOk)
    {
        fs->remove(tmp);
        return s;
    }
    const bool had = fs->exists(path);
    if (had && !fs->rename(path, bak))
    {
        fs->remove(tmp);
        return Status::kIoError;
    }
    if (!fs->rename(tmp, path))
    {
        if (had)
            fs->rename(bak, path);
        return Status::kIoError;
    }
    if (had)
        fs->remove(bak);
    return Status::kOk;
}
} // namespace

Status append(FileSystem* fs, const char* path, const char* bankName, Entry& entry, uint32_t seed)
{
    makeFolders(fs);
    recover(fs, path);
    Header h{};
    int count = 0;
    uint32_t bankId = 0;
    if (fs->exists(path))
    {
        const Status s = check(fs, path, &h);
        if (s != Status::kOk)
            return s; // a damaged bank is never written over
        count = h.count;
        bankId = h.bankId;
    }
    if (count >= kMaxEntries)
        return Status::kFull;
    if (bankId == 0)
        bankId = freshId(seed);
    // a fresh id, not the library's and not used in this bank
    for (int tries = 0; tries < 64; tries++)
    {
        entry.id = freshId(seed);
        if ((entry.id & 0xFFFF0000u) == kLibraryIdBase || entry.id == 0)
            continue;
        bool used = false;
        if (count)
        {
            File f(fs, path, FileSystem::kRead);
            if (!f.open || !fs->seekFile(kHeaderBytes, f.fh))
                return Status::kIoError;
            for (int i = 0; i < count && !used; i++)
            {
                Entry e;
                if (!f.read(&e, sizeof e))
                    return Status::kIoError;
                used = e.id == entry.id;
            }
        }
        if (!used)
            break;
    }
    if (!entryOk(entry))
        return Status::kBadEntry;
    return replace(fs, path, count ? h.name : bankName, bankId, count ? path : nullptr, count, &entry);
}

Status writeOne(FileSystem* fs, const char* path, const char* bankName, const Entry& entry)
{
    makeFolders(fs);
    recover(fs, path);
    if (!entryOk(entry))
        return Status::kBadEntry;
    return replace(fs, path, bankName, entry.id, nullptr, 0, &entry);
}

Status copyBank(FileSystem* fs, const char* from, const char* to)
{
    makeFolders(fs);
    Header h;
    const Status s = check(fs, from, &h);
    if (s != Status::kOk)
        return s;
    recover(fs, to);
    return replace(fs, to, h.name, h.bankId, from, h.count, nullptr);
}

int listBanks(FileSystem* fs, const char* folder, char* pathBuffer, int pathBufferSize, char** paths, int max)
{
    if (!fs->exists(folder))
        return 0;
    // the names first (into the end of the buffer), then the full paths (from its start)
    const int namesSize = pathBufferSize / 2;
    char* names = pathBuffer + pathBufferSize - namesSize;
    int count = max;
    if (count <= 0)
        return 0;
    fs->listDirContents(
      folder,
      FileSystem::kFiles,
      [](const char* name)
      {
          const size_t n = std::strlen(name);
          return n > 7 && std::strcmp(name + n - 7, ".crbank") == 0;
      },
      names,
      namesSize,
      80,
      count,
      paths);
    count = std::min(count, max);
    std::sort(paths, paths + count, [](const char* a, const char* b) { return std::strcmp(a, b) < 0; });
    char* w = pathBuffer;
    for (int i = 0; i < count; i++)
    {
        const int room = static_cast<int>(names - w);
        const int len = std::snprintf(w, static_cast<size_t>(room), "%s/%s", folder, paths[i]);
        if (len < 0 || len >= room)
        {
            count = i;
            break;
        }
        paths[i] = w;
        w += len + 1;
    }
    return count;
}

} // namespace crafty_banks
#endif
