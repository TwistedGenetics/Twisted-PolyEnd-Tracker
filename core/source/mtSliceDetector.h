#ifndef SOURCE_MTSLICEDETECTOR_H_
#define SOURCE_MTSLICEDETECTOR_H_

#include "mtStructs.h"

// Slice Auto. Twisted (TWP-089): with Break Lab's hit finder, hits may be 30 ms apart. The detector before it ignored
// everything for 10,240 samples (232 ms) after a hit; a 1/16 note at 172 BPM is 87 ms.
class mtSliceDetector
{
  public:
    static constexpr int kSensitivity = 70; // Break Lab's scale; there it can be turned

    // The slices are written at the end: until then, and if the card can't be read, the old ones stay
    void start(int16_t* addr, uint32_t len, uint16_t* sliceTab, uint8_t* sliceNumber, int streamed = -1);
    void update();
    uint8_t getState();
    uint8_t getProgress();

  private:
    enum struct detectState
    {
        ended,
        inProgress
    };

    detectState state = detectState::ended;
    uint32_t length = 0;
    uint16_t* slice = nullptr;
    uint8_t* sliceNumberToWrite = nullptr;
};

extern mtSliceDetector sliceDetector;

#endif /* SOURCE_MTSLICEDETECTOR_H_ */
