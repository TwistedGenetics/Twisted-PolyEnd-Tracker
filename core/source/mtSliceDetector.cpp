#include "mtSliceDetector.h"
#include "MoreSlices.h"

#include "VoiceStreamManager.h"
#include "breakCore.h"
#include "fileTransfer.h"

#include <algorithm>
#include <cr_section_macros.h>
#include <cstring>

extern uint8_t externalRamFileManagerBuffL[READ_WRITE_BUFOR_SIZE];

mtSliceDetector sliceDetector;

namespace
{
constexpr int kHops = 16;          // of 128 samples in one update()
constexpr uint32_t kPiece = 2304;  // read from the card at once: those hops, or the surroundings of one hit
constexpr int kMostPieces = 4;      // in one update(): a playing streamed sample needs the card too
static_assert(kPiece > kHops * breaklab::HitFinder::kHop && kPiece * sizeof(int16_t) <= READ_WRITE_BUFOR_SIZE);

// Its own finder: Break Lab and Akaizer share another one. Plain memory, as that one is (IR-013); start() sets it up
__NOINIT(EXTERNAL_RAM) alignas(breaklab::HitFinder) uint8_t finderMemory[sizeof(breaklab::HitFinder)];
breaklab::HitFinder& finder() { return reinterpret_cast<breaklab::HitFinder&>(finderMemory); }

// TWP-081: a streamed instrument's samples are read from the card into the file manager's buffer, which is only used
// until the update() that filled it returns
int streamedInstrument = -1;
bool readFailed = false;
uint32_t pieceStart = 0, pieceEnd = 0;
int piecesRead = 0;

const int16_t* piece(uint32_t from, uint32_t count)
{
    int16_t* const buffer = reinterpret_cast<int16_t*>(externalRamFileManagerBuffL);
    if (from < pieceStart || from + count > pieceEnd)
    {
        piecesRead++;
        pieceStart = from;
        pieceEnd = from + kPiece;
        if (readFailed || !voiceStreamManager.readInstrumentFramesBlocking(streamedInstrument, 0, from, kPiece, buffer))
        {
            readFailed = true;
            memset(buffer, 0, kPiece * sizeof(int16_t));
        }
    }
    return buffer + (from - pieceStart);
}
} // namespace

void mtSliceDetector::start(int16_t* addr, uint32_t len, strInstrument* instrument, int streamed)
{
    state = detectState::ended;
    if (len == 0)
        return;
    streamedInstrument = streamed;
    readFailed = false;
    length = len;
    target = instrument;
    finder().start(addr, len, streamed >= 0 ? piece : nullptr);
    state = detectState::inProgress;
}

void mtSliceDetector::update()
{
    if (state == detectState::ended)
        return;

    pieceStart = pieceEnd = 0;
    piecesRead = 0;
    // The hits are placed at the end, each with a read of its own: only a few in one update()
    for (int i = 0; i < kHops && piecesRead < kMostPieces && !finder().done(); i++)
        finder().step(1);
    if (!finder().done() && !readFailed)
        return;

    state = detectState::ended;
    if (readFailed)
        return;
    breaklab::Slices found;
    breaklab::sliceAuto(found, finder(), kSensitivity);
    const int count = std::min<int>(found.count, MAX_SLICE_NUMBER);
    for (int i = 0; i < MAX_SLICE_NUMBER; i++)
        sliceAt(*target, i) = i < count ? breaklab::toInstrument(found.position[i], length) : 0;
    MoreSlices::warn(target->sliceNumber, count);
    target->sliceNumber = (uint8_t)count;
}

uint8_t mtSliceDetector::getState()
{
    return (uint8_t)state;
}

uint8_t mtSliceDetector::getProgress()
{
    return length > 0 ? (uint8_t)finder().progress() : 100;
}
