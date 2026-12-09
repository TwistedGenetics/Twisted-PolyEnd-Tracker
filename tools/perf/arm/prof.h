/* Twisted: CRAFTY's stage hooks (cr_synth.c) on the emulator's timer, for the ARM bench only */
#include <stdint.h>
uint32_t tw_timer_now(void);
extern uint64_t tw_prof[8];
#define CR_PROF_NOW() tw_timer_now()
#define CR_PROF_ADD(s, a, b) (tw_prof[s] += (uint32_t)((b) - (a)), tw_prof[4 + (s)] += 1u)
#define CR_PROF_ADDN(s, a, b, n) (tw_prof[s] += (uint32_t)((b) - (a)), tw_prof[4 + (s)] += (n))
#define CR_PROF_ON 1
