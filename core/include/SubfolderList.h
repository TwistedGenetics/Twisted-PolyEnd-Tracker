#ifndef SUBFOLDER_LIST_H_
#define SUBFOLDER_LIST_H_

#include "Platform.h"

// Twisted (CE-029): the files with this ending in a folder and in its subfolders (one level), for lists that are filled at once
// (effects, themes, fonts). First the folder's own files, as before, so the numbers of files outside subfolders do not change;
// then each subfolder's, in order. A name whose path does not fit is left out, never cut. Main loop only; "visit" must not use
// OneCallBuffer.h, where the names are.
struct SubfolderList
{
    static constexpr int kMaxFolders = 32;
    static constexpr int kMaxFolderName = 40; // with the end
    static constexpr int kMaxFiles = 128;     // of one folder

    // "visit" gets the path and the file's name; false: stop
    static void forEach(FileSystem* fs, const char* folder, const char* ending, int maxName,
                        const std::function<bool(const char* path, const char* name)>& visit);
};

#endif
