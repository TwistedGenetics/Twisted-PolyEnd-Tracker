# Review 06: checks before further owner flashing

| Item | Value |
|---|---|
| Status | **All six checks answered with evidence from CI. No build has been started on hardware. Flashing remains suspended until the reviewer clears Build A.** |
| Corrected branch | `fix/ir-013-startup`, head `1a0fb5d2d238a32be1fe42adad484e3d0b8c774a` (replaces `15ec684`) |
| Root cause | Still a hypothesis: premature external SDRAM access. Not confirmed on hardware. |

## Summary

| # | Review 06 asked | Result | Evidence |
|---|---|---|---|
| 1 | Boot-trace register handling cannot destroy real crash evidence | Two weaknesses found and corrected; now tested | `tools/perf/test_crash_trace.cpp`, 33 checks; CI |
| 2 | The trace-clearing timer measures time after start-up, not uptime | **It measured uptime. Corrected.** | Same test, cases T1 and T2 |
| 3 | Deferred external RAM initialisation completes before every consumer | Yes, by construction; consumers listed; one hardening change | Table below; profiler test T22 |
| 4 | Start-up audit shown on deliberately defective images | See section 4 | `test/ir-013-audit-selftest`, six CI builds; audit self-test |
| 5 | Mandatory host-test and DSP-test failures reach the CI conclusion | **They did not. Corrected, and one masked DSP failure path found.** | Three deliberate-failure CI runs |
| 6 | Dedicated Build A recovery and testing package | Built by CI | Artifact `start-check-package-build-A`, run 48145641262 |

## 1. Boot-trace register handling

The crash recorder keeps a short record in six SNVS registers. The boot trace uses the same registers.

Weaknesses found in the `15ec684` version:

| Weakness | Effect | Correction |
|---|---|---|
| At start-up the recorder copied a waiting record into RAM and cleared the registers at once. The boot trace then wrote stage marks into them. If that start failed before the report reached the card, the earlier record was gone. | Real evidence lost by a second failure | With the boot trace, a real record **stays in the registers** until its report has been written to the card (`twCrashReportDelivered`). No stage mark is written while one is held. |
| The full record in RAM was never accepted at the next start: its check word was computed before the magic word was set (TWP-056). This is in v1.20.1 too. | Only the short form (no fault address) was ever reported | Order corrected; the full record is now usable when RAM survives |

Rules now enforced, each with a test:

| Rule | Test |
|---|---|
| A stage mark is written only when the registers hold no real record | T5 |
| A real fault always replaces a stage mark | T4 |
| "Start-up finished" removes only a stage mark, never a real record | T5, and the no-trace build |
| A held record is released only after the report was written; not if the card write failed | T5 |
| A stage report from the previous start is reported once and does not block tracing | T3 |
| With the full RAM record intact, the report has the fault address | T7 |
| Without `TWISTED_BOOT_TRACE` the trace does nothing and the recorder behaves as before | second build of the test, 5 checks |

One limit remains and is by design: there is one slot. If a second real fault happens while an earlier record is still held, the newest replaces it (T6).

The test builds the firmware's own `TwistedCrash.cpp` against a stand-in register header and simulates restarts with and without RAM surviving. Six deliberate faults put into the code were each caught (1 to 7 failing checks).

## 2. The clearing timer

`15ec684` cleared the stage mark when `millis() > 5000`. That is time since the timer started, so a start-up that took longer than 5 s was marked "finished" on the first pass of the main loop. **The reviewer's concern was correct.**

Now `twBootLoopTick(now)` records the time of the first main-loop pass and clears the mark 5 000 ms after that, with wrap-safe arithmetic.

| Case | Result |
|---|---|
| First pass at 20 000 ms of uptime: mark still present at 20 000 and 24 999, cleared at 25 000 | Pass (T1) |
| Millisecond counter wraps during the 5 s | Pass (T2) |
| The old rule put back deliberately | Caught: 3 checks fail |

## 3. Deferred external RAM initialisation and its consumers

Everything the programme places in external RAM, and every way it is reached:

| Object | Cleared / constructed | Consumers | Why none can run first |
|---|---|---|---|
| `windowStore`, `slotStore` (profiler) | `Profiler::init`, in `Tracker::init`, after `main` has set up the SDRAM | Audio interrupt: `startMeasuringAudio`, `stopMeasuringAudio`, `engineRendered`, `handoffIfRequested`. Main loop: `update`, `serviceReport`, `takeClosedWindow`, `pendingReports` | All go through the pointers `windows` / `slots`. Those are null in a new `Profiler` and are set by `attachStorage`, which `init` calls **after** the clear. Every consumer checks for null. |
| `scratchWatch` | `twScratchWatchReset`, from `Profiler::init` | `twScratchUse` (file browser, editor, plug-in loader, exporter, SD stream); the report formatter | `twScratchUse` returns at once until the reset has run (flag in internal RAM, zeroed at reset). The formatter runs only when a report exists, and is guarded by the same flag. |
| `runner`, `tagText`, `hashBuffer`, `hasherStore` (benchmark runner) | First call of `twistedBenchUpdate`, from the main loop | Only code inside `TwistedBench.cpp`, all reached from `twistedBenchUpdate` → `runner.update()`. The file exports nothing else. | The clear is the first thing `twistedBenchUpdate` does, behind a flag in internal RAM. |

Hardening added: `Profiler::init` now detaches the storage (`timer`, `windows`, `slots` set to null, then an interrupt fence) **before** clearing it, so the argument also holds if `init` were ever called twice.

Test T22 (profiler host test, under AddressSanitizer): a profiler with a timer but no storage attached, which is the state from power-on until `init` attaches it. Every entry point above is called repeatedly; nothing is touched and no report appears.

Build A contains none of these objects (no profiler windows, no runner).

## 4. Start-up audit shown on defective images

Two kinds of evidence.

**a. Self-test of the trace** (`tools/perf/test_startup_audit.py`, runs in every CI build as a mandatory test): seven hand-written constructors in the disassembler's format.

| Case | Expected | Result |
|---|---|---|
| Pointer to external RAM stored in an internal object (what v1.20.1 does) | Pass | Pass |
| Direct store into external RAM | Caught | Caught |
| Address handed to `memcpy` (the IR-013 constructor, from the real disassembly) | Caught | Caught |
| Address built with `movw`/`movt`, then written | Caught | Caught |
| Address only passed to a function | Caught | Caught |
| Register reused before the store | Pass | Pass |
| Internal RAM only | Pass | Pass |

**b. Deliberately defective firmware images**, built by CI from `test/ir-013-audit-selftest` (the corrected source plus one test file, never merged, never an artifact for flashing):

__DEFECT_TABLE__

Also on record: the real failed build `edea604` (CI run 48139465290) fails the audit on both counts, and v1.20.1 (run 48139436832) passes.

Limit, unchanged: the constructor check is a straight-line register trace of each constructor and the functions it calls directly. It is a strong check, not a proof.

## 5. Test failures and the CI conclusion

**Before this change, a failing host test or DSP comparison did not fail the workflow.** The tests ran inside the reports step, which always ended with success. The developer read the exit statuses by hand.

Now:

- `tools/perf/mandatory_tests.sh` runs every mandatory test. Any failure, or a test that cannot be built, ends the step with an error.
- The workflow step "Mandatory host tests" has no "continue" condition. When it fails, the firmware artifacts and the hardware packages are **not published**.
- Mandatory tests: profiler (4 configurations), analysis tool, on-unit SHA-256, benchmark runner, crash recorder and boot trace (2 configurations), start-up audit self-test, loopback analyser; on P1 also the DSP comparisons; on P3 also the playback arithmetic test.

A second defect was found while doing this (TWP-057): in `run_dsp_checks.sh` the comparison's result was piped into `grep`, and the script tested `grep`'s exit status. **A "NOT BIT-EXACT" verdict would not have failed the script.** No past result is affected (every recorded verdict was read from the log and was BIT-EXACT), but the check could not have failed. Corrected to use the comparison's own exit status.

Demonstration, by making one test fail on purpose (`selftest_break` workflow input):

| CI run | Branch | Deliberate failure | Workflow conclusion | Failed step | Firmware artifact published |
|---|---|---|---|---|---|
| 48145677120 | `fix/ir-013-startup` | benchmark runner test | **failure** | Mandatory host tests | No |
| 48145689067 | `fix/ir-013-startup` | crash recorder test (both configurations) | **failure** | Mandatory host tests | No |
| 48147531864 | `perf/p1-synth-engines` | DSP comparison (one bit of one sample per block changed in the candidate's render) | **failure**: 3 × "NOT BIT-EXACT", "overall: FAIL" | Mandatory host tests | No |
| 48145641262, 48147520414 | same branches | none | success | — | Yes |

The start-up gate is a separate step and also fails the workflow (section 4b).

## 6. Build A package

Artifact **`start-check-package-build-A`** of CI run **48145641262** (`fix/ir-013-startup`, `1a0fb5d`).

| File | SHA-256 |
|---|---|
| `1_BUILD_A_FIRMWARE/TrackerPlus_BOOT_1a0fb5d.ptf` | `67ef387e0c3bdb7e8d403d5ba25205ef3a2065480f9c1ac390f32dac351cc811` |
| `2_RECOVERY_FIRMWARE/TrackerPlus_Twisted_1.20.1.ptf` | `3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da` |
| `3_SD_CARD/Firmware/` | the same two files |
| `4_TOOLS/verify_package.py`, `INSTRUCTIONS.html`, `MANIFEST.sha256` | in the manifest |

- Nothing else is in it: no benchmark files, no profiler, no runner. CI fails the package if any other file is present, and verified it (6 package files, 2 card files, 0 problems).
- The same firmware hash came out of three separate CI runs of this commit (48145641262, 48145677120, 48145689067), so the build is reproducible.
- The instructions cover: what to copy off the card first (`/TwistedCrash.txt`), the hash check, what a good start and a failed start look like, how long to wait, recovery, and exactly what to send back in each case.
- Build A against v1.20.1 on the Tracker+: flash 2 302 060 B (+1 776), DTC 352 572 B (+0), ITC 127 688 B (+32), OC 27 244 B (+32). External RAM `.bss` 0 B.

## Hardware sequence (review 06)

A → B → C. Build A is not skipped. Each stage needs the reviewer's clearance, the owner's own action, and a successful result before the next. Packages for B and C are **not** offered until A has passed. All evidence from a failed start is kept.

| Stage | Firmware (`1a0fb5d`) | SHA-256 | CI run |
|---|---|---|---|
| A | `TrackerPlus_BOOT_1a0fb5d.ptf` | `67ef387e0c3bdb7e8d403d5ba25205ef3a2065480f9c1ac390f32dac351cc811` | 48145641262 |
| B | `TrackerPlus_DIAG_1a0fb5d.ptf` | `2944ed783dffc68db772c51b6e35abab9630769643a454c1557b9076c5a76ed9` | 48145652963 |
| C | `TrackerPlus_PERF_1a0fb5d.ptf` | `85d8920ead90075a2377d9522de433bc065e2dd4ccea651df97cf38af6241358` | 48145665205 |

The `15ec684` builds of review request 6 are superseded and must not be used. No earlier profiling firmware may be flashed.
