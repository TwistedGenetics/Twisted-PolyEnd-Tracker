#pragma once
// Twisted (CE-009): what PsynEngine.cpp needs of the firmware, for engine_check.cpp on the emulated Cortex-M7
#include <cassert>
#include <cstdint>
#include <cstring>
#include <utility>
#define __NOINIT(x)
constexpr uint32_t SAMPLE_MEMORY_SIZE = 4 * 1024 * 1024, SHARED_SCRATCH_MEMORY_SIZE = 768 * 1024, EDIT_BUFF_SIZE = 256 * 1024,
                   EDIT_BUFF_OFFSET = SAMPLE_MEMORY_SIZE - 4 * EDIT_BUFF_SIZE;
constexpr int kSampleInstrumentsCount = 4;
struct FileSystem
{
    enum class FileOpenMode { kRead };
    struct FileHandle { uint32_t* at; };
    std::pair<bool, FileHandle> openFile(const char*, FileOpenMode);
    int32_t readFile(void*, int32_t, FileHandle);
    size_t getFileSize(FileHandle);
    void closeFile(FileHandle);
};
struct Files { FileSystem* getFileSystem(); };
extern Files newFileManager;
struct strSampleMemory { int16_t* address[2]; uint32_t ramFrames; bool isStreamed; };
struct Project
{
    uint32_t used_memory, max_memory;
    struct { uint8_t isActive; struct { uint32_t length; } sample; } instrument[kSampleInstrumentsCount];
    strSampleMemory sampleMemory[kSampleInstrumentsCount];
};
extern Project mtProject;
extern int holds;
struct AudioHold { AudioHold() { holds++; } ~AudioHold() { holds--; } };
struct mtEffect { int resets; void clearLoadedData() { resets++; } };
extern mtEffect* sampleEditorEffect[2];
extern "C" uint32_t tw_timer_now(void);
inline uint32_t cyclesPerTick = 29;
#define TW_PSYN_CYCLES (tw_timer_now() * cyclesPerTick) // 25 MHz timer to 720 MHz
