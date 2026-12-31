// Twisted (TG-156): see Favourites.h. Held in memory as sorted 32-bit marks of "kind name", 4 bytes each.
#include "Favourites.h"

#include "Platform.h"
#include "cr_section_macros.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace
{
constexpr const char* kFile = "/Crafty/Favourites.txt";
constexpr int kLine = 320;

__NOINIT(EXTERNAL_RAM) uint32_t marks[twisted_favourites::kMax];
int used = 0;
bool loaded = false;
bool cut = false; // the last line has no end
uint32_t changes = 0;

uint32_t add(uint32_t h, const char* s)
{
    for (; *s; s++)
    {
        const char c = *s >= 'A' && *s <= 'Z' ? static_cast<char>(*s - 'A' + 'a') : *s;
        h = (h ^ static_cast<uint8_t>(c)) * 16777619u;
    }
    return h;
}
uint32_t markOf(const char* kind, const char* name)
{
    return add(add(add(2166136261u, kind), " "), name);
}
bool put(uint32_t m, bool on)
{
    uint32_t* const end = marks + used;
    uint32_t* const at = std::lower_bound(marks, end, m);
    const bool there = at != end && *at == m;
    if (on == there)
        return true;
    if (on)
    {
        if (used == twisted_favourites::kMax)
            return false;
        std::memmove(at + 1, at, static_cast<size_t>(end - at) * sizeof(*at));
        *at = m;
        used++;
    }
    else
    {
        std::memmove(at, at + 1, static_cast<size_t>(end - at - 1) * sizeof(*at));
        used--;
    }
    return true;
}
} // namespace

namespace twisted_favourites
{
void load(FileSystem* fs)
{
    if (loaded)
        return;
    used = 0;
    cut = false;
    if (fs->exists(kFile))
    {
        auto [isOpen, fh] = fs->openFile(kFile, FileSystem::FileOpenMode::kRead);
        if (!isOpen)
            return;
        char line[kLine];
        char buf[256];
        int len = 0;
        int32_t got;
        auto take = [&]()
        {
            line[len] = 0;
            if (len > 2 && line[len - 1] != '\t' && // cut short, and ended by the next write
                 (line[0] == '+' || line[0] == '-') && line[1] == ' ')
                put(add(2166136261u, line + 2), line[0] == '+');
            len = 0;
        };
        while ((got = fs->readFile(buf, sizeof(buf), fh)) > 0)
            for (int i = 0; i < got; i++)
            {
                cut = buf[i] != '\n' && buf[i] != '\r';
                if (!cut)
                    take();
                else if (len < kLine - 1)
                    line[len++] = buf[i];
            }
        fs->closeFile(fh);
        if (got < 0)
            return;
        // a line without its end is not taken: only part of a name may have been written
    }
    loaded = true;
    changes++;
}

bool has(const char* kind, const char* name)
{
    return used > 0 && std::binary_search(marks, marks + used, markOf(kind, name));
}

Set set(FileSystem* fs, const char* kind, const char* name, bool on)
{
    load(fs);
    if (!loaded)
        return Set::kNotSaved;
    if (has(kind, name) == on)
        return Set::kOk;
    if (on && used == kMax)
        return Set::kFull;
    char line[kLine + 8];
    const int n = std::snprintf(line, sizeof line, "%s%c %s %s\r\n", cut ? "\t\r\n" : "", on ? '+' : '-', kind, name);
    if (n >= kLine)
        return Set::kNotSaved;
    if (!fs->exists("/Crafty"))
        fs->mkdir(0, "/Crafty");
    auto [isOpen, fh] = fs->openFile(kFile, fs->exists(kFile) ? FileSystem::FileOpenMode::kWriteAppend
                                                              : FileSystem::FileOpenMode::kWriteCreateNew);
    if (!isOpen)
        return Set::kNotSaved;
    const bool ok = fs->writeFile(line, n, fh) == n;
    fs->closeFile(fh);
    cut = !ok;
    if (!ok)
        return Set::kNotSaved;
    put(markOf(kind, name), on);
    changes++;
    return Set::kOk;
}

int count()
{
    return used;
}
uint32_t version()
{
    return changes;
}

#ifdef TWISTED_HOST_TEST
void restart()
{
    loaded = false;
    used = 0;
}
#endif
} // namespace twisted_favourites
