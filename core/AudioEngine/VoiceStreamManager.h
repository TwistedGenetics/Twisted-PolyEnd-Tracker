#ifndef AUDIOENGINE_VOICESTREAMMANAGER_H_
#define AUDIOENGINE_VOICESTREAMMANAGER_H_

#include "Platform.h"
#include "config.h"
#include "mtStructs.h"
#include <stdint.h>

class VoiceStreamManager
{
  public:
    static constexpr int kVoiceCount = 8;
    static constexpr int kMaxInstruments = 48;
#ifdef PLATFORM_IMX
    static constexpr int kMaxChannels = 2;
#else
    static constexpr int kMaxChannels = 1;
#endif
    static constexpr uint32_t kRingFrames = 16384; // 32 KB per channel (~371 ms ring buffer)
    static constexpr uint32_t kChunkFrames = 4096; // 8 KB (16 sectors) per async ADMA2 read
    static constexpr uint32_t kRingMask = kRingFrames - 1;
    static constexpr uint32_t kLoopWrapFrames = 2048; // 4 KB per channel loop wrap pre-cache
    static constexpr uint32_t kLookbehindFrames = 512;

    void init(FileSystem* fileSystem = nullptr);

    // Non-blocking background scheduler (call from main loop / updateSdStream)
    void update();

    // Synchronous pump for offline rendering (call from mtAudioExport::updateRender)
    void updateSynchronous();

    // For while something else, like a USB host, owns the card: update() reads
    // nothing from it. Voices keep playing what they have in RAM, then silence.
    void setSuspended(bool suspended);

    // Voice lifecycle notifications (safe to call from Audio ISR)
    void notifyNoteOn(int voiceIdx,
                      int instrIdx,
                      uint32_t startFrame,
                      uint32_t loopStartFrame,
                      uint32_t loopEndFrame,
                      uint32_t endFrame,
                      uint8_t playMode,
                      bool isReverse,
                      float pitchSpeed,
                      uint32_t sliceCachedFrames = 0);
    void notifyNoteOff(int voiceIdx);
    void invalidateInstrumentVoices(int instrIdx);

    AUDIO_CORE_RAM bool getSlicePreCache(int instrIdx,
                                         uint8_t sliceIdx,
                                         int channel,
                                         uint32_t actualStartFrame,
                                         const int16_t*& outAddr,
                                         uint32_t& outFrames) const;

    AUDIO_CORE_RAM void updateVoicePlayhead(int voiceIdx,
                                            uint32_t absFrame,
                                            int8_t direction,
                                            float pitchSpeed);

    // Twisted (TWP-084): the left side drives the stream, and may end it or start the next note within its block. The right
    // side is worked out straight after it, in the same interrupt, and still has the old note's last samples to play: it
    // reads the stream as the left side found it at the start of the block. Each side fades in by itself after a gap.
    void startBlock(int voiceIdx) // the left side's block begins; -1: no stream
    {
        rightVoice = -1;
        if ((uint32_t)voiceIdx < kVoiceCount)
            keepForRight(voiceIdx);
    }
    void startRight(int voiceIdx) // the right side starts a note, after the left side has
    {
        if ((uint32_t)voiceIdx < kVoiceCount)
        {
            keepForRight(voiceIdx);
            voices[voiceIdx].fadeInCounter[1] = voices[voiceIdx].startFade;
        }
    }
    // Twisted (CE-003): the right side of a mono sample is in the left side's state / takes it over
    bool sidesEqual(int voiceIdx) const
    {
        return (uint32_t)voiceIdx < kVoiceCount && voices[voiceIdx].fadeInCounter[0] == voices[voiceIdx].fadeInCounter[1];
    }
    void rightTakesLeft(int voiceIdx)
    {
        if ((uint32_t)voiceIdx < kVoiceCount)
            voices[voiceIdx].fadeInCounter[1] = voices[voiceIdx].fadeInCounter[0];
    }
    AUDIO_CORE_RAM int16_t getSample(int voiceIdx,
                                     int channel,
                                     uint32_t absFrame,
                                     const int16_t* preCacheBase,
                                     uint32_t preCacheFrames);

    // Per-instrument EXTERNAL_RAM metadata accessors
    char* getInstrumentStreamPath(int instrIdx);
    const char* getInstrumentStreamPath(int instrIdx) const;
    uint32_t* getInstrumentClmt(int instrIdx);
    const uint32_t* getInstrumentClmt(int instrIdx) const;
    WaveformPeakPoint* getInstrumentWaveformPeaks(int instrIdx, int channel);
    const WaveformPeakPoint* getInstrumentWaveformPeaks(int instrIdx, int channel) const;

    void clearInstrumentMetadata(int instrIdx);
    void copyInstrumentMetadata(int srcInstrIdx, int dstInstrIdx);
    void buildWaveformPeaksFromRam(int instrIdx,
                                   int channel,
                                   const int16_t* samples,
                                   uint32_t totalFrames);
    bool setupInstrumentStream(int instrIdx,
                               const char* filePath,
                               uint32_t dataOffset,
                               uint32_t totalFrames,
                               bool isStereo);
    bool rebindInstrumentStreamFile(int instrIdx,
                                    const char* filePath,
                                    uint32_t dataOffset);
    // For after the card was remounted: the files may have moved on it.
    void rebindAllInstrumentStreamFiles();
    void refreshInstrumentSliceCache(int instrIdx);
    void refreshInstrumentSingleSliceCache(int instrIdx, uint8_t sliceIdx);

    // Blocking read of arbitrary frame range from a streamed instrument's backing file
    // (used for zoomed waveform view, Sample Editor staging, ProjectSave, and Sample Export)
    bool readInstrumentFramesBlocking(int instrIdx,
                                      int channel,
                                      uint32_t startFrame,
                                      uint32_t frameCount,
                                      int16_t* dest);

    // Translate file byte offset to physical SD card LBA sector using instrument's CLMT
    bool translateOffsetToLba(int instrIdx,
                              uint32_t fileByteOffset,
                              uint32_t& outLbaSector,
                              uint32_t& outMaxContigSectors) const;

  private:
    struct VoiceStreamState
    {
        volatile bool active = false;
        volatile uint8_t instrIdx = 0;
        volatile uint8_t playMode = 0;
        volatile int8_t direction = 1;
        volatile bool isStereo = false;
        volatile uint32_t startFrame = 0;
        volatile uint32_t endFrame = 0;
        volatile uint32_t loopStartFrame = 0;
        volatile uint32_t loopEndFrame = 0;
        volatile uint32_t preCacheFrames = 0;
        volatile uint32_t totalFrames = 0;
        volatile uint32_t currentFrame = 0;
        volatile float pitchSpeed = 1.0f;

        volatile uint32_t validStartFrame = 0;
        volatile uint32_t validEndFrame = 0;
        volatile uint32_t ringSampleHash = 0;

        volatile bool loopWrapReady = false;
        volatile uint32_t loopWrapStartFrame = 0;
        volatile uint32_t loopWrapEndFrame = 0;

        volatile uint32_t generation = 0;
        volatile uint16_t fadeInCounter[2] = { 32, 32 }; // left, right
        uint16_t startFade = 32;                         // what the note started with
    };

    struct RightView
    {
        bool active, isStereo, loopWrapReady;
        uint32_t validStartFrame, validEndFrame, loopWrapStartFrame, loopWrapEndFrame;
    };
    void keepForRight(int voiceIdx)
    {
        const auto& v = voices[voiceIdx];
        rightView = { v.active,        v.isStereo,           v.loopWrapReady,   v.validStartFrame,
                      v.validEndFrame, v.loopWrapStartFrame, v.loopWrapEndFrame };
        rightVoice = voiceIdx;
    }
    RightView rightView{};
    int rightVoice = -1; // the voice that rightView belongs to

    enum class AsyncTargetType : uint8_t
    {
        kNone = 0,
        kRingForward,
        kRingBackward,
        kLoopWrap
    };

    struct AsyncJob
    {
        bool inProgress = false;
        bool transferLaunched = false;
        int voiceIdx = -1;
        uint8_t instrIdx = 0;
        uint8_t channel = 0;
        uint8_t totalChannels = 1;
        AsyncTargetType targetType = AsyncTargetType::kNone;
        uint32_t fetchStartFrame = 0;
        uint32_t fetchFrameCount = 0;
        uint32_t intraSectorByteOffset = 0;
        uint32_t expectedGeneration = 0;
    };

    FileSystem* fs = nullptr;
    VoiceStreamState voices[kVoiceCount];
    AsyncJob currentJob;
    bool isSuspended = false;

    bool rebuildInstrumentClmt(int instrIdx);
    bool startAsyncSectorReadForJob(uint8_t channel);
    void completeChannelTransfer();
    bool scheduleNextVoiceJob(bool synchronous);
    void fillJobSynchronously(const AsyncJob& job);
};

extern VoiceStreamManager voiceStreamManager;

#endif /* AUDIOENGINE_VOICESTREAMMANAGER_H_ */
