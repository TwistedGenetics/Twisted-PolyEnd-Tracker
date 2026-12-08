// Host-test stand-in for the NXP device header: only what TwistedCrash.cpp touches.
// The "registers" are plain memory that the test can inspect and keep across a simulated restart.
#pragma once
#include <csetjmp>
#include <cstdint>

struct TwFakeSnvs { uint32_t LPGPR[8]; };
struct TwFakeSrc { uint32_t SRSR; };
struct TwFakeScb { uint32_t CFSR, HFSR, MMFAR, BFAR; };
extern TwFakeSnvs twFakeSnvs;
extern TwFakeSrc twFakeSrc;
extern TwFakeScb twFakeScb;
extern std::jmp_buf twFakeResetJump;
extern int twFakeResets;
#define SNVS (&twFakeSnvs)
#define SRC (&twFakeSrc)
#define SCB (&twFakeScb)
inline void __disable_irq() {}
inline void __DSB() {}
[[noreturn]] inline void NVIC_SystemReset()
{
    twFakeResets++;
    std::longjmp(twFakeResetJump, 1);
}
