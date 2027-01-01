#include "config.h"
#ifdef FEATURE_SYNTH
#include "PluginParts.h"

#include "fileManager/FileRecovery.h"

#include <cstdio>
#include <cstring>

namespace twpsyn
{
static constexpr char kId[4] = { 'T', 'W', 'P', 'L' };
static constexpr uint32_t kVersion = 2; // 2: bytes, mark

static bool pathOf(char* to, int size, const char* folder, const char* name)
{
    const int n = snprintf(to, size, "%s/%s", folder, name);
    return n > 0 && n < size;
}

uint32_t PluginParts::sumOf(const Data& d)
{
    uint32_t h = 2166136261u;
    const uint8_t* b = reinterpret_cast<const uint8_t*>(&d);
    for (size_t i = 0; i < offsetof(Data, sum); i++)
        h = (h ^ b[i]) * 16777619u;
    return h;
}

bool PluginParts::markOf(FileSystem* fs, const char* path, uint32_t& bytes, uint32_t& mark)
{
    auto [isOpen, h] = fs->openFile(path, FileSystem::FileOpenMode::kRead);
    if (!isOpen)
        return false;
    bytes = static_cast<uint32_t>(fs->getFileSize(h));
    mark = 2166136261u;
    uint8_t b[512];
    uint32_t left = bytes;
    bool ok = bytes > 0;
    while (ok && left > 0)
    {
        const uint32_t n = left < sizeof(b) ? left : sizeof(b);
        ok = fs->readFile(b, n, h) == static_cast<int32_t>(n);
        for (uint32_t i = 0; i < n; i++)
            mark = (mark ^ b[i]) * 16777619u;
        left -= n;
    }
    fs->closeFile(h);
    return ok;
}

PluginParts::Fit PluginParts::locate(FileSystem* fs, int part, char* path, int size) const
{
    if (data.file[part][0] == '\0')
        return Fit::kNone;
    bool other = false;
    for (const char* folder : { kFolder, kOldFolder })
    {
        uint32_t bytes, mark;
        if (!pathOf(path, size, folder, data.file[part]) || !fs->exists(path) || !markOf(fs, path, bytes, mark))
            continue;
        if (data.bytes[part] == 0 || (bytes == data.bytes[part] && mark == data.mark[part]))
            return Fit::kSame;
        other = true;
    }
    return other && find(fs, data.file[part], path, size) ? Fit::kOther : Fit::kMissing;
}

void PluginParts::set(int part, const char* fileName, const char* code, FileSystem* fs, const char* path)
{
    data.bytes[part] = data.mark[part] = 0;
    if (path != nullptr && !markOf(fs, path, data.bytes[part], data.mark[part]))
        data.bytes[part] = data.mark[part] = 0;
    memset(data.file[part], 0, sizeof(data.file[part]));
    memset(data.code[part], 0, sizeof(data.code[part]));
    snprintf(data.file[part], sizeof(data.file[part]), "%s", fileName);
    snprintf(data.code[part], sizeof(data.code[part]), "%s", code);
}

bool PluginParts::any() const
{
    for (const auto& f : data.file)
        if (f[0] != '\0')
            return true;
    return false;
}

void PluginParts::read(FileSystem* fs, const char* projectFolder)
{
    data = {};
    damaged = false;
    char path[kMaxFilePathLen + 1];
    if (!pathOf(path, sizeof(path), projectFolder, kFile) || !fs->exists(path))
        return;
    auto [isOpen, handle] = fs->openFile(path, FileSystem::FileOpenMode::kRead);
    damaged = true;
    if (!isOpen)
        return;
    Data d{};
    const bool ok = fs->readFile(&d, sizeof(d), handle) == static_cast<int32_t>(sizeof(d));
    fs->closeFile(handle);
    if (!ok || memcmp(d.id, kId, sizeof(kId)) != 0 || d.version != kVersion || d.sum != sumOf(d))
        return;
    for (int i = 0; i < kParts; i++)
    {
        d.file[i][sizeof(d.file[i]) - 1] = '\0';
        d.code[i][sizeof(d.code[i]) - 1] = '\0';
        if (strpbrk(d.file[i], "/\\:") != nullptr) // a name only
            d.file[i][0] = '\0';
    }
    data = d;
    damaged = false;
}

bool PluginParts::write(FileSystem* fs, const char* projectFolder) const
{
    char path[kMaxFilePathLen + 1];
    if (!pathOf(path, sizeof(path), projectFolder, kFile))
        return false;
    if (!any())
        return !fs->exists(path) || fs->remove(path);
    Data d = data;
    memcpy(d.id, kId, sizeof(kId));
    d.version = kVersion;
    d.sum = sumOf(d);
    const bool ok = FileRecovery::replaceFile(fs, path, &d, sizeof(d));
    FileRecovery::finish(fs);
    return ok;
}

void PluginParts::copy(FileSystem* fs, const char* fromFolder, const char* toFolder)
{
    PluginParts p;
    p.read(fs, fromFolder);
    if (p.damaged) // as it is: nobody knows better
    {
        char from[kMaxFilePathLen + 1], to[kMaxFilePathLen + 1];
        uint8_t b[sizeof(Data)];
        if (!pathOf(from, sizeof(from), fromFolder, kFile) || !pathOf(to, sizeof(to), toFolder, kFile))
            return;
        auto [isOpen, h] = fs->openFile(from, FileSystem::FileOpenMode::kRead);
        const int32_t n = isOpen ? fs->readFile(b, sizeof(b), h) : 0;
        if (isOpen)
            fs->closeFile(h);
        if (n > 0)
            FileRecovery::replaceFile(fs, to, b, n);
        FileRecovery::finish(fs);
        return;
    }
    p.write(fs, toFolder); // also removes one that is left from an earlier save
}

bool PluginParts::find(FileSystem* fs, const char* fileName, char* path, int size)
{
    for (const char* folder : { kFolder, kOldFolder })
        if (pathOf(path, size, folder, fileName) && fs->exists(path))
            return true;
    return false;
}

// ---- PluginTrial

static uint32_t hashOf(const void* data, size_t size)
{
    uint32_t h = 2166136261u;
    for (const uint8_t* b = static_cast<const uint8_t*>(data); size > 0; size--)
        h = (h ^ *b++) * 16777619u;
    return h;
}

uint32_t PluginTrial::of(const char* name)
{
    const uint32_t h = hashOf(name, strlen(name));
    return h != 0 ? h : 1;
}

void PluginTrial::load(FileSystem* fs)
{
    if (loaded)
        return;
    loaded = true;
    testCard = fs->exists(kTestFile);
    data = {};
    if (!fs->exists(kFile))
        return;
    auto [isOpen, h] = fs->openFile(kFile, FileSystem::FileOpenMode::kRead);
    if (!isOpen)
        return;
    Data d{};
    const bool ok = fs->readFile(&d, sizeof(d), h) == static_cast<int32_t>(sizeof(d));
    fs->closeFile(h);
    if (!ok || memcmp(d.id, "TWTR", 4) != 0 || d.version != 1 || d.sum != hashOf(&d, offsetof(Data, sum)))
        return;
    data = d;
    bool found = false;
    for (uint32_t& t : data.trying) // the last start ended with it
    {
        if (t == 0)
            continue;
        found = true;
        bool there = false;
        for (const uint32_t x : data.held)
            there |= x == t;
        if (!there)
        {
            data.held[2] = data.held[1];
            data.held[1] = data.held[0];
            data.held[0] = t;
        }
        t = 0;
    }
    if (found)
        write(fs);
}

bool PluginTrial::write(FileSystem* fs) const
{
    Data d = data;
    bool any = false;
    for (int i = 0; i < kParts; i++)
        any |= d.held[i] != 0 || d.trying[i] != 0;
    if (!any)
        return !fs->exists(kFile) || fs->remove(kFile);
    memcpy(d.id, "TWTR", 4);
    d.version = 1;
    d.sum = hashOf(&d, offsetof(Data, sum));
    if (!fs->exists(kFolder))
        fs->mkdir(true, kFolder);
    const bool ok = FileRecovery::replaceFile(fs, kFile, &d, sizeof(d));
    FileRecovery::finish(fs);
    return ok;
}

bool PluginTrial::isTestCard(FileSystem* fs)
{
    load(fs);
    return testCard;
}

bool PluginTrial::mayLoad(FileSystem* fs, const char* name)
{
    load(fs);
    for (const uint32_t h : data.held)
        if (h == of(name))
            return false;
    return true;
}

bool PluginTrial::begin(FileSystem* fs, const char* name)
{
    load(fs);
    const uint32_t h = of(name);
    started = false; // the time begins again
    for (const uint32_t t : data.trying)
        if (t == h)
            return true;
    for (uint32_t& t : data.trying)
        if (t == 0)
        {
            t = h;
            if (write(fs))
                return true;
            t = 0;
            return false;
        }
    return true; // three others are on trial: they stand for this start as well
}

void PluginTrial::allow(FileSystem* fs, const char* name)
{
    load(fs);
    for (uint32_t& h : data.held)
        if (h == of(name))
        {
            h = 0;
            write(fs);
        }
}

void PluginTrial::update(FileSystem* fs, uint32_t now)
{
    bool any = false;
    for (const uint32_t t : data.trying)
        any |= t != 0;
    if (!any)
        return;
    if (!started)
    {
        started = true;
        since = now;
    }
    if (now - since < kTrialMs)
        return;
    const Data was = data;
    for (uint32_t& t : data.trying)
        t = 0;
    if (!write(fs)) // later again
    {
        data = was;
        started = false;
    }
}
} // namespace twpsyn
#endif
