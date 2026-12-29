#ifndef SOURCE_INTERRUPTSCONTROL_H_
#define SOURCE_INTERRUPTSCONTROL_H_

extern void enableAudioInterrupt();
extern void disableAudioInterrupt();
extern bool isAudioInterruptEnabled(); // Twisted: NVIC state of the audio DMA interrupt

// Twisted (D6): the pair above does not nest, so a function inside a note start that uses it lets the audio interrupt in
// before the start is complete. While an AudioHold exists, enableAudioInterrupt() leaves it off; the last one turns it on.
extern void holdAudioInterrupt();
extern void releaseAudioInterrupt();
struct AudioHold
{
    AudioHold() { holdAudioInterrupt(); }
    ~AudioHold() { releaseAudioInterrupt(); }
    AudioHold(const AudioHold&) = delete;
    AudioHold& operator=(const AudioHold&) = delete;
};

#define ENABLE_AUDIO_INTERRUPTS()  enableAudioInterrupt()
#define DISABLE_AUDIO_INTERRUPTS() disableAudioInterrupt()

#endif /* SOURCE_INTERRUPTSCONTROL_H_ */
