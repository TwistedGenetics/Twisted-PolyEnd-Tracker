#include "FileRecovery.h"

#include "util_string.h"

#include <cstdio>
#include <cstddef>
#include <cstring>
#include <strings.h>

namespace FileRecovery
{
namespace
{
struct Record
{
    char id[4];
    uint8_t version;
    uint8_t step;
    uint8_t fresh; // there was nothing under the target's name
    uint8_t spare;
    uint32_t sum;
    char target[kMaxFilePathLen + 1];
    char source[kMaxFilePathLen + 1];
};
constexpr char kId[4] = { 'T', 'W', 'F', 'O' };
constexpr uint8_t kVersion = 1;
bool inStep = false;
bool leftover = false; // something could not be deleted: its record stays until recover()

uint32_t sumOf(const Record& r)
{
    uint32_t h = 2166136261u;
    auto add = [&h](const void* p, size_t n)
    {
        for (const uint8_t* b = static_cast<const uint8_t*>(p); n > 0; n--)
            h = (h ^ *b++) * 16777619u;
    };
    add(&r, offsetof(Record, sum));
    add(r.target, sizeof(r.target));
    add(r.source, sizeof(r.source));
    return h;
}

bool write(FileSystem* fs, Record& r)
{
    r.sum = sumOf(r);
    auto [open, file] = fs->openFile(kJournal, FileSystem::kWriteOpen);
    if (!open)
        return false;
    const bool ok = fs->writeFile(&r, sizeof(r), file) == static_cast<int32_t>(sizeof(r));
    fs->closeFile(file);
    return ok;
}

bool removeAny(FileSystem* fs, const char* path)
{
    if (!fs->exists(path))
        return true;
    if (fs->nesDir_open(path))
    {
        fs->nesDir_close();
        return fs->removeDirWithFiles(path);
    }
    return fs->remove(path);
}

const char* nameOf(const char* path)
{
    const char* slash = strrchr(path, '/');
    return slash != nullptr ? slash + 1 : path;
}

// A long name takes several directory entries. Cut while they are removed, the short name (KICKDR~1.WAV) can be left,
// on data that has another name by then
void dropStrayNames(FileSystem* fs, const char* beside, const char* const* known, int count)
{
    for (bool found = true; found;)
    {
        found = false;
        char dir[kMaxFilePathLen + 1];
        besideTarget(beside, "", dir);
        const size_t n = strlen(dir);
        if (n > 0)
            dir[n - 1] = '\0'; // the '/'
        for (uint32_t index = 0; !found; index++)
        {
            // The library reads one folder at a time, and isSameData() must not run in between
            char name[kMaxFilePathLen + 1];
            uint8_t isDir, isHidden;
            uint32_t size, at = 0;
            bool there = fs->nesDir_open(dir);
            while (there && (there = fs->nesDir_readItem(name, &isDir, &isHidden, &size)) && at < index)
                at++;
            fs->nesDir_close();
            if (!there)
                break;
            if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0 || strchr(name, '~') == nullptr)
                continue;
            char path[kMaxFilePathLen + 1];
            if (!besideTarget(beside, name, path))
                continue;
            bool isKnown = false;
            for (int i = 0; i < count; i++)
                isKnown |= strcasecmp(path, known[i]) == 0;
            for (int i = 0; i < count && !isKnown && !found; i++)
                if (known[i][0] != '\0' && fs->isSameData(path, known[i]))
                    found = fs->dropName(path); // then from the start: the folder has changed
        }
    }
}
} // namespace

bool besideTarget(const char* target, const char* name, char* out)
{
    const int dir = static_cast<int>(nameOf(target) - target);
    const int n = snprintf(out, kMaxFilePathLen + 1, "%.*s%s", dir, target, name);
    return n >= 0 && n <= kMaxFilePathLen;
}

bool begin(FileSystem* fs, Step step, const char* target, const char* source)
{
    char part[kMaxFilePathLen + 1], old[kMaxFilePathLen + 1];
    if (!besideTarget(target, kPartName, part) || !besideTarget(target, kOldName, old) ||
        (source != nullptr && strlen(source) > kMaxFilePathLen))
        return false;
    // Not ours: a step that failed while the card was failing. Never a user's name
    if (!removeAny(fs, part) || !removeAny(fs, old))
        return false;
    if (leftover)
        recover(fs);
    Record r{};
    memcpy(r.id, kId, sizeof(r.id));
    r.version = kVersion;
    r.step = static_cast<uint8_t>(step);
    r.fresh = !fs->exists(target);
    polystrncpy(r.target, target, sizeof(r.target));
    polystrncpy(r.source, source != nullptr ? source : "", sizeof(r.source));
    inStep = write(fs, r);
    return inStep;
}

void end(FileSystem* fs, bool clean)
{
    inStep = false;
    leftover |= !clean;
    if (leftover)
        return;
    Record r{};
    write(fs, r);
}

void finish(FileSystem* fs)
{
    const bool open = inStep || leftover;
    inStep = false;
    if (!open && fs->exists(kJournal))
        fs->remove(kJournal);
}

bool takePlace(FileSystem* fs, const char* from, const char* target)
{
    if (!fs->exists(target))
        return fs->rename(from, target);
    char old[kMaxFilePathLen + 1];
    if (!besideTarget(target, kOldName, old) || !fs->rename(target, old))
        return false;
    if (!fs->rename(from, target))
    {
        fs->rename(old, target);
        return false;
    }
    leftover = !fs->remove(old);
    return true;
}

bool replaceFile(FileSystem* fs, const char* path, const void* data, size_t bytes)
{
    // Inside a folder that is being copied there is no need for a second name: after a power cut that folder goes as a whole
    const bool inside = inStep;
    char part[kMaxFilePathLen + 1];
    if (inside)
        polystrncpy(part, path, sizeof(part));
    else if (!besideTarget(path, kPartName, part) || !begin(fs, Step::kCopy, path))
        return false;
    if (inside && !fs->remove(part))
        return false;
    bool ok = false;
    if (auto [open, file] = fs->openFile(part, FileSystem::kWriteCreateNew); open)
    {
        ok = fs->writeFile(data, bytes, file) == static_cast<int32_t>(bytes);
        fs->closeFile(file);
        ok = ok && fs->getFileSize(part) == bytes && (inside || takePlace(fs, part, path));
        if (!ok)
            fs->remove(part);
    }
    if (!inside)
        end(fs, !fs->exists(part));
    return ok;
}

bool recover(FileSystem* fs)
{
    inStep = leftover = false;
    if (!fs->exists(kJournal))
        return false;
    Record r{};
    bool valid = false;
    if (auto [open, file] = fs->openFile(kJournal); open)
    {
        valid = fs->readFile(&r, sizeof(r), file) == static_cast<int32_t>(sizeof(r));
        fs->closeFile(file);
    }
    const Step step = static_cast<Step>(r.step);
    // Half written, or empty: no step had begun
    valid = valid && memcmp(r.id, kId, sizeof(kId)) == 0 && r.version == kVersion && r.sum == sumOf(r) &&
            r.target[0] != '\0' && r.target[kMaxFilePathLen] == '\0' && r.source[kMaxFilePathLen] == '\0' &&
            (step == Step::kCopy || step == Step::kDelete || (step == Step::kMove && r.source[0] != '\0'));
    if (!valid)
    {
        finish(fs);
        return false;
    }

    char old[kMaxFilePathLen + 1] = "", from[kMaxFilePathLen + 1] = "";
    if (!besideTarget(r.target, kOldName, old))
        return false;
    if (step == Step::kMove)
        polystrncpy(from, r.source, sizeof(from));
    else if (step == Step::kCopy && !besideTarget(r.target, kPartName, from))
        return false;

    // First every second name of the same data, before anything is deleted
    const char* const known[] = { r.target, old, from };
    dropStrayNames(fs, r.target, known, 3);
    if (step == Step::kMove)
        dropStrayNames(fs, from, known, 3);

    if (step == Step::kDelete)
    {
        if (fs->isSameData(r.target, old))
            fs->dropName(r.target);
        leftover = !removeAny(fs, old);
        finish(fs);
        return true;
    }

    bool ok = true;
    if (fs->exists(r.target) && from[0] != '\0' && fs->isSameData(r.target, from))
        ok = fs->dropName(from); // it was there, only its former name was left
    if (fs->exists(old))
    {
        if (fs->exists(r.target) && (fs->isSameData(r.target, old) || fs->exists(from)))
            ok = ok && fs->dropName(r.target); // on its way to "old"; or the new one's name, with no data yet
        ok = ok && (fs->exists(r.target) ? removeAny(fs, old) : fs->rename(old, r.target));
    }
    else if (r.fresh != 0 && fs->exists(r.target) && fs->exists(from))
        ok = ok && fs->dropName(r.target); // a name with no data yet
    if (step == Step::kCopy)
        ok = ok && removeAny(fs, from);
    leftover = !ok; // then again before the next operation, or at the next start
    finish(fs);
    return true;
}
} // namespace FileRecovery
