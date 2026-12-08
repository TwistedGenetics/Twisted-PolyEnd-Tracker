# IR-013: Diagnostic firmware did not start (root-cause investigation and corrective action)

| Item | Value |
|---|---|
| Status | **Open. Probable cause identified from the binaries. Not confirmed on hardware. Owner flashing is suspended until independent review.** |
| Failed firmware | `TrackerPlus_PERF_edea604.ptf`, SHA-256 `afef11af11f14e330142a12f6928e2b6c25647f1996119b920b572770d1e85ae` |
| Commit | `edea604c9473c3001ae57cafedb86b311b6a7b32` (`perf/p6-bench-automation`) |
| CI run | 47082449547 |
| Reported | 2026-12-08, by the product owner |
| Severity | Critical (unit unusable until recovered) |
| Production firmware and bootloader | Not modified. `main` is unchanged at `1dff845`. |

## 1. What happened on the unit

- Installation reached 100 %.
- The Tracker+ did not restart by itself. Display black, no button or pad lit.
- The smoke test never ran.
- The owner restored v1.20.1 with the recessed reset button. Normal operation returned.

So the recovery path worked as designed, and the fault is in the diagnostic firmware's start-up, not in the benchmark itself.

## 2. Finding in one paragraph

The failed firmware writes to external SDRAM **before `main()`**, in two places. The SDRAM controller is only set up **inside `main()`**. v1.20.1 does neither of these writes. This is the only difference found in the code that runs before `main()`, and a fault there fits every symptom. It was introduced by the developer (Claude) when profiler and runner data were moved out of fast RAM into external RAM. It is **the probable cause, not a proven one**: what the processor does on such a write depends on the state the bootloader leaves the memory controller in, and the bootloader cannot be read. Section 6 lists what would confirm or refute it.

## 3. How the firmware starts (from the source)

`platforms/imx/startup/startup_mimxrt1051.cpp`, `ResetISR`, in order:

1. Interrupts off, stack pointer set, internal RAM banks configured. `SystemInit()` (`system_MIMXRT1051.c`): FPU on, **vector table (VTOR) pointed at this firmware's own table**, watchdogs disabled, instruction cache on.
2. **Copy every `.data` section** listed in the linker's table.
3. **Zero every `.bss` section** listed in the table. The table includes external RAM (`.bss_RAM4`, `linkerScript.ld` lines 49–50). Internal DTC `.bss` is zeroed first, external RAM last.
4. Fill the stack with its watermark.
5. **Run the C++ static constructors** (`__libc_init_array`).
6. Interrupts on, call `main()`.

`platforms/imx/source/PlatformTrackerIMX.cpp`, `main()`:

1. `twCrashInit()`
2. `BOARD_ConfigMPU()`, `BOARD_InitBootPins()`, `BOARD_InitBootClocks()`
3. `BOARD_InitBootPeripherals()` → `SEMC_init()` → `SEMC_ConfigureSDRAM(...)` (`platforms/imx/board/peripherals.c:247–251`). **This is where the SDRAM becomes usable.**
4. USB, timers, display start, platform, application.

Two consequences:

- Anything in external RAM `.data` or `.bss`, and any static constructor that touches external RAM, is executed at steps 2, 3 or 5: before the SDRAM controller is configured by this firmware. The build also sets `XIP_BOOT_HEADER_DCD_ENABLE=0`, so the image carries no boot-time memory configuration of its own.
- The firmware's own fault handlers are active from step 1. A fault at step 3 would go to the crash recorder (`TwistedCrash.cpp`), which saves a short record in the SNVS registers and **restarts the unit**. The restart runs the same code and faults again. The result is an endless loop of restarts, each a fraction of a second, that never reaches the display: a black screen with nothing lit. To the owner this is "did not restart".
- If the write hangs instead of faulting, the result looks the same, because the watchdogs are off.

The stock code follows a rule that is nowhere written down: **every** external RAM object is declared `__NOINIT(EXTERNAL_RAM)`. There are over a hundred such declarations and not one `.bss` or `.data` object in external RAM. `strInstrument` in `mtStructs.h` even has its default member values commented out (`// = 0`, `// = 2048`), which is what one does to stop a constructor running on an SDRAM object.

## 4. Evidence from the binaries

A start-up audit tool was written (`tools/perf/startup_audit.py`). It decodes the reset handler's tables from the linked image, lists what is in external RAM `.bss`/`.data`, and traces each static constructor for external RAM addresses. It was run by CI on three images. Two audit-only branches were made so that the stable and the failed source could be audited **without changing a line of firmware source** (they add only the tool and a report step).

| Image | Branch (commit) | CI run |
|---|---|---|
| v1.20.1 source (`1dff845`), known good on hardware | `audit/ir-013-stable-1.20.1` (`b63c733`) | 48139436832 |
| Failed source (`edea604`), profiling build | `audit/ir-013-failed-edea604` (`8d9dfe9`) | 48139465290 |
| Corrected, three build levels | `fix/ir-013-startup` (`15ec684`) | 48139706502, 48139723673, 48139741327 |

### 4.1 The reset handler's zero-fill table

| | v1.20.1 | Failed `edea604` |
|---|---|---|
| Zero, internal DTC | 131 676 B at `0x20007000` | 131 684 B at `0x20007000` |
| Zero, internal ITC | 0 B | 0 B |
| Zero, internal OC | 27 212 B at `0x20200000` | 27 244 B at `0x20200000` |
| **Zero, external RAM** | **0 B** | **25 348 B at `0x80000000`** |
| Copy to external RAM | 0 B | 0 B |
| `.noinit_RAM4` starts at | `0x80000000` | `0x80006320` |

What the failed build has in external RAM `.bss`:

| Address | Size | Object | Added for |
|---|---|---|---|
| `0x80000000` | 68 | `scratchWatch` | P2 scratch-buffer watch |
| `0x80000048` | 3 888 | `Profiler::init()::windowStore` | profiler windows |
| `0x80000f78` | 8 232 | `Profiler::init()::slotStore` | report slots |
| `0x80002fa0` | 48 | `tagText` | runner |
| `0x80002fd0` | 112 | `hasher` | runner (SHA-256) |
| `0x80003040` | 4 804 | `runner` | runner state |
| `0x80004304` | 8 192 | `hashBuffer` | runner |

### 4.2 Static constructors

| | v1.20.1 | Failed `edea604` |
|---|---|---|
| Constructors that are not in the other image | — | `_GLOBAL__sub_I__Z18twistedBenchUpdatev` (TwistedBench.cpp), `_GLOBAL__sub_I__ZN8Profiler8instanceE` (Profiler.cpp) |
| Constructors that write external RAM | **none found** | **`_GLOBAL__sub_I__Z18twistedBenchUpdatev`** |

The failed build's constructor, from the CI disassembly:

```
600b3312: ldr r4, [pc, #28]        ; r4 = 0x80002fa0
600b3314: movs r2, #32
600b3316: ldr r1, [pc, #28]
600b3318: add.w r0, r4, #48        ; r0 = 0x80002fd0 = hasher
600b331c: bl  __memcpy_veneer      ; copy 32 bytes into external RAM
600b3326: strd r0, r1, [r4, #80]   ; store into external RAM
600b332a: str r3, [r4, #88]        ; store into external RAM
```

That is `TwSha256() { reset(); }` running for `TW_BENCH_BSS TwSha256 hasher;`. It would run before `main()` whichever section the object was in.

In v1.20.1 two constructors mention an external RAM address. Both only store the address as a pointer in an internal RAM object (`measureBuff = measureBuffer`, `editorInstrument = &sampleEditInstrument`). The tool flags the second as "passes to a call" because the address is still in register r3 when `memset` is called; `memset` takes three arguments (r0–r2), and the destination of that call is in internal RAM. The context is printed in the CI log.

### 4.3 What this shows, and what it does not

Shown, from the linked images:

- The failed build performs a 25 348-byte write to `0x80000000` at step 3, and a constructor write at step 5.
- v1.20.1 performs neither.
- This firmware configures the SDRAM controller later, in `main()`.

Not shown:

- That the write faults or hangs on this hardware. If the bootloader happened to leave the SDRAM controller configured, the writes would succeed. Nothing in the stock code relies on that, which suggests it is not the case, but it is an inference.
- That nothing else is also wrong. The failed build has never run past this point, so later stages of the profiling build are untested on hardware.

## 5. Each area the review asked about

| Area | Finding | Status |
|---|---|---|
| Start-up and initialisation sequence | Section 3. Two pre-`main` external RAM writes in the failed build. | **Probable cause** |
| External SDRAM initialisation | Configured in `main()`, after `.bss` zeroing and constructors. Same in v1.20.1; unchanged by the developer. | Part of the cause |
| Static memory placement and zero-initialisation | `__BSS(EXTERNAL_RAM)` used for seven objects; one with a constructor. | **Probable cause** |
| Linker configuration | The script and memory map are unchanged from v1.20.1. The script has always had an external RAM `.bss` output section and listed it in the zero table; the stock code simply never put anything in it. No region overflows: ITC 128 112 of 131 064 B, DTC 352 580 B, SDRAM 67 094 792 of 67 108 864 B. | Not a cause in itself; a trap |
| Profiler initialisation and calibration | Runs in `Tracker::init`, well after the display start function. Uses `malloc` (3.9 KB) and `new Profiler`. A failed `malloc` is handled; a failed `new` would not be (the default `operator new` does not return null). Cannot explain a black screen by itself unless the display comes up later than assumed. | Not excluded; tested by build B |
| TwistedBench initialisation | Its normal initialisation is in the main loop. Its **static constructor** is one of the two pre-`main` writes. | Part of the probable cause |
| Watchdog and hard-fault handling | Watchdogs are disabled at reset (`SystemInit`), so nothing restarts a hung start-up. The crash recorder's handlers are active from step 1; a fault while zeroing external RAM is recorded and the unit restarts, into the same fault, without end. Either way: black screen. | Explains the symptom; limitation recorded (TWP-054) |
| Stack and heap during start-up | Heap size and stack size unchanged. DTC use +8 B against v1.20.1, stack margin 7 868 B. | Unlikely |
| Differences between the binaries | Section 4 for the pre-`main` path. Otherwise: flash 2 300 284 → 2 331 292 B, ITC +456 B, OC +32 B, SDRAM contents +25 376 B, two more constructors. | Size itself not excluded (see 6) |

Other candidates considered:

| Candidate | Why it is not the leading explanation | Excluded? |
|---|---|---|
| Image size or packaging (bootloader limit, last-sector bug noted in `PlatformTrackerIMX.cpp`) | Same packaging path as v1.20.1; the 16 KB end padding is present; the bootloader reported 100 % | No. Builds A, B and C step the size up (2 301 828, 2 314 612, 2 331 564 B) |
| A fault after `main()` starts | The crash recorder would have restarted the unit, probably repeatedly, and v1.20.1 would have written a report at its next start | No. `/TwistedCrash.txt` on the card would show it (section 6) |
| A CI or toolchain difference | Same workflow and compiler as the v1.20.1 release | Build A tests it |

## 6. What would confirm or refute the cause

1. **No flashing needed:** the file `/TwistedCrash.txt` from the SD card, if it exists. v1.20.1 writes a report at its next start if the previous run left a fault record or an abnormal reset reason.
   - **A "hard fault" or "bus fault" entry "after 0 s" with `pc` just above `60030000`** (the reset handler's zero loop sits directly after the vector table): this would confirm the hypothesis directly.
   - An entry with `pc` elsewhere: the fault was at another place, and the address says where. That would point away from this hypothesis.
   - No new entry, or "restarted without a record": the write hung instead of faulting, or the record did not survive the recovery. Inconclusive.
2. **After independent review only:** the corrected builds of section 8, in order. If build A or B starts, and the failed build did not, the cause is confirmed as far as a black-box test can.
3. A debugger on the unit would settle it directly. None is available.

### 6a. Evidence received: the owner's crash log (review 07 addendum)

Two identical entries: "Twisted Tracker v1.20.1: restarted without a record, reset reason 00000002". Reset reason 2 is `SRC_SRSR` bit 1, `lockup_sysresetreq`: a CPU lockup or a software restart; the register does not say which. No record survived. **Inconclusive:** consistent with the hypothesis, no further support for it, and possibly nothing more than the software restart that follows every firmware installation. Full reading: REVIEW_07_STATUS.md §0.

### 6b. Build A passed on hardware (2026-12-08)

`TrackerPlus_BOOT_7d78123.ptf` started and ran normally on the owner's Tracker+. This validates the build pipeline, the boot trace and the release-flag instrumentation. It does not test the cause: Build A has no profiler data in external RAM. Build B (profiler, corrected placement) is that test.

## 7. Corrective action (`fix/ir-013-startup`, commit `15ec684`)

Not merged anywhere. Based on `edea604`.

| Change | File | Purpose |
|---|---|---|
| Profiler windows, report slots and the scratch watch are `__NOINIT(EXTERNAL_RAM)` and are cleared in `Profiler::init` | `core/source/Profiler.cpp` | Nothing in external RAM `.bss`. `Profiler::init` runs after the SDRAM is set up. |
| The scratch watch ignores calls until it has been cleared and switched on | `Profiler.cpp`, `TwistedPerf.h` | No use of uncleared memory |
| Runner data is `__NOINIT(EXTERNAL_RAM)`, cleared on the runner's first main-loop call. The "cleared" flag is in internal RAM. | `core/source/TwistedBench.cpp` | As above |
| `hasher` is raw storage; the object is constructed in it on first use | `TwistedBench.cpp` | Removes the pre-`main` constructor |
| `ASSERT(SIZEOF(.bss_RAM4) == 0)` and the same for `.data_RAM4` | `platforms/imx/linker/linkerScript.ld` | The link fails if anyone does this again. Adds nothing to the image. |
| Start-up safety gate: `startup_audit.sh --strict` | `.github/workflows/build.yml`, `tools/perf/` | CI fails if a new constructor touches external RAM |
| `TWISTED_NO_BENCH` | `TwistedBench.cpp/.h`, workflow input `bench_runner` | A profiling build with the benchmark runner compiled out |
| `TWISTED_BOOT_TRACE` | `TwistedCrash.cpp`, `PlatformTrackerIMX.cpp`, workflow input `boot_trace` | Records the last start-up stage reached (below) |

Audit of the corrected images (CI): external RAM `.bss` 0 B, `.noinit_RAM4` back at `0x80000000`, no new constructor touches external RAM. Host tests pass (profiler in four configurations including the new "ignored before switch-on" case; runner 248 checks, 0 failed).

### Boot trace

Inside `main()` only, the firmware writes the number of the stage it has reached into the SNVS general-purpose registers, in the same layout the crash recorder already uses. If start-up stops, the next firmware to start, **including the v1.20.1 recovery firmware**, reports it in `/TwistedCrash.txt` (v1.20.1 prints it as type "?" with `pc` = the stage). After 5 s in the main loop the mark is cleared.

| Stage (`pc`) | Reached |
|---|---|
| 1 | `main()` entered |
| 2 | Board set up: MPU, pins, clocks, SDRAM controller |
| 3 | Hardware and display started |
| 4 | Platform ready |
| 5 | Application ready (includes `Profiler::init` and calibration) |

Limits: nothing is traced before `main()`, by design (no new code was added to the earliest start-up path). No stage mark therefore means "did not reach `main()`"; a fault there leaves the crash recorder's own record instead. The registers keep their contents through a reset; whether they survive the way the unit is powered during recovery is unverified.

### Deliberately not changed

- The reset handler, `SystemInit`, the bootloader, the memory map, heap and stack sizes, sample memory.
- A fault before the display starts gives an endless silent restart loop (TWP-054). Breaking that loop would need new code in the earliest start-up path, so nothing is proposed until the cause is confirmed.

> **Superseded by review 06.** The three builds below (`15ec684`) must not be used. The current builds, the Build A package and the six pre-flash checks are in **REVIEW_06_PREFLIGHT.md**. Two statements in this document were corrected by that work: the boot trace's "cleared after 5 s in the main loop" was in fact 5 s of uptime (now fixed), and section 6 item 1 should add that a v1.20.1 report never contains the fault address (TWP-056).

## 8. Proposed diagnostic builds (do not flash before review)

All three are from `fix/ir-013-startup` `15ec684`. Tracker+ figures.

| Step | File | SHA-256 | Contains | Flash | DTC | ITC | CI run |
|---|---|---|---|---|---|---|---|
| A | `TrackerPlus_BOOT_15ec684.ptf` | `2f645d181b58bd64e99699c251743cca7c8ab305da8396c41a76eb7bd2a53c2a` | Release flags + boot trace. No profiler windows, no runner. Differs from v1.20.1 by counters on failure paths and the trace. | 2 301 828 B | 352 572 B (+0) | 127 688 B | 48139706502 |
| B | `TrackerPlus_DIAG_15ec684.ptf` | `901290b5eeab5bea5500859bb24551e849abe9f34724e00d513e7ff778bc3da8` | **Minimal diagnostic build:** profiler and `/TwistedPerf.txt`, boot trace, **benchmark runner compiled out** | 2 314 612 B | 352 580 B (+8) | 128 112 B | 48139723673 |
| C | `TrackerPlus_PERF_15ec684.ptf` | `a37b468b21aa817542f26e242609a52c1d1ffbc4841707e724dccccc30dcd766` | B + benchmark runner (smoke-only package, as before) | 2 331 564 B | 352 580 B (+8) | 128 112 B | 48139741327 |

Each step adds one layer. What each outcome would mean:

| Outcome | Meaning |
|---|---|
| A starts | The build pipeline and the release-flag instrumentation are sound on hardware (never shown before) |
| A does not start | The fault is not specific to the profiling code; `/TwistedCrash.txt` after recovery gives the stage |
| B starts | Profiler initialisation, calibration and reporting are sound; with the failed build's result, the external RAM placement is confirmed as the cause |
| B does not start, with a stage 4 mark | Fault inside application start-up, most likely profiler initialisation |
| C starts and the smoke test passes | The runner is sound; measurement can begin |

If a step fails: recover with the reset button as before, keep the unit powered between the failure and the recovery if possible, and send `/TwistedCrash.txt`.

## 9. Evidence preserved

- The failed firmware and package: artifact `hardware-test-package` of run 47082449547 (GitHub keeps it until 2027-03-03). The developer's environment cannot download artifacts, so **the owner's downloaded copy should be kept**; its hash is at the top of this page.
- The failed source, unchanged, with its audit: `audit/ir-013-failed-edea604`.
- The stable source, unchanged, with its audit: `audit/ir-013-stable-1.20.1`.
- CI log extracts for all five runs are in the review bundle (`ci_evidence/`).

## 10. Which other builds have the same defect

| Build | External RAM `.bss` | Affected |
|---|---|---|
| Profiling (`TWISTED_PERF`) builds, Tracker+ and Tracker Mini: `f7ada60`, `a89491c`, `edea604`, P2 `9f043d2`, P5 `2233966` (each uses more SDRAM than the baseline; `edea604` audited). The earliest one, `27e1349`, was not re-checked and is treated the same. | Yes | **Yes. None may be flashed.** `edea604` is the only one that ever was. |
| Release-flag builds of the programme branches (P1 `28c1b12`, P3 `86ed54f`, P4 `a280afc`, P6 release) | No | Not by this defect. None has been run on hardware either. |
| Original Tracker (MK66) | No external RAM | No |
| v1.20.1 and `main` | No | No |

P2 and P5 must take the correction before any profiling build from them is used. P1, P3 and P4 are unaffected and continue.

## 11. How this got through, and what changes

- The developer assumed "external RAM `.bss` is zeroed at start-up" was a convenience, and wrote that in a code comment, without checking when the SDRAM controller is set up. The data was moved to external RAM to protect the stack margin in fast RAM (TWP-032), and that move was reported as an improvement.
- Every check was on the build machine. Nothing checked what runs before `main()`.
- The review 05 submission said the runner and package were untested on hardware. It did not say that **no build from these branches had ever been started on a Tracker**, which was the larger risk.

Changes:

1. The rule is now written down and enforced twice (linker and CI): nothing in external RAM `.data`/`.bss`, no constructor touching external RAM.
2. The first hardware step for any new branch is a start-up check with the smallest build (A), before anything else is asked of the owner.
3. Hardware instructions will say what a failed start looks like and what to send back.

## 12. Requested from the reviewer

1. Is the probable cause accepted on this evidence, or is more needed before any flashing?
2. Is the corrective change acceptable, including the linker `ASSERT` and the boot trace's use of the SNVS registers?
3. Should the build order be A → B → C, or should A be skipped to save the owner one flash?
4. Is the owner's `/TwistedCrash.txt` (section 6, item 1) wanted before any flashing is authorised?
