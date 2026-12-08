# Review 07: Build A approved for controlled testing; status and responses

| Item | Value |
|---|---|
| Decision received | Build A conditionally approved for controlled owner hardware testing. B and C unapproved pending hardware results. |
| Approved firmware | `TrackerPlus_BOOT_7d78123.ptf`, SHA-256 `b2649ff69c0c7f30b1c9eadc2e9117429a3c9c7a18cd2f69f150c4980b3f9919`, commit `7d78123350ad0311d4fa48da536a9e71761c4093` |
| Package | The approved firmware is in three packages; they differ only in the instructions (section 1). **Recommended: CI run 48171851153.** |
| State of hardware testing | Not yet done. No build of this programme has started on a Tracker. |
| Owner evidence received | `/TwistedCrash.txt`: two entries, "restarted without a record, reset reason 00000002". Inconclusive (section 0). |

## 0. Addendum: the owner's crash log (recorded against IR-013)

**Evidence.** The owner's `/TwistedCrash.txt` has two identical entries and nothing else:

```
---- Twisted Tracker v1.20.1: restarted without a record, reset reason 00000002
```

**What the firmware means by it** (`TwistedCrash.cpp`): at start-up v1.20.1 found no crash record, neither in RAM nor in the SNVS registers, and the processor's reset status register (`SRC_SRSR`) was not a plain power-on. It prints the register and clears it.

**What reset reason 00000002 is.** Bit 1 of `SRC_SRSR` is `lockup_sysresetreq`. The device header in this repository (`MIMXRT1051.h`) and NXP's reference-manual text for this family give it as: the reset was caused by a **CPU lockup, or by software setting SYSRESETREQ** (a software restart, `NVIC_SystemReset`). The register cannot tell the two apart; NXP's manual points to `SRC_GPR5` for that, which this firmware does not use. Bit 0 (reset pin / power-on) was **not** set.

**What can and cannot be concluded.**

| Statement | Status |
|---|---|
| The last reset before each of those two starts was a software restart or a CPU lockup, not a power-on or reset-pin reset | Shown by the value |
| No crash record survived to either start | Shown by "without a record" |
| The failed build faulted while zeroing external RAM | **Not shown.** A fault there would have gone through the crash recorder and left a record in the SNVS registers; none was found. Either the record did not survive the recovery (power, or the bootloader), or the failure was a hang or lockup that never reached the recorder. |
| The entries were caused by the failed build at all | **Not shown.** The bootloader most likely starts newly installed firmware by a software restart. If so, **every** firmware installation produces exactly this line. Two entries would then mean two installations or software restarts of v1.20.1, and say nothing about the failed build. |

So the log is **inconclusive**. It is consistent with the premature-SDRAM hypothesis and does not support it further. It also does not contradict it.

**A consequence that matters for Build A.** The same code is in Build A. On its first start after installation it will very probably show the pop-up "Restarted after a freeze" and add the same line to `/TwistedCrash.txt`. That is the software restart of the installer, **not a failed start**. The first two Build A packages did not say so and called that message a sign of a failed attempt, which would have made a good result look bad. Corrected in the third package (section 1).

**Owner's answer (2026-12-08):** v1.20.1 was installed twice on that card. Two installations, two entries: the lines are the software restart after each installation. **The log therefore carries no information about the failed build.** The hypothesis stands as before, neither supported nor weakened by it. It does confirm that an installation produces this line, so Build A's first start should add a third.

## 1. Build A: one approved firmware, three packages

The firmware is not rebuilt in the sense of changed: every package contains the **same file**, `TrackerPlus_BOOT_7d78123.ptf`, SHA-256 `b2649ff69c0c7f30b1c9eadc2e9117429a3c9c7a18cd2f69f150c4980b3f9919`. The later runs check out the approved commit `7d78123` for the whole build, take only the packaging files from `pkg/build-a-approved`, and **fail unless the firmware has the approved SHA-256**.

| Package (artifact `start-check-package-build-A`) | Firmware | Instructions |
|---|---|---|
| CI run 48153175688 (named in the review 07 addendum) | approved file | Recovery: "as on 8 December". Does **not** state that `/Firmware` must hold only the recovery firmware, which review 07 requires. Calls "Restarted after a freeze" a failed attempt. |
| CI run 48166507580 | the same file (verified in CI) | Recovery with only the recovery firmware in `/Firmware`, checked by the verifier (`--recovery-card`); `5_RECOVERY_CARD` folder for a second card. Still calls the message a failed attempt. |
| **CI run 48171851153 (recommended)** | the same file (verified in CI) | As 48166507580, and says the message and the "reset reason 00000002" line are expected on the first start after installing. |

The addendum asks that the approved candidate is not superseded unnecessarily. It is not: the firmware and its hash are unchanged. Only the instructions changed, for two reasons that come from the review itself (the recovery rule) and from the owner's evidence (the expected message). If the owner has already prepared a card from the first package, the firmware on it is the right one; only the two points above need to be followed from this page.

Consequence for evidence: the card has to come out before recovery, so the Tracker is switched off first. Whether the processor's retained registers keep a record without power is unknown (section 3). The instructions say that the Tracker's safe recovery comes first.

## 2. Technical decisions of review 07

| Decision | Action | Where |
|---|---|---|
| Accept TWP-056 (crash-record check word) | Stays in Build A as approved | — |
| Accept the revised boot trace and timing for controlled testing | Unchanged in Build A | — |
| Retain linker assertions, start-up audit, CI failure propagation | Retained on every branch | — |
| Verify actual write completion before clearing retained crash evidence | **Implemented for Builds B and C** (`ebafd6e`). Not in Build A, which stays the approved file. | Section 3 |
| Document remaining limits of constructor analysis and crash-record persistence | Section 3 | Section 3 |
| Bounded per-file `-fno-math-errno` experiments, with errno analysis, numerical validation and DSP comparisons | Done as far as the host allows | Section 4 |
| No global fast-math | None. The workflow still refuses value-changing options. | — |
| Recovery instructions: only the recovery firmware in `/Firmware` | Done | Section 1 |

## 3. Limits that remain

### Crash-record persistence

| Limit | Detail |
|---|---|
| One slot | A newer real fault replaces an older record that is still waiting. |
| Power | The short record is in the SNVS registers; the full record is in ordinary RAM. Both survive a restart. Whether the SNVS registers survive with the Tracker unplugged is **unknown** for this hardware. The full RAM record does not survive power-off, and the bootloader may overwrite it during a firmware update. |
| Short form | When only the SNVS copy survives, the report has `pc`, `lr`, `cfsr`, the fault type, four steps and the time. It has no fault address (`bfar`) and no stack pointer. |
| v1.20.1 as the reporting firmware | It reads the SNVS copy only (TWP-056), prints a boot-stage mark as type "?", and clears the registers as soon as it starts, before the report is written. |
| Before `main` | A fault before `main` is recorded by the crash recorder, not by the boot trace. A hang before `main` leaves nothing. |
| Release of a held record, **Build A** | Released when the report file could be **opened**. A write that then failed would lose the record. Accepted for Build A's test because Build A was approved as built. |
| Release of a held record, **Builds B and C** (`ebafd6e`) | Released only when the file opened, every byte was accepted, **and** the file, opened again after closing, is longer by exactly the report's length. Otherwise the record is kept and reported again at the next start. Tested: 8 cases (T8), 41 checks in all. |
| What "verified" still cannot show | That the card has physically finished writing. The check reads the size back through the file system; it does not re-read the text. |

### Constructor analysis (start-up audit)

| Limit | Detail |
|---|---|
| Exact | The two section checks (external RAM `.bss` and `.data` empty) are exact, and are enforced by the linker as well. |
| Heuristic | The constructor check follows registers in a straight line through each constructor and the functions it calls, three levels deep, including tail calls. |
| Not followed | Calls through pointers and virtual functions; anything deeper than three calls; addresses computed at run time or loaded from a table in RAM. |
| Not modelled | Branches inside a function (a register is assumed to keep its value along the listing), and whether a callee really uses an address it is handed (it is counted as a use, to be safe). |
| Tolerated by name | Two constructors unchanged from v1.20.1. A change to either needs the list revisiting. |
| Scope | Static constructors and the reset handler's tables. Code that `main` runs before the SDRAM controller is set up (`twCrashInit`, MPU, pins, clocks) is covered by reading, not by the tool; none of it refers to external RAM. |

## 4. `-fno-math-errno` experiment (TWP-060)

Scope: four files only (`JunoSynthVoice.cpp`, `ReeseSynthVoice.cpp`, `SubSynthVoice.cpp`, `ChiptuneSynthVoice.cpp`). Nothing adopted.

| Review 07 asked for | Result |
|---|---|
| errno dependency analysis | No code in `core/synth`, `core/libs/Audio`, `core/AudioEngine` or `core/source` reads or tests `errno`. |
| Numerical validation | The option's visible effect on the Tracker is that `lroundf` becomes one FPU instruction. A test compares the library routine with that instruction for **all 4 294 967 296 float values: 0 differ** (CI run 48169054273, mandatory on P4). The library routine in the test is a transcription; the CI report prints the disassembly of the `lroundf` actually linked, and it matches the transcription step for step, including the out-of-range path (`vcvt.s32.f32`). |
| The other effect | Repeated `powf` / `expf` calls with the same arguments are merged. Same function, same arguments, so the same value. |
| Deterministic DSP comparisons | JUNO, REESE and SUB were each built with and without the option from the same source and rendered: 637, 1 194 and 1 541 cases, 700 M samples, **0 differ** (CI run 48169008056, host). This shows the transformations the option allows leave the output unchanged; it is on the host's maths library, not the Tracker's. |

Still open: Chiptune has no render harness, so it has no comparison. Speed is unmeasured. A comparison on the Tracker's own maths library (loopback) is still needed before adoption.

## 5. Parallel development this round

| Priority (review 07) | Done | Evidence | Not done |
|---|---|---|---|
| CRAFTY optimisation | **Two candidates implemented** (TWP-061): the ladder and 303 filter's per-stage and output gains are worked out once per control tick instead of for every sample; LO-FI divides by a power of two, replaced by a multiply. CRAFTY is now in the DSP comparison. | CI run 48169008056: CRAFTY 5 782 cases, 676 286 720 samples, **0 differ** against the baseline. JUNO, REESE and SUB unchanged and still bit-exact (240.9 M, 222.2 M, 236.9 M samples). Three deliberate faults each detected (26.9 M to 118 M samples differ). | The gain is small (a few multiplies per sample per voice). CRAFTY's oscillator loop was already hoisted; larger gains would change the sound and need a decision. |
| Selective compiler optimisation | Validation of the `-fno-math-errno` experiment (section 4) | CI 48169054273 | Timing |
| Shared-buffer ownership and lifetime safety | Nothing new | — | Waits for the hardware watch figures |
| Granular envelope processing | Read: its six per-sample loops contain no double-precision or library maths | Code reading | No candidate. Needs a render harness for `AudioPlayMemory`. |
| Wavetable interpolation | Read: the loop is integer fixed-point. One candidate **identified, not implemented**: its counters are object members reloaded each sample; keeping them in locals for the block (TWP-062). | Code reading | Implementation and an old-against-new test |
| Sample playback hot loops | Nothing new beyond TWP-048 | — | As above |
| Audio graph processing | Not started | — | — |
| GUI and storage scheduling | Not started; no figures to justify a change | — | Hardware figures |

Plainly: CRAFTY and the compiler experiment moved; sample playback, audio graph and scheduling did not. The blocker for the sample-playback items is the same one each time, a host render harness for `AudioPlayMemory`, and that is the next piece of work.

Cost of the CRAFTY candidate in memory: four more floats in each CRAFTY filter. Measured in CI (run 48169008056, Tracker+): external RAM +64 B, ITC −104 B (the filter routine is smaller), DTC unchanged, flash +16 B. Sample memory unchanged.

## 6. CI runs this round (no duplicates)

| Run | Branch, commit | Purpose | Result |
|---|---|---|---|
| 48166507580 | `pkg/build-a-approved` `0c16731`, firmware from `7d78123` | Build A package with corrected recovery instructions | Success; firmware is the approved file |
| 48171851153 | `pkg/build-a-approved` `cc74c7c`, firmware from `7d78123` | Build A package: expected restart message explained | Success; firmware is the approved file |
| 48169083607 | `fix/ir-013-startup` `ebafd6e` (Build B configuration) | Verified-write change; start-up gate; tests | Success; 11 mandatory tests, crash/trace 41 + 13 checks |
| 48169054273 | `perf/p4-compiler-dsp` `9c8a24e` | `lroundf` validation; library disassembly | Success; 12 mandatory tests |
| 48169008056 | `perf/p1-synth-engines` `fbc0960` | CRAFTY candidates and comparison; option experiment | Success; 12 mandatory tests; all DSP verdicts bit-exact |

`perf/p2-memory`, `perf/p5-scheduling` and `perf/p6-bench-automation` were fast-forwarded to `ebafd6e`. Build B and C firmware will be rebuilt from the then-current head when Build A's result is in; no B or C package is offered now.
