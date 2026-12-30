#include "SubfolderList.h"
#include "OneCallBuffer.h"
#include <cstdio>
#include <cstring>
#include <strings.h>

namespace
{
constexpr int kNameBytes = 48; // the longest file name of these lists, with the end

// In the shared block: "visit" gets nothing if it asks for that
struct Work
{
    char* folders[SubfolderList::kMaxFolders];
    char folderNames[SubfolderList::kMaxFolders * (SubfolderList::kMaxFolderName + 1)];
    char* files[SubfolderList::kMaxFiles];
    char fileNames[SubfolderList::kMaxFiles * kNameBytes];
    char folder[96];
    char path[128];
};

bool files(Work& work, FileSystem* fs, const char* folder, const char* ending, int maxName,
           const std::function<bool(const char*, const char*)>& visit)
{
    const size_t endLength = strlen(ending);
    int count = SubfolderList::kMaxFiles;
    fs->listDirContents(
      folder,
      FileSystem::DirContentType::kFiles,
      [ending, endLength](const char* name) {
          const size_t n = strlen(name);
          return n > endLength && strcasecmp(name + n - endLength, ending) == 0;
      },
      work.fileNames,
      sizeof(work.fileNames),
      maxName < kNameBytes ? maxName : kNameBytes,
      count,
      work.files);
    for (int i = 0; i < count; i++)
    {
        const int n = snprintf(work.path, sizeof(work.path), "%s/%s", folder, work.files[i]);
        if (n < 0 || n >= static_cast<int>(sizeof(work.path)))
            continue;
        if (!visit(work.path, work.files[i]))
            return false;
    }
    return true;
}
} // namespace

void SubfolderList::forEach(FileSystem* fs, const char* folder, const char* ending, int maxName,
                            const std::function<bool(const char*, const char*)>& visit)
{
    OneCallUse shared;
    if (!shared)
        return;
    Work& work = *shared.as<Work>();
    if (!files(work, fs, folder, ending, maxName, visit))
        return;
    int count = kMaxFolders;
    fs->listDirContents(
      folder,
      FileSystem::DirContentType::kFolders,
      [](const char* name) { return name[0] != '.'; },
      work.folderNames,
      sizeof(work.folderNames),
      kMaxFolderName + 1, // the list puts a slash before a folder's name
      count,
      work.folders);
    for (int i = 0; i < count; i++)
    {
        const int n = snprintf(work.folder, sizeof(work.folder), "%s%s", folder, work.folders[i]);
        if (n < 0 || n >= static_cast<int>(sizeof(work.folder)))
            continue;
        if (!files(work, fs, work.folder, ending, maxName, visit))
            return;
    }
}
