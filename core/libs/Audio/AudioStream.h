/* Teensyduino Core Library
 * http://www.pjrc.com/teensy/
 * Copyright (c) 2017 PJRC.COM, LLC.
 *
 * Permission is hereby granted, free of charge, to any person obtaining
 * a copy of this software and associated documentation files (the
 * "Software"), to deal in the Software without restriction, including
 * without limitation the rights to use, copy, modify, merge, publish,
 * distribute, sublicense, and/or sell copies of the Software, and to
 * permit persons to whom the Software is furnished to do so, subject to
 * the following conditions:
 *
 * 1. The above copyright notice and this permission notice shall be
 * included in all copies or substantial portions of the Software.
 *
 * 2. If the Software is incorporated into a build system that allows
 * selection among a list of target devices, then similar target
 * devices manufactured by PJRC.COM must be included in the list of
 * target devices and selectable in the same manner.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 * NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS
 * BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
 * ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#ifndef AudioStream_h
#define AudioStream_h

#ifndef __ASSEMBLER__
#include "config.h"
#include <stdio.h>  // for NULL
#include <string.h> // for memcpy
#include <stdint.h>

#endif

// AUDIO_BLOCK_SAMPLES determines how many samples the audio library processes
// per update.  It may be reduced to achieve lower latency response to events,
// at the expense of higher interrupt and DMA setup overhead.
//
// Less than 32 may not work with some input & output objects.  Multiples of 16
// should be used, since some synthesis objects generate 16 samples per loop.
//
// Some parts of the audio library may have hard-coded dependency on 128 samples.
// Please report these on the forum with reproducible test cases.
#define AUDIO_BLOCK_SAMPLES     128
#define AUDIO_SAMPLE_RATE_EXACT 44117.64706f // 48 MHz / 1088, or 96 MHz * 2 / 17 / 256
#define AUDIO_SAMPLE_RATE       AUDIO_SAMPLE_RATE_EXACT

#ifndef __ASSEMBLER__
class AudioStream;
class AudioConnection;
class playerEngine;

#define AUDIO_HAS_SILENT_MARK 1 // Twisted (OD-003): see AudioStream::markSilent
typedef struct audio_block_struct
{
    uint8_t ref_count;
    uint8_t reserved1;
    uint16_t memory_pool_index;
    int16_t data[AUDIO_BLOCK_SAMPLES];
} audio_block_t;

class AudioConnection
{
  public:
    AudioConnection(AudioStream* source, AudioStream* destination)
      : src(source)
      , dst(destination)
      , src_index(0)
      , dest_index(0)
      , next_dest(NULL)
    {
        isConnected = false;
        connect();
    }
    AudioConnection(AudioStream* source,
                    unsigned char sourceOutput,
                    AudioStream* destination,
                    unsigned char destinationInput)
      : src(source)
      , dst(destination)
      , src_index(sourceOutput)
      , dest_index(destinationInput)
      , next_dest(NULL)
    {
        isConnected = false;
        connect();
    }
    friend class AudioStream;
    ~AudioConnection() { disconnect(); }
    void disconnect(void);
    void connect(void);
    friend class playerEngine;
    friend class audioEngine;

  protected:
    AudioStream* src;
    AudioStream* dst;
    unsigned char src_index;
    unsigned char dest_index;
    AudioConnection* next_dest;
    bool isConnected;
};

#define AudioMemory(num)                                                                           \
    (                                                                                              \
      {                                                                                            \
          static DMAMEM audio_block_t data[num];                                                   \
          AudioStream::initialize_memory(data, num);                                               \
      })

#define AudioMemoryUsage()         (AudioStream::memory_used)
#define AudioMemoryUsageMax()      (AudioStream::memory_used_max)
#define AudioMemoryUsageMaxReset() (AudioStream::memory_used_max = AudioStream::memory_used)

class UsbAudio;

// Twisted (CE-003): mono samples worked out once. Not on the original Tracker: no program memory left for it
#ifdef PLATFORM_IMX
constexpr bool kMonoPath = true;
#else
constexpr bool kMonoPath = false;
#endif

class AudioStream
{
  public:
    AudioStream(unsigned char ninput, audio_block_t** iqueue)
      : num_inputs(ninput)
      , inputQueue(iqueue)
    {
        active = false;
        destination_list = NULL;
        for (int i = 0; i < num_inputs; i++)
        {
            inputQueue[i] = NULL;
        }
        // add to a simple list, for update_all
        // TODO: replace with a proper data flow analysis in update_all
        if (first_update == NULL)
        {
            first_update = this;
        }
        else
        {
            AudioStream* p;
            for (p = first_update; p->next_update; p = p->next_update)
                ;
            p->next_update = this;
        }
        next_update = NULL;
        numConnections = 0;
    }
    static void initialize_memory(audio_block_t* data, unsigned int num);
    bool isActive(void) { return active; }
    static uint16_t memory_used;
    static uint16_t memory_used_max;
    static bool renderMode;
    static void update_all(void);
#ifdef PLATFORM_IMX
    static void setUsbAudio(UsbAudio* usbAudio) { AudioStream::usbAudio = usbAudio; }
#endif

  protected:
#ifdef PLATFORM_IMX
    static UsbAudio* usbAudio;
#endif
    bool active;
    unsigned char num_inputs;
    static audio_block_t* allocate(void);
    static void release(audio_block_t* block);
    void transmit(audio_block_t* block, unsigned char index = 0);
    audio_block_t* receiveReadOnly(unsigned int index = 0);
    audio_block_t* receiveWritable(unsigned int index = 0);
    friend void artificial_isr(void);
    friend class AudioConnection;
    uint8_t numConnections;
    bool follow = false; // Twisted (CE-003): the right side of a voice takes the left side's next result
    // Twisted (OD-003): reserved1 marks a block whose samples are all zero. Only a producer that has just
    // written the zeros sets it; allocate() and receiveWritable() clear it, so a block anyone may write
    // again never carries it. Objects that see it skip work that cannot change a zero block.
    static constexpr uint8_t kSilentBlock = 0x5A;
    static void markSilent(audio_block_t* block) { block->reserved1 = kSilentBlock; }
    static bool isSilent(const audio_block_t* block) { return block != nullptr && block->reserved1 == kSilentBlock; }
    bool inputSilent(unsigned int index) const { return index < num_inputs && isSilent(inputQueue[index]); }
    // Twisted (CE-003): what `s` has just sent, still waiting at the first object it is connected to (which comes later)
    static audio_block_t* justSent(const AudioStream* s);
    static AudioStream* firstAfter(const AudioStream* s);
    // The state of the right side against the left's, and the left's put in its place. Whole words.
    static bool sameWords(const void* a, const void* b, unsigned int bytes)
    {
        const uint32_t *p = static_cast<const uint32_t*>(a), *q = static_cast<const uint32_t*>(b);
        for (bytes /= 4; bytes != 0; bytes--)
            if (*p++ != *q++)
                return false;
        return true;
    }
    static void copyWords(void* to, const void* from, unsigned int bytes)
    {
        uint32_t* p = static_cast<uint32_t*>(to);
        const uint32_t* q = static_cast<const uint32_t*>(from);
        for (bytes /= 4; bytes != 0; bytes--)
            *p++ = *q++;
    }

  private:
    AudioConnection* destination_list;
    audio_block_t** inputQueue;
    static bool update_scheduled;
    virtual void update(void) = 0;
    static AudioStream* first_update; // for update_all
    AudioStream* next_update;         // for update_all
    static audio_block_t* memory_pool;
    static uint32_t memory_pool_available_mask[];
    static uint16_t memory_pool_first_mask;
};

inline AudioStream* AudioStream::firstAfter(const AudioStream* s) { return s->destination_list->dst; }
inline audio_block_t* AudioStream::justSent(const AudioStream* s)
{
    const AudioConnection* c = s->destination_list;
    return c != NULL ? c->dst->inputQueue[c->dest_index] : NULL;
}

#endif
#endif
