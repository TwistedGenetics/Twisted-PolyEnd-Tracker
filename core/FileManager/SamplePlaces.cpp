#include "SamplePlaces.h"

#include "Platform.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <tuple>

namespace SamplePlaces
{
namespace
{
constexpr char kFile[] = "Sample Places.txt", kNew[] = "Sample Places.new";

struct Line
{
    bool favourite;
    uint16_t offset;
    char path[kPath];
};

// Calls each(line) for every whole line until it returns false. false: the card can't be read
template <typename Each>
bool forEach(FileSystem* fs, Each each, bool* autoOn = nullptr)
{
    const char* const from = fs->exists(kFile) ? kFile : kNew; // the new one alone: the power went while it was renamed
    if (!fs->exists(from))
        return true;
    auto [open, file] = fs->openFile(from);
    if (!open)
        return false;
    char text[kPath + 16], part[128];
    size_t length = 0;
    bool tooLong = false, more = true;
    int32_t got = 0;
    while (more && (got = fs->readFile(part, sizeof(part), file)) > 0)
    {
        for (int32_t i = 0; i < got && more; i++)
        {
            if (part[i] == '\r')
                continue;
            if (part[i] != '\n')
            {
                if (length + 1 < sizeof(text))
                    text[length++] = part[i];
                else
                    tooLong = true;
                continue;
            }
            text[length] = 0;
            if (autoOn != nullptr && strcmp(text, "A 1 /") == 0)
                *autoOn = true;
            Line line;
            char* path = nullptr;
            const unsigned long offset = length > 4 && text[1] == ' ' ? strtoul(text + 2, &path, 10) : 0;
            if (path != nullptr && !tooLong && (text[0] == 'F' || text[0] == 'R') && offset < 60000 && path[0] == ' ' && path[1] == '/' &&
                strlen(path + 1) < kPath)
            {
                line.favourite = text[0] == 'F';
                line.offset = (uint16_t)offset;
                strcpy(line.path, path + 1);
                more = each(line);
            }
            length = 0;
            tooLong = false;
        }
    }
    fs->closeFile(file);
    return got >= 0;
}

// The file again, without the lines that leave() names, with one more at the end of its kind's or on top of the samples
template <typename Leave>
bool rewrite(FileSystem* fs, Leave leave, const Line* add, const bool* newAuto = nullptr)
{
    bool on = false;
    if (!forEach(fs, [](const Line&) { return true; }, &on))
        return false;
    if (newAuto != nullptr)
        on = *newAuto;
    if (!fs->exists(kFile) && fs->exists(kNew) && !fs->rename(kNew, kFile)) // the only one there is
        return false;
    if (fs->exists(kNew) && !fs->remove(kNew))
        return false;
    auto [open, file] = fs->openFile(kNew, FileSystem::FileOpenMode::kWriteCreateNew);
    if (!open)
        return false;
    bool good = !on || fs->writeFile("A 1 /\n", 6, file) == 6;
    int recent = 0;
    const auto write = [&, &file = file](const Line& line)
    {
        char start[16];
        const int n = snprintf(start, sizeof(start), "%c %u ", line.favourite ? 'F' : 'R', line.offset);
        const int32_t length = (int32_t)strlen(line.path);
        good = good && fs->writeFile(start, n, file) == n && fs->writeFile(line.path, length, file) == length && fs->writeFile("\n", 1, file) == 1;
        recent += !line.favourite;
    };
    for (const bool favourites : { true, false })
    {
        if (add != nullptr && !favourites && !add->favourite)
            write(*add);
        good = forEach(fs,
                       [&](const Line& line)
                       {
                           if (line.favourite == favourites && !leave(line) && (favourites || recent < kRecent))
                               write(line);
                           return good;
                       }) &&
               good;
        if (add != nullptr && favourites && add->favourite)
            write(*add);
    }
    fs->closeFile(file);
    if (!good)
    {
        fs->remove(kNew);
        return false;
    }
    if (fs->exists(kFile) && !fs->remove(kFile))
        return false;
    fs->rename(kNew, kFile); // if not: forEach() reads it under its first name
    return true;
}

bool samePath(const char* a, const char* b)
{
    const auto small = [](char c) { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; };
    while (*a != 0 && small(*a) == small(*b))
        a++, b++;
    return small(*a) == small(*b);
}

bool fill(Line& line, bool favourite, const char* path, uint16_t offset)
{
    if (path[0] != '/' || strlen(path) >= kPath || strpbrk(path, "\r\n") != nullptr)
        return false;
    line.favourite = favourite;
    line.offset = offset;
    strcpy(line.path, path);
    return true;
}
} // namespace

int list(FileSystem* fs, Row* rows)
{
    int count = 0;
    forEach(fs,
            [&](const Line& line)
            {
                Row& row = rows[count++];
                row.favourite = line.favourite;
                const char* name = strrchr(line.path, '/');
                if (!line.favourite)
                    name++;
                if (line.favourite && line.offset > 0)
                    snprintf(row.name, sizeof(row.name), "%.30s (%u...)", name, line.offset + 1u);
                else
                    snprintf(row.name, sizeof(row.name), "%s", name);
                return count < kRows;
            });
    return count;
}

bool get(FileSystem* fs, int row, char* path, uint16_t& offset, bool& favourite)
{
    int at = 0;
    bool found = false;
    forEach(fs,
            [&](const Line& line)
            {
                if (at++ != row)
                    return true;
                strcpy(path, line.path);
                offset = line.offset;
                favourite = line.favourite;
                found = true;
                return false;
            });
    return found;
}

Added addFavourite(FileSystem* fs, const char* folder, uint16_t offset)
{
    Line line;
    if (!fill(line, true, folder, offset))
        return Added::notSaved;
    int count = 0;
    bool there = false;
    if (!forEach(fs,
                 [&](const Line& l)
                 {
                     count += l.favourite;
                     there |= l.favourite && l.offset == offset && samePath(l.path, folder);
                     return true;
                 }))
        return Added::notSaved;
    if (there)
        return Added::already;
    if (count >= kFavourites)
        return Added::full;
    return rewrite(fs, [](const Line&) { return false; }, &line) ? Added::yes : Added::notSaved;
}

bool used(FileSystem* fs, const char* file, uint16_t offset)
{
    Line line;
    if (!fill(line, false, file, offset))
        return false;
    bool first = true, onTop = false;
    forEach(fs,
            [&](const Line& l)
            {
                if (l.favourite)
                    return true;
                onTop = first && l.offset == offset && samePath(l.path, file);
                first = false;
                return false;
            });
    return onTop || rewrite(fs, [&](const Line& l) { return !l.favourite && samePath(l.path, file); }, &line);
}

bool autoPreview(FileSystem* fs)
{
    bool on = false;
    forEach(fs, [](const Line&) { return true; }, &on);
    return on;
}

bool setAutoPreview(FileSystem* fs, bool on)
{
    return autoPreview(fs) == on || rewrite(fs, [](const Line&) { return false; }, nullptr, &on);
}

bool remove(FileSystem* fs, int row)
{
    char path[kPath];
    uint16_t offset;
    bool favourite;
    if (!get(fs, row, path, offset, favourite))
        return false;
    return rewrite(fs, [&](const Line& l) { return l.favourite == favourite && l.offset == offset && strcmp(l.path, path) == 0; }, nullptr);
}
} // namespace SamplePlaces
