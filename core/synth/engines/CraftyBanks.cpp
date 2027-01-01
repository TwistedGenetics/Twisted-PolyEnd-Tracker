// Twisted (Phase 2, TWP-F02): CRAFTY preset banks on the SD card (CraftyBanks.h).
#include "config.h"
#ifdef FEATURE_SYNTH

#include "CraftyBanks.h"
#include "KeepStreaming.h"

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

bool refOk(const TableRef& r)
{
    int len = 0;
    while (len < kTablePath && r.path[len] != 0)
        len++;
    if (len == kTablePath)
        return false;
    for (int i = len; i < kTablePath; i++)
        if (r.path[i] != 0)
            return false;
    for (uint8_t b : r.pad)
        if (b != 0)
            return false;
    if (len == 0)
        return r.bytes == 0 && r.crc == 0;
    for (int i = 0; i < len; i++)
        if (static_cast<uint8_t>(r.path[i]) < 32 || r.path[i] == '\\')
            return false;
    // inside the wavetable folder, always
    return r.bytes > 0 && r.path[0] != '/' && std::strncmp(r.path, "../", 3) != 0 && std::strstr(r.path, "/../") == nullptr;
}

bool headerOk(const Header& h)
{
    return std::memcmp(h.magic, kMagic, 4) == 0 && h.headerBytes == kHeaderBytes && h.count <= kMaxEntries &&
           ((h.version == kVersion && h.entryBytes == kEntryBytes) ||
            (h.version == kVersionTables && h.entryBytes == kEntryBytesTables));
}

struct Record // an entry with its wavetable files, as version 2 stores it; version 1 stores its first 144 bytes
{
    Entry e;
    TableRefs refs;
};
static_assert(sizeof(Record) == kEntryBytesTables, "no gap between them");

bool recordOk(const Record& r)
{
    return entryOk(r.e) && refOk(r.refs.t[0]) && refOk(r.refs.t[1]);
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

bool readRecord(File& f, const Header& h, Record& r)
{
    keepStreaming(); // every preset of a bank is read through here
    if (h.entryBytes < sizeof r)
        std::memset(static_cast<void*>(&r.refs), 0, sizeof r.refs);
    return f.read(&r, h.entryBytes);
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

bool fileMark(FileSystem* fs, const char* path, uint32_t& bytes, uint32_t& crc)
{
    constexpr uint32_t kBlock = 512, kBlocks = 16;
    if (!fs->exists(path))
        return false;
    File f(fs, path, FileSystem::kRead);
    if (!f.open)
        return false;
    bytes = static_cast<uint32_t>(fs->getFileSize(f.fh));
    crc = 0;
    if (bytes == 0)
        return false;
    uint8_t b[kBlock];
    const bool whole = bytes <= kBlock * kBlocks;
    const uint32_t blocks = whole ? (bytes + kBlock - 1) / kBlock : kBlocks;
    for (uint32_t i = 0; i < blocks; i++)
    {
        const uint32_t at = whole ? i * kBlock
                                  : static_cast<uint32_t>(static_cast<uint64_t>(bytes - kBlock) * i / (kBlocks - 1));
        const uint32_t n = std::min(kBlock, bytes - at);
        if (!fs->seekFile(at, f.fh) || !f.read(b, n))
            return false;
        crc = crc32(b, n, crc);
    }
    return true;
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
    if (size != static_cast<size_t>(kHeaderBytes) + static_cast<size_t>(h.count) * h.entryBytes)
        return Status::kBadSize;
    uint32_t crc = 0;
    bool entriesOk = true;
    for (int i = 0; i < h.count; i++)
    {
        Record r;
        if (!readRecord(f, h, r))
            return Status::kIoError;
        crc = crc32(&r, h.entryBytes, crc);
        entriesOk = entriesOk && recordOk(r);
    }
    if (crc != h.crc) // damage: the CRC says so first
        return Status::kBadCrc;
    if (!entriesOk) // a bank written wrongly
        return Status::kBadEntry;
    if (header)
        *header = h;
    return Status::kOk;
}

Status readEntry(FileSystem* fs, const char* path, int index, Entry& out, TableRefs* refs)
{
    File f(fs, path, FileSystem::kRead);
    if (!f.open)
        return Status::kMissing;
    Header h;
    if (!f.read(&h, sizeof h) || !headerOk(h))
        return Status::kBadHeader;
    if (index < 0 || index >= h.count)
        return Status::kBadSize;
    Record r;
    if (!fs->seekFile(kHeaderBytes + static_cast<uint32_t>(index) * h.entryBytes, f.fh) || !readRecord(f, h, r))
        return Status::kIoError;
    out = r.e;
    if (refs)
        *refs = r.refs;
    return recordOk(r) ? Status::kOk : Status::kBadEntry;
}

int findEntry(FileSystem* fs, const char* path, bool (*match)(const Entry&, const TableRefs&, const void* ctx),
              const void* ctx)
{
    File f(fs, path, FileSystem::kRead);
    if (!f.open)
        return -1;
    Header h;
    if (!f.read(&h, sizeof h) || !headerOk(h))
        return -1;
    for (int i = 0; i < h.count; i++)
    {
        Record r;
        if (!readRecord(f, h, r))
            return -1;
        if (!recordOk(r))
            return -1; // a damaged bank
        if (match(r.e, r.refs, ctx))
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
    if (!fs->seekFile(kHeaderBytes + static_cast<uint32_t>(first) * h.entryBytes, f.fh))
        return 0;
    int n = 0;
    for (int i = first; i < h.count && n < max; i++, n++)
    {
        Record r;
        if (!readRecord(f, h, r))
            break;
        const Entry& e = r.e;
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
// the new bank `entries of from` (+ `extra`) to <path>.tmp, read back and checked, then put in place. fromHeader: from's
Status replace(FileSystem* fs, const char* path, const char* bankName, uint32_t bankId, const char* from,
               const Header& fromHeader, const Record* extra)
{
    const int fromCount = from ? fromHeader.count : 0;
    // version 2 only for wavetable files (and for a bank that already is: its copy is the same)
    const bool tables = (from && fromHeader.version == kVersionTables) || (extra && extra->refs.any());
    const uint16_t entryBytes = tables ? kEntryBytesTables : kEntryBytes;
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
            Record r;
            if (!readRecord(f, fromHeader, r))
                return Status::kIoError;
            crc = crc32(&r, entryBytes, crc);
        }
    }
    if (extra)
        crc = crc32(extra, entryBytes, crc);
    Header h{};
    std::memcpy(h.magic, kMagic, 4);
    h.version = tables ? kVersionTables : kVersion;
    h.headerBytes = kHeaderBytes;
    h.entryBytes = entryBytes;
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
                Record r;
                if (!readRecord(in, fromHeader, r) || !out.write(&r, entryBytes))
                    return Status::kIoError;
            }
        }
        if (extra && !out.write(extra, entryBytes))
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

void recordOf(const Entry& entry, const TableRefs* refs, Record& r)
{
    std::memset(static_cast<void*>(&r), 0, sizeof r);
    r.e = entry;
    if (refs)
        r.refs = *refs;
}
} // namespace

Status append(FileSystem* fs, const char* path, const char* bankName, Entry& entry, uint32_t seed, const TableRefs* refs)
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
                Record r;
                if (!readRecord(f, h, r))
                    return Status::kIoError;
                used = r.e.id == entry.id;
            }
        }
        if (!used)
            break;
    }
    Record r;
    recordOf(entry, refs, r);
    if (!recordOk(r))
        return Status::kBadEntry;
    return replace(fs, path, count ? h.name : bankName, bankId, count ? path : nullptr, h, &r);
}

Status writeOne(FileSystem* fs, const char* path, const char* bankName, const Entry& entry, const TableRefs* refs)
{
    makeFolders(fs);
    recover(fs, path);
    Record r;
    recordOf(entry, refs, r);
    if (!recordOk(r))
        return Status::kBadEntry;
    return replace(fs, path, bankName, entry.id, nullptr, Header{}, &r);
}

Status copyBank(FileSystem* fs, const char* from, const char* to)
{
    makeFolders(fs);
    Header h;
    const Status s = check(fs, from, &h);
    if (s != Status::kOk)
        return s;
    recover(fs, to);
    return replace(fs, to, h.name, h.bankId, from, h, nullptr);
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
