#ifndef PTFX_LOADER_H_
#define PTFX_LOADER_H_

#include "tracker_plugin.h"
#include <stdint.h>

static constexpr uint32_t kPtfxCodeBufferSize    = 128 * 1024; // 128 KB executable code buffer
static constexpr uint32_t kPtfxScratchOffset     = kPtfxCodeBufferSize; // 128 KB (scratch buffer starts right after code buffer)
static constexpr uint32_t kPtfxScratchTopOffset  = 768 * 1024; // 768 KB (top of SHARED_SCRATCH_MEMORY_SIZE)
// CE-043: the second sample of a plugin with a file parameter, as in CE 1.1.1
static constexpr uint32_t kPtfxSecondarySampleOffset = 512 * 1024;
static constexpr uint32_t kPtfxSecondarySampleBytes  = 232 * 1024; // about 118,000 values

class PtfxLoader
{
public:
    static uint8_t* getCodeBuffer();
    static uint32_t getMaxCodeSize();
    static void* getScratchBuffer();
    static uint32_t getMaxScratchSize(const PtfxHeader& header);
    static const PtfxHostApi* getHostApi();

    static bool loadSecondaryWavFile(const char* filepath);
    static const int16_t* getSecondarySample(uint32_t* outFrames, uint8_t* outChannels);
    // File and text parameters: 12 paths or texts
    static void setSelectedFilePath(uint8_t paramIndex, const char* filepath);
    static const char* getSelectedFilePath(uint8_t paramIndex);
    static void clearSelectedFiles();

    static void syncInstructionCache(void* addr, uint32_t size);

    // Reads 472-byte PtfxHeader from a file on SD card
    static bool readHeader(const char* filepath, PtfxHeader& outHeader);

    // Loads executable binary and header, zeroes .bss, executes cache coherency, returns Thumb entry points
    static bool loadPlugin(const char* filepath,
                           PtfxHeader& outHeader,
                           PtfxInitFunc& outInit,
                           PtfxSetParamFunc& outSetParam,
                           PtfxProcessBlockFunc& outProcessBlock);
};

#endif /* PTFX_LOADER_H_ */
