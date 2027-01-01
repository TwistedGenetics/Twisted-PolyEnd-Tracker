#include "padToBeatNoteConverter.h"
#include "mtStructs.h"

PadToBeatNoteConverter padToBeatNoteConverter;

constexpr uint8_t kPads = 48;
uint8_t PadToBeatNoteConverter::firstSlice(uint8_t before, int selected, int count)
{
    if (count <= kPads)
        return 0;
    const int last = count - kPads; // what the first pad is when they show the end
    return (uint8_t)(selected >= kPads ? last : selected < last ? 0 : before > 0 ? last : 0);
}
uint8_t PadToBeatNoteConverter::firstSlice()
{
    const int i = mtProject.values.lastUsedInstrument;
    first = i < kSampleInstrumentsCount ? firstSlice(first, mtProject.instrument[i].selectedSlice, mtProject.instrument[i].sliceNumber) : 0;
    return first;
}

uint8_t PadToBeatNoteConverter::getNoteFromPad(uint8_t padNumber)
{
    if (padNumber > 47)
        padNumber = 47;

    return padNumber + firstSlice() + FIRST_BEAT_SLICE_NOTE;
}

uint8_t PadToBeatNoteConverter::getPadForNote(uint8_t note)
{
    const int pad = note - FIRST_BEAT_SLICE_NOTE - firstSlice();
    return (uint8_t)(pad < 0 ? 0 : pad >= kPads ? kPads - 1 : pad);
}
