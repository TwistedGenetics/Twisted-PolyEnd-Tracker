#ifndef AUDIOENGINE_PADTOBEATNOTECONVERTER_H_
#define AUDIOENGINE_PADTOBEATNOTECONVERTER_H_
#include "stdint.h"

// Twisted (TG-013): 48 pads, up to 64 slices. They are 1 to 48, or the last 48 once a slice behind 48 was chosen, until one is
// chosen that only the first have
class PadToBeatNoteConverter
{
  public:
    uint8_t firstSlice(); // of the instrument used last
    static uint8_t firstSlice(uint8_t before, int selected, int count);
    uint8_t getNoteFromPad(uint8_t padNumber);
    uint8_t getPadForNote(uint8_t note);

  private:
    uint8_t first = 0;
};

extern PadToBeatNoteConverter padToBeatNoteConverter;

#endif /* AUDIOENGINE_PADTOBEATNOTECONVERTER_H_ */
