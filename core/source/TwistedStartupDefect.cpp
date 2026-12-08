// TEST BRANCH ONLY (test/ir-013-audit-selftest). Never merged.
// Deliberately defective start-up code, one defect per build, to show that the linker check and the
// start-up audit catch each kind (review 06, item 4). Compiled to nothing unless TWISTED_STARTUP_DEFECT is set.
//   1  object in external RAM .bss                -> the linker ASSERT must stop the link
//   2  the same, with the ASSERTs removed         -> the audit must fail (.bss_RAM4 not empty)
//   3  initialised object in external RAM .data   -> the audit must fail (.data_RAM4 not empty), ASSERTs removed
//   4  NOINIT object with a constructor           -> the audit must fail (constructor writes external RAM)
//   5  NOINIT object filled by a called function  -> the audit must fail (address passed to a call)
//   6  control: NOINIT object, pointer stored     -> the audit must pass
#if defined(TWISTED_STARTUP_DEFECT) && defined(PLATFORM_IMX)
#include <cr_section_macros.h>
#include <cstdint>

namespace
{
struct Plain
{
    uint32_t a[8];
};
struct WithConstructor
{
    uint32_t a[8];
    WithConstructor()
    {
        for (uint32_t i = 0; i < 8; i++)
            a[i] = 0x12345678u + i;
    }
};
} // namespace
void* volatile twDefectKeep; // internal RAM; keeps the objects from being discarded
void twDefectTouch() { (void)twDefectKeep; } // called from Tracker::init so that this file is linked

#if TWISTED_STARTUP_DEFECT == 1 || TWISTED_STARTUP_DEFECT == 2
__BSS(EXTERNAL_RAM) Plain twDefectBss;
__attribute__((constructor)) static void twDefectUse() { twDefectKeep = &twDefectBss; }
#elif TWISTED_STARTUP_DEFECT == 3
__DATA(EXTERNAL_RAM) Plain twDefectData = { { 1, 2, 3, 4, 5, 6, 7, 8 } };
__attribute__((constructor)) static void twDefectUse() { twDefectKeep = &twDefectData; }
#elif TWISTED_STARTUP_DEFECT == 4
__NOINIT(EXTERNAL_RAM) WithConstructor twDefectConstructed;
__attribute__((constructor)) static void twDefectUse() { twDefectKeep = &twDefectConstructed; }
#elif TWISTED_STARTUP_DEFECT == 5
__NOINIT(EXTERNAL_RAM) Plain twDefectFilled;
__attribute__((noinline)) void twDefectFill(Plain* p, uint32_t seed)
{
    for (uint32_t i = 0; i < 8; i++)
        p->a[i] = seed + i;
}
namespace
{
struct Filler
{
    Filler() { twDefectFill(&twDefectFilled, (uint32_t)(uintptr_t)&twDefectKeep); }
} twDefectFiller;
} // namespace
#elif TWISTED_STARTUP_DEFECT == 6
__NOINIT(EXTERNAL_RAM) Plain twDefectControl;
__attribute__((constructor)) static void twDefectUse() { twDefectKeep = &twDefectControl; }
#endif
#endif
