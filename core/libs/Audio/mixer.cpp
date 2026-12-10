/* Audio Library for Teensy 3.X
 * Copyright (c) 2014, Paul Stoffregen, paul@pjrc.com
 *
 * Development of this audio library was funded by PJRC.COM, LLC by sales of
 * Teensy and Audio Adaptor boards.  Please support PJRC's efforts to develop
 * open source software by purchasing Teensy or other PJRC products.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice, development funding notice, and this permission
 * notice shall be included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include "mixer.h"
#include "dspApplyGain.h"

template<int mixerSize>
AUDIO_CORE_RAM void AudioMixer<mixerSize>::update(void)
{

    audio_block_t *in = nullptr, *out = nullptr;

    int32_t mixedBuffer[AUDIO_BLOCK_SAMPLES];
    // Twisted (OD-003): zero blocks add nothing. mixedZero: mixedBuffer would still hold only zeros (it is
    // not written until a block with sound arrives); outSilent: out is a zero block received read-only.
    bool mixedZero = true;
    bool outSilent = false;

    for (int channel = 0; channel < mixerSize; channel++)
    {
        audio_block_t* const queued = inputQueueArray[channel];
        if (nullptr == queued)
        {
            continue; // nothing queued: receiving would return nullptr
        }
        if (isSilent(queued))
        {
            // the gain ramp completes, as applyGainAndCopy or applyGainThenAdd would complete it
            in = receiveReadOnly(channel);
            previousMultiplier[channel] = multiplier[channel];
            if (nullptr == out)
            {
                out = in;
                outSilent = true;
            }
            else
            {
                release(in);
            }
            continue;
        }
        if (outSilent && mixedZero && out->ref_count > 1 && queued->ref_count == 1)
        {
            // OD-003: the first input with sound after a shared zero block, its block ours alone: it becomes the
            // output block, as in the full path, and nothing is allocated (with the pool exhausted, the mix that
            // the full path makes would otherwise be lost below)
            release(out);
            out = nullptr;
            outSilent = false;
        }
        if (nullptr == out)
        {
            out = receiveWritable(channel);
            if (out)
            {
                applyGainAndCopy(
                  mixedBuffer, out->data, multiplier[channel], previousMultiplier[channel]);
                mixedZero = false;
            }
        }
        else
        {
            in = receiveReadOnly(channel);
            if (nullptr != in)
            {
                // into a buffer of zeros, adding and copying give the same values
                if (mixedZero)
                    applyGainAndCopy(
                      mixedBuffer, in->data, multiplier[channel], previousMultiplier[channel]);
                else
                    applyGainThenAdd(
                      mixedBuffer, in->data, multiplier[channel], previousMultiplier[channel]);
                mixedZero = false;
                release(in);
            }
        }
    }
    if (nullptr != out)
    {
        if (mixedZero)
        {
            // every input was a zero block (out is one of them), and every saturation maps zero to zero
            transmit(out);
            release(out);
            return;
        }
        if (outSilent)
        {
            // out is a zero block received read-only: the mix needs a block of its own
            if (out->ref_count == 1)
            {
                out->reserved1 = 0;
            }
            else
            {
                release(out);
                out = allocate();
                if (nullptr == out)
                    return;
            }
        }
        saturate(out->data, mixedBuffer, saturationType);

        transmit(out);
        release(out);
    }
}

// if you use this template with other value you should add it in this place to force compilation
// for every class in one .cpp file (to avoid symbol visibility issues)
template class AudioMixer<2>;
template class AudioMixer<4>;
template class AudioMixer<7>;
template class AudioMixer<8>;
template class AudioMixer<10>;
#ifdef PLATFORM_IMX
template class AudioMixer<18>;
template class AudioMixer<11>;
template class AudioMixer<21>;
#endif
