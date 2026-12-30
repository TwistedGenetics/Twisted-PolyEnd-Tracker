#include "config.h"
#ifdef FEATURE_SYNTH
#include "PluginParts.h"

#include "fileManager/FileRecovery.h"

#include <cstdio>
#include <cstring>

namespace twpsyn
{
static constexpr char kId[4] = { 'T', 'W', 'P', 'L' };
static constexpr uint32_t kVersion = 1;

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

void PluginParts::set(int part, const char* fileName, const char* code)
{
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
    char path[kMaxFilePathLen + 1];
    if (!pathOf(path, sizeof(path), projectFolder, kFile) || !fs->exists(path))
        return;
    auto [isOpen, handle] = fs->openFile(path, FileSystem::FileOpenMode::kRead);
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
    p.write(fs, toFolder); // also removes one that is left from an earlier save
}

bool PluginParts::find(FileSystem* fs, const char* fileName, char* path, int size)
{
    for (const char* folder : { kFolder, kOldFolder })
        if (pathOf(path, size, folder, fileName) && fs->exists(path))
            return true;
    return false;
}
} // namespace twpsyn
#endif
