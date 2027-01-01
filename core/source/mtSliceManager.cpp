#include "mtSliceManager.h"
#include "MoreSlices.h"
#include "VoiceStreamManager.h"
#include "mtEffect.h"
#include "mtSliceDetector.h"
#include "string.h"
#include <algorithm>

mtSliceManager sliceManager;

void mtSliceManager::addSlice(strInstrument* instr)
{
    if (instr->sliceNumber == MAX_SLICE_NUMBER)
        return;
    if (instr->sliceNumber == 0)
    {
        instr->sliceNumber++;
        instr->selectedSlice = 0;
        sliceAt(*instr, 0) = 0;
        return;
    }
    // Lowering the slice count can leave the selection past the last slice.
    if (instr->selectedSlice >= instr->sliceNumber)
        instr->selectedSlice = instr->sliceNumber - 1;
    if (instr->selectedSlice == (instr->sliceNumber - 1))
    {
        instr->selectedSlice++;
        instr->sliceNumber++;
        MoreSlices::warn(instr->sliceNumber - 1, instr->sliceNumber);
        sliceAt(*instr, instr->selectedSlice) =
          (MAX_16BIT + sliceAt(*instr, instr->selectedSlice - 1)) / 2;
        return;
    }
    for (int8_t i = instr->sliceNumber; i > (instr->selectedSlice + 1); i--)
    {
        sliceAt(*instr, i) = sliceAt(*instr, i - 1);
    }
    instr->selectedSlice++;
    sliceAt(*instr, instr->selectedSlice) = ((uint32_t)(sliceAt(*instr, instr->selectedSlice - 1) +
                                                      sliceAt(*instr, instr->selectedSlice + 1))) /
                                          2;

    instr->sliceNumber++;
    MoreSlices::warn(instr->sliceNumber - 1, instr->sliceNumber);
}
void mtSliceManager::removeSlice(strInstrument* instr)
{
    if ((instr->sliceNumber == 0) || (instr->sliceNumber <= instr->selectedSlice))
        return;
    if ((instr->sliceNumber - 1) == instr->selectedSlice)
    {
        instr->selectedSlice = instr->sliceNumber == 1 ? 0 : instr->selectedSlice - 1;
        instr->sliceNumber--;
        return;
    }

    for (uint8_t i = instr->selectedSlice; i < instr->sliceNumber - 1; i++)
    {
        sliceAt(*instr, i) = sliceAt(*instr, i + 1);
    }
    instr->sliceNumber--;
    if (instr->selectedSlice != 0)
        instr->selectedSlice--;
    else
        instr->selectedSlice = 0;
}
void mtSliceManager::adjustSlice(strInstrument* instr, int32_t val)
{
    if ((instr->sliceNumber == 0) || (instr->selectedSlice >= instr->sliceNumber))
        return;

    if ((instr->selectedSlice != (instr->sliceNumber - 1)) && (instr->selectedSlice != 0))
    {
        if (sliceAt(*instr, instr->selectedSlice) + val >= sliceAt(*instr, instr->selectedSlice + 1))
            sliceAt(*instr, instr->selectedSlice) = sliceAt(*instr, instr->selectedSlice + 1) - 1;
        else if (sliceAt(*instr, instr->selectedSlice) + val <=
                 sliceAt(*instr, instr->selectedSlice - 1))
            sliceAt(*instr, instr->selectedSlice) = sliceAt(*instr, instr->selectedSlice - 1) + 1;
        else
            sliceAt(*instr, instr->selectedSlice) += val;
    }
    else if ((instr->selectedSlice == 0) && (instr->selectedSlice == (instr->sliceNumber - 1)))
    {
        if (sliceAt(*instr, instr->selectedSlice) + val > MAX_16BIT)
            sliceAt(*instr, instr->selectedSlice) = MAX_16BIT;
        else if (sliceAt(*instr, instr->selectedSlice) + val < 0)
            sliceAt(*instr, instr->selectedSlice) = 0;
        else
            sliceAt(*instr, instr->selectedSlice) += val;
    }
    else if (instr->selectedSlice == instr->sliceNumber - 1)
    {
        if (sliceAt(*instr, instr->selectedSlice) + val > MAX_16BIT)
            sliceAt(*instr, instr->selectedSlice) = MAX_16BIT;
        else if (sliceAt(*instr, instr->selectedSlice) + val <=
                 sliceAt(*instr, instr->selectedSlice - 1))
            sliceAt(*instr, instr->selectedSlice) = sliceAt(*instr, instr->selectedSlice - 1) + 1;
        else
            sliceAt(*instr, instr->selectedSlice) += val;
    }
    else if (instr->selectedSlice == 0)
    {
        if (sliceAt(*instr, instr->selectedSlice) + val >= sliceAt(*instr, instr->selectedSlice + 1))
            sliceAt(*instr, instr->selectedSlice) = sliceAt(*instr, instr->selectedSlice + 1) - 1;
        else if (sliceAt(*instr, instr->selectedSlice) + val < 0)
            sliceAt(*instr, instr->selectedSlice) = 0;
        else
            sliceAt(*instr, instr->selectedSlice) += val;
    }
}
void mtSliceManager::autoSlice(strInstrument* instr)
{
    instr->selectedSlice = 0;

    int instrIdx = (int)(static_cast<strProjectInstrument*>(instr) - mtProject.instrument);
    if (instrIdx >= 0 && instrIdx < kSampleInstrumentsCount &&
        mtProject.sampleMemory[instrIdx].isStreamed)
    {
        // Twisted (TWP-081): in pieces. The buffer it used before is where other instruments' samples can lie
        sliceDetector.start(nullptr, instr->sample.length, instr, instrIdx);
        return;
    }

    sliceDetector.start(
      instr->sample.address, instr->sample.length, instr);
}

void mtSliceManager::equalSlice(strInstrument* instr, uint8_t n)
{
    MoreSlices::warn(instr->sliceNumber, n);
    instr->sliceNumber = n;
    if (instr->selectedSlice >= n)
        instr->selectedSlice = (n > 0) ? n - 1 : 0;

    for (uint8_t i = 0; i < n; i++)
    {
        sliceAt(*instr, i) = (MAX_16BIT * i) / n;
    }
}

uint8_t mtSliceManager::getAutoSliceProgress()
{
    return sliceDetector.getProgress();
}
uint8_t mtSliceManager::getAutoSliceState()
{
    return sliceDetector.getState();
}
