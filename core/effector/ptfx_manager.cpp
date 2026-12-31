#include "SubfolderList.h"
#include "ptfx_manager.h"
#include "SdPaths.h"
#include "Platform.h"
#include "TrackerImpl.h"
#include "mtAudioEngine.h"
#include "sampleEditor/sampleEditor.h"

#include <cr_section_macros.h>
#include <cstdio>
#include <cstring>
#include <strings.h>

#include "TwistedPerf.h"

__NOINIT(EXTERNAL_RAM) static PtfxEntry s_ptfxEntries[kMaxModularPlugins];
__NOINIT(EXTERNAL_RAM) PtfxHeader PtfxManager::s_activeHeader;
__NOINIT(EXTERNAL_RAM) char* PtfxManager::s_effectDisplayNames[kBuiltInEffectsCount + kMaxModularPlugins];

uint16_t PtfxManager::s_pluginCount = 0;
bool PtfxManager::s_scanned = false;
int16_t PtfxManager::s_activeIndex = -1;

static PtfxEntry* getPluginEntry(uint16_t index)
{
    if (index >= kMaxModularPlugins)
        return nullptr;
    return &s_ptfxEntries[index];
}

void PtfxManager::scanEffects(bool force)
{
    if (s_scanned && !force)
        return;

    if (!s_scanned)
    {
        memset(&s_activeHeader, 0, sizeof(s_activeHeader));
    }
    s_pluginCount = 0;
    memset(s_effectDisplayNames, 0, sizeof(s_effectDisplayNames));

    // Initialize built-in effect names (0 .. 16)
    for (uint16_t i = 0; i < kBuiltInEffectsCount; i++)
    {
        s_effectDisplayNames[i] = effectNamesLabels[i];
    }

    TrackerImpl* tracker = TrackerImpl::getInstance();
    if (!tracker)
        return;
    Platform* platform = tracker->getPlatform();
    if (!platform)
        return;
    FileSystem* fs = platform->getFileSystem();
    if (!fs || !fs->isSdCardInserted())
        return;

    const char* folder = SdPaths::dir(fs, SdPaths::kEffects);
    if (!fs->exists(folder))
    {
        SdPaths::ensureDir(fs, folder);
        s_scanned = true;
        return;
    }

    engine.getSdPlayer()->stop();

    // Twisted (CE-029): the folder and its subfolders. The file name stays without its folder: saved presets know a plugin by it.
    const size_t folderLength = strlen(folder);
    SubfolderList::forEach(fs, folder, ".ptfx", sizeof(PtfxEntry::filename), [folderLength](const char* path, const char* name) {
        PtfxEntry* entry = getPluginEntry(s_pluginCount);
        if (!entry)
            return false;

        const char* sub = path + folderLength + 1;
        const size_t subLength = strlen(sub) - strlen(name); // with its slash, 0: none
        if (subLength >= sizeof(entry->folder))
            return true;

        PtfxHeader tempHeader;
        if (!PtfxLoader::readHeader(path, tempHeader))
            return true;
#ifndef PLATFORM_IMX
        if (tempHeader.flags & PTFX_FLAG_IMX_ONLY)
            return true;
#endif
        memcpy(entry->folder, sub, subLength);
        entry->folder[subLength] = '\0';
        strncpy(entry->filename, name, sizeof(entry->filename) - 1);
        entry->filename[sizeof(entry->filename) - 1] = '\0';
        entry->flags = tempHeader.flags;

        if (tempHeader.display_name[0] != '\0')
        {
            strncpy(entry->displayName, tempHeader.display_name, sizeof(entry->displayName) - 1);
        }
        else
        {
            // Fallback to filename without extension
            strncpy(entry->displayName, entry->filename, sizeof(entry->displayName) - 1);
            entry->displayName[sizeof(entry->displayName) - 1] = '\0';
            size_t nameLen = strlen(entry->displayName);
            if (nameLen > 5 && strcasecmp(entry->displayName + nameLen - 5, ".ptfx") == 0)
            {
                entry->displayName[nameLen - 5] = '\0';
            }
        }
        entry->displayName[sizeof(entry->displayName) - 1] = '\0';

        s_effectDisplayNames[kBuiltInEffectsCount + s_pluginCount] = entry->displayName;
        s_pluginCount++;
        return true;
    });

    s_scanned = true;
}

uint16_t PtfxManager::getPluginCount()
{
    return s_pluginCount;
}

const PtfxEntry* PtfxManager::getPlugin(uint16_t index)
{
    return getPluginEntry(index);
}

const char* PtfxManager::getPluginDisplayName(uint16_t index)
{
    PtfxEntry* entry = getPluginEntry(index);
    if (!entry)
        return "";
    return entry->displayName;
}

const PtfxHeader& PtfxManager::getActiveHeader()
{
    return s_activeHeader;
}

bool PtfxManager::loadPlugin(uint16_t index, mtEffectModular& modularEffect)
{
    if (index >= s_pluginCount)
        return false;

    PtfxEntry* entry = getPluginEntry(index);
    if (!entry)
        return false;

    if (s_activeIndex != index) // the files and texts belong to one plugin
        PtfxLoader::clearSelectedFiles();
    s_activeIndex = index;

    char filepath[128];
    snprintf(filepath, sizeof(filepath), "%s/%s%s", SdPaths::dir(TrackerImpl::getInstance()->getPlatform()->getFileSystem(), SdPaths::kEffects), entry->folder, entry->filename);

    PtfxInitFunc         initFunc         = nullptr;
    PtfxSetParamFunc     setParamFunc     = nullptr;
    PtfxProcessBlockFunc processBlockFunc = nullptr;

    bool loaded = PtfxLoader::loadPlugin(
      filepath, s_activeHeader, initFunc, setParamFunc, processBlockFunc);

    if (!loaded)
        return false;

    modularEffect.configurePlugin(s_activeHeader,
                                 (twScratchUse(TW_SCRATCH_PTFX_WORK), PtfxLoader::getScratchBuffer()),
                                 PtfxLoader::getMaxScratchSize(s_activeHeader),
                                 PtfxLoader::getHostApi(),
                                 initFunc,
                                 setParamFunc,
                                 processBlockFunc);

    return true;
}

const PtfxEntry* PtfxManager::getActivePlugin()
{
    return s_activeIndex >= 0 ? getPluginEntry(s_activeIndex) : nullptr;
}

bool PtfxManager::reloadActivePlugin(mtEffectModular& modularEffect)
{
    return s_activeIndex >= 0 && loadPlugin(s_activeIndex, modularEffect);
}

char** PtfxManager::getEffectListNames()
{
    return s_effectDisplayNames;
}

uint16_t PtfxManager::getTotalEffectListCount()
{
    return kBuiltInEffectsCount + s_pluginCount;
}
