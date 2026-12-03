# Memory Recovery Proposals (exploratory)

Review 02 asked whether these targets are feasible:
- 16–24 KiB free ITC
- 24–32 KiB DTC safety margin
- 8–16 MiB recoverable SDRAM without unapproved sample-capacity cuts

They are exploratory targets. **Nothing here has been changed.** Every proposal needs measured heap and stack figures, then owner approval: FlexRAM, the heap size and the memory map are an established part of the firmware.

Data: CI linker figures and the static scan `TrackerPlus_memory_hotspots.txt` (`2eac23b`, release flags).

## 1. Where the fast RAM is decided

The RT1051 has 512 KB of FlexRAM in sixteen 32 KB banks. The firmware's own reset code sets the split, not the bootloader (`platforms/imx/startup/startup_mimxrt1051.cpp:658`, `IOMUXC_GPR_GPR17 = 0xAAAAABFD`):

| Use | Banks | Size | Used (release) | Free |
|---|---|---|---|---|
| OC | 1 | 32 KB | 27 244 B | 5 524 B |
| ITC | 4 | 128 KB (131 064 B usable) | 127 688 B | 3 376 B (3.30 KiB) |
| DTC | 11 | 352 KB | 352 572 B | 7 876 B (7.69 KiB) = stack slack |

DTC contents (release):
- heap: 138 752 B (`_HeapSize` 0x21E00)
- stack: 20 480 B
- static data: about 191 KB in symbols. The largest:
  - `internalRamReverbBuff` 32 KB (reverb delay line, deliberately in DTC)
  - `instrumentPlayer` 22 KB
  - the audio block pool (`AudioMemory(80)`, 20.8 KB)
  - `engine` 10 KB
  - USB mass-storage buffers 8 KB
  - `cPatternEditor::trackerPattern` 4.7 KB

The block pool and `instrumentPlayer` are used on every audio block and stay.

## 2. ITC target: 16–24 KiB free

| Option | Gain | Cost / risk | Feasibility |
|---|---|---|---|
| A. Move one FlexRAM bank from DTC to ITC (GPR17 + `memory.ld`) | +32 KiB ITC | DTC −32 KiB, paid for by a 32 KiB smaller heap. Firmware start-up code and linker only (not the bootloader). | **Feasible only if** the measured `heap_free_min_bytes` over B15/B16 stays above ~48 KiB, i.e. 32 KiB plus a 16 KiB safety margin. Unknown until the hardware session. |
| B. Cold-code relocation out of ITC | small | Speed of whatever is moved | The scan found almost no cold code by name (HOTSPOTS H-09). Candidates would be engine kernels for rarely used engines (drum/cymbal/hi-hat variants, about 5 KB), and only if the E-suite shows the move costs nothing measurable. Not "indiscriminate". |
| C. `Sequencer::play_microStep` (5 988 B) to flash | ~6 KiB | Runs in the audio interrupt once per micro-step, not per sample; the I-cache may hide the cost | Experiment: measure B03/B14 with and without |

**Assessment:** 16–24 KiB free ITC is reachable only through option A, or A plus C. It depends on heap headroom that has not been measured.

## 3. DTC target: 24–32 KiB safety margin

The margin is the slack between the heap and the stack (MEMORY_BUDGET.md §1). It grows only if DTC contents shrink.

| Option | Gain | Risk |
|---|---|---|
| D. Smaller heap (`_HeapSize`) | up to the measured unused heap | Allocation failure: the firmware restarts with a crash record. Needs B15/B16 heap minimum and a margin. |
| E. Move the USB mass-storage request buffers (8 KB) out of DTC | 8 KiB | DMA and cache coherence: the buffers need non-cacheable, DMA-reachable memory; OC has only 5.4 KB free. Needs a careful review. |
| F. `s_debugConsoleState` (1.8 KB, non-cacheable section) | 1.8 KiB | Same coherence check |

**Assessment:** options A and D both draw on the same heap headroom. Reaching **both** targets (+16 KiB ITC and +24 KiB DTC margin) needs about 64 KiB of the 138 KiB heap to be unused at its low point, plus E. If the hardware session shows less, one target has to give way, and the owner chooses which.

## 4. SDRAM target: 8–16 MiB without cutting sample capacity

| Item | Size |
|---|---|
| SDRAM | 64 MiB |
| Resident sample memory (`externalRamSampleMemory`) | 58.56 MiB |
| **Everything else** | **5.40 MiB** |

The largest non-sample users:
- `externalRamDelayBuff` 1.5 MiB
- `externalRamScratchBuff` 768 KiB
- `craftyPool` 744 KiB
- `s_voiceRingBuffers` 512 KiB (streaming)
- `undoPatternBuffer` 321 KiB
- `s_instrumentWaveformPeaks` 225 KiB
- `namePool` 200 KiB
- `undoSongBuffer` 160 KiB
- `craftyUser` 144 KiB

**Assessment:** the 8–16 MiB target **cannot be met** without touching sample memory: even freeing every non-sample buffer gives at most 5.40 MiB, and most of those are in use.

A realistic exploratory figure is **0.5–1.5 MiB**. It would come from overlaying buffers that are never used at the same time, for example the scratch buffer with the file-manager or export buffers, or the undo buffers with the import buffers. Each overlay needs a proof that the two users never overlap.

Any larger figure needs an owner decision on sample memory, which the restrictions forbid without workload testing and approval.

## 5. Protection (review 03)

**No change is made to the FlexRAM allocation, the heap size, the stack size or resident sample capacity without independent review and owner approval.** Everything in sections 2 to 4 is a proposal. None of the workstream branches touches `IOMUXC_GPR_GPR17`, `_HeapSize`, `_StackSize`, `memory.ld` or `SAMPLE_MEMORY_SIZE`.

## 6. Shared scratch buffer: lifetime analysis (started, read-only)

`externalRamScratchBuff` is 768 KB of SDRAM (`core/source/Tracker.cpp:26`). Its users, by code reading:

| User | Range | Taken when | Released when |
|---|---|---|---|
| SD stream buffer (`mtAudioEngine.cpp:268`, `sdStream.init`) | 0 – 320 KB | set up once at start-up; when `sdStream` actually uses it has not been traced yet | not established |
| Project file browser name list (`fProjEdit.cpp:643`) | from 0 | Project → Open / Save As browser | when the browser closes |
| Synth editor patch-file list (`SynthEditor.cpp:675`) | from 0 (256 names × 81 B, then pointers) | patch file list open | when the list closes |
| `.ptfx` scan list (`ptfx_manager.cpp:65`) | from 0 | plug-in scan | end of scan |
| `.ptfx` code buffer (`ptfx_loader.cpp:54`) | 0 – 128 KB | a sample-editor effect is loaded | not established |
| `.ptfx` work area (`ptfx_loader.cpp:69`) | 128 – 768 KB | while the effect runs | end of processing |
| Exporter (`mtAudioExport.cpp:35`) | from 0 | during export | end of export |

Five users start at offset 0. They are safe only if no two are live at the same time. That has not been proven for:
- the SD stream buffer (set up once, at start-up) against any of the others
- the `.ptfx` code buffer against a browser opened while an effect is still loaded

This is recorded as TWP-042. Next step: for each user, find every entry and exit path, and write down which screens and operations can be open together. Only pairs proven disjoint can be considered for reuse, and only pairs proven overlapping are bugs.

## 7. Dynamic SDRAM allocation (investigation)

Question from review 03: could SDRAM be handed out on demand, so that features that are not in use do not hold memory?

| Buffer | Size | Used only when | Could it be allocated on demand? |
|---|---|---|---|
| `craftyPool` + `craftyUser` | 888 KiB | a CRAFTY part exists | Possibly. Sample memory would have to give the space back when a CRAFTY part is created, which is a sample-capacity change at run time: needs owner approval. |
| `externalRamDelayBuff` | 1.5 MiB | delay send above zero | No: switching it on during playback must not allocate. |
| `undoPatternBuffer`, `undoSongBuffer` | 481 KiB | editing | No obvious trigger to release. |
| `s_voiceRingBuffers` | 512 KiB | streaming instruments exist | Possibly, per project load. |
| `s_instrumentWaveformPeaks`, `namePool` | 425 KiB | always | No. |

A dynamic scheme helps only if resident sample memory may grow and shrink with what a project uses. Sample memory is one fixed block today, so this is a design change to sample capacity and stays a proposal. The realistic first step remains proven non-overlapping reuse (§6), expected at 0.5–1.5 MiB.

## 8. Proposed order

1. Hardware session 1: heap minimum and stack high-water over B15 and B16 (and the whole package run).
2. With those figures, a concrete bank and heap proposal (A + D) for owner approval, each step measured with the B-suite.
3. Overlay analysis for SDRAM (P2), reported as a list of proven-disjoint buffer pairs before any change.
