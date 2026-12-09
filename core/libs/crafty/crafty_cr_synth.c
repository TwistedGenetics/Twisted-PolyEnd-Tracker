/* Twisted: builds Crafty Synth's cr_synth.c (core/synth/crafty) for the Tracker+ and Mini only */
#ifdef FEATURE_SYNTH
#ifdef PLATFORM_IMX /* the per-sample code runs from the fast instruction RAM (ITC), like the stock synths' DSP */
#define CR_HOT __attribute__((section(".audio_ram_functions"), noinline))
#if defined(TWISTED_PERF) && defined(TWISTED_CR_STAGES)
/* only when asked for (-DTWISTED_CR_STAGES), so that ordinary profiling builds carry no extra work in the
 * render and stay comparable with each other: one sample per control block is timed by stage (the processor's cycle counter).
 * [0] control  [1] oscillators  [2] sub, filter, distortion, EraCrush, phaser, delay  [3] chorus, reverb, OTT (block-wise);
 * [4..7] how many of each were timed. Read by the profiler for /TwistedPerf.txt. */
extern volatile unsigned long long twCrProf[8];
#define CR_PROF_NOW() (*(volatile unsigned int *)0xE0001004u)
#define CR_PROF_ADD(stage, t0, t1) (twCrProf[stage] += (unsigned int)((t1) - (t0)), twCrProf[4 + (stage)] += 1u)
#define CR_PROF_ADDN(stage, t0, t1, n) (twCrProf[stage] += (unsigned int)((t1) - (t0)), twCrProf[4 + (stage)] += (n))
#define CR_PROF_ON 1
#endif
#endif
#include "../../synth/crafty/cr_synth.c"
#endif
