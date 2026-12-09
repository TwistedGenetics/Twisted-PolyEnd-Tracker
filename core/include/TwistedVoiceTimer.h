#ifndef TWISTED_VOICE_TIMER_H
#define TWISTED_VOICE_TIMER_H
// Twisted (developer builds): the time spent inside a voice's own renderVoiceAudio, kept beside the time of
// the whole synth part (which also holds the prebuilt synth library's per-part work). The difference
// between the two is the library's share. Two reads of the cycle counter per voice per block.
#include <stdint.h>
#if defined(TWISTED_PERF) && defined(PLATFORM_IMX) && !defined(TWISTED_HOST_TEST)
extern "C" uint32_t twPerfNow(void);
extern "C" void twPerfVoice(int instrumentTypeId, uint32_t cycles);
struct TwVoiceTimer
{
    explicit TwVoiceTimer(int id) : typeId(id), start(twPerfNow()) {}
    ~TwVoiceTimer() { twPerfVoice(typeId, twPerfNow() - start); }
    int typeId;
    uint32_t start;
};
#define TW_VOICE_TIMER(id) TwVoiceTimer twVoiceTimer(static_cast<int>(id))
#else
#define TW_VOICE_TIMER(id) ((void)0)
#endif
#endif
