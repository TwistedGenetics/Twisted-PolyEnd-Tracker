// Twisted (TWP-074): the wavetable files of a library preset (CraftyTableRefs.h).
#include "config.h"
#ifdef FEATURE_SYNTH

#include "CraftyTableRefs.h"

#include "CraftyTables.h"

#include <cstdio>
#include <cstring>
#include <strings.h>

namespace crafty_library
{
namespace
{
using crafty_banks::TableRef;
constexpr int kMaxProbes = 64; // files of the same name that are looked into, at most

const char* fileName(const char* path)
{
    const char* s = std::strrchr(path, '/');
    return s ? s + 1 : path;
}

bool markOf(FileSystem* fs, int id, uint32_t& bytes, uint32_t& crc)
{
    char full[340];
    twisted_tables::fullPath(id, full, sizeof full);
    return crafty_banks::fileMark(fs, full, bytes, crc);
}
} // namespace

TableFit tableRefOf(FileSystem* fs, int id, TableRef& out)
{
    std::memset(static_cast<void*>(&out), 0, sizeof out);
    if (id <= 0)
        return TableFit::kNone;
    if (!twisted_tables::known())
        return TableFit::kNotRead;
    const char* path = twisted_tables::path(id);
    uint32_t bytes, crc;
    if (path == nullptr || !markOf(fs, id, bytes, crc))
        return TableFit::kMissing;
    if (std::strlen(path) >= sizeof out.path)
        return TableFit::kTooLong;
    std::strncpy(out.path, path, sizeof out.path - 1);
    out.bytes = bytes;
    out.crc = crc;
    return TableFit::kSame;
}

TableFit tableIdOf(FileSystem* fs, const TableRef& ref, int& id)
{
    id = 0;
    if (!ref.used())
        return TableFit::kNone;
    if (!twisted_tables::known())
        return TableFit::kNotRead;
    uint32_t bytes, crc;
    const int there = twisted_tables::idOf(ref.path);
    const bool readable = there != 0 && markOf(fs, there, bytes, crc);
    if (readable && bytes == ref.bytes && crc == ref.crc)
    {
        id = there;
        return TableFit::kSame;
    }
    // moved? a file of the same name with the same content
    const char* name = fileName(ref.path);
    int found = 0, probes = 0;
    for (int i = 1; i <= twisted_tables::total() && found < 2 && probes < kMaxProbes; i++)
    {
        if (i == there || strcasecmp(fileName(twisted_tables::path(i)), name) != 0)
            continue;
        probes++;
        if (markOf(fs, i, bytes, crc) && bytes == ref.bytes && crc == ref.crc && found++ == 0)
            id = i;
    }
    if (found > 0)
        return found == 1 ? TableFit::kMoved : TableFit::kAmbiguous;
    if (!readable)
        return TableFit::kMissing;
    id = there;
    return TableFit::kChanged;
}

bool tableNames(const TableRef& ref, int id)
{
    if (id <= 0 || !ref.used())
        return id <= 0 && !ref.used();
    const char* path = twisted_tables::path(id);
    return path != nullptr && strcasecmp(path, ref.path) == 0;
}
} // namespace crafty_library
#endif
