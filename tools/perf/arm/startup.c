/* Twisted: start-up for the emulated Cortex-M7 (QEMU mps2-an500). FPU on, .data copied, .bss zeroed,
 * constructors run, semihosting opened, main. Nothing here is firmware. */
#include <stdint.h>
#include <stdlib.h>
extern uint32_t __data_load, __data_start, __data_end, __bss_start, __bss_end, __stack_top;
extern void (*__preinit_array_start[])(void), (*__preinit_array_end[])(void);
extern void (*__init_array_start[])(void), (*__init_array_end[])(void);
extern void initialise_monitor_handles(void);
int main(void);
void Reset_Handler(void);
static void fault(void) { exit(99); }
__attribute__((section(".vectors"), used)) void (*const vectors[16])(void) = {
    (void (*)(void))(&__stack_top), Reset_Handler, fault, fault, fault, fault, fault, 0, 0, 0, 0, fault, fault, 0, fault, fault };
void Reset_Handler(void)
{
    *(volatile uint32_t *)0xE000ED88u |= 0xFu << 20; /* CPACR: CP10, CP11 full access */
    __asm volatile("dsb\n isb");
    for (uint32_t *s = &__data_load, *d = &__data_start; d < &__data_end;) *d++ = *s++;
    for (uint32_t *d = &__bss_start; d < &__bss_end;) *d++ = 0u;
    for (void (**f)(void) = __preinit_array_start; f < __preinit_array_end; f++) (*f)();
    for (void (**f)(void) = __init_array_start; f < __init_array_end; f++) (*f)();
    initialise_monitor_handles();
    exit(main());
}
/* the CMSDK timer 0 counts down from all ones at the 25 MHz system clock; with QEMU's -icount shift=0
 * one instruction is one nanosecond, so one tick is 40 instructions */
#define TIMER0 ((volatile uint32_t *)0x40000000u)
void tw_timer_start(void) { TIMER0[2] = 0xFFFFFFFFu; TIMER0[1] = 0xFFFFFFFFu; TIMER0[0] = 1u; }
uint32_t tw_timer_now(void) { return 0xFFFFFFFFu - TIMER0[1]; }
void *__dso_handle = 0; /* C++ static destructors (never run here) */
