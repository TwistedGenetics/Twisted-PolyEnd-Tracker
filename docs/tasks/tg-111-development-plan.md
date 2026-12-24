# TG-111 development plan: CRAFTY wavetable browser (24 Dec 2026)

**Planning only; not authorised to build.** The design is approved by Jamie. Separate from the v1.21.0 release: a new branch from the released commit. Findings and limits: tg-111-crafty-wavetable-browser-proposal.md.

## 1. Design (approved)

| Row | Example | Jog |
|---|---|---|
| Table 1 Folder | `Virus TI2` | Changes folder, picks its first file. First choice: `Off (Bank)` |
| Table 1 File | `Growl 07` | Within the folder; stops at both ends. SHIFT: ten at a time, stopping at the ends |
| Table 1 Status | `12/128 Loaded` | Read only |

The same for Table 2. Names over 23 characters keep both ends: `Very Long Na~ Take 02`.
**States:** `Scanning`, `Loading`, `Loaded`, `Missing`, `Not a WAV`, `Bad format`, `Read error`, `Silent file`, `No voice`.
With Off, the File and Status rows show `-`. Folder and Status are screen rows only: **no new patch parameter, no format change**.

## 2. Faults to correct

**TWP-078: files look missing during a re-scan.** The scan clears every "on the card" mark first. Change: the scan writes a second mark (a spare bit of the same byte), and the old marks and order stay in use until the scan ends. A file due to load
before the first scan ends waits as `Scanning`; it is not given up. If a scan fails, the old list stays.

**TWP-079 (new, also in v1.20.1): a damaged index can swap wavetables.** `saveNew()` ignores a short write, and `loadIndex()` accepts a last line with no line end. The next name is then joined to it and later numbers move.
Simulated on the computer: after two restarts, numbers saved for `C/three` and `D/four` played each other's files.
- **Who is affected:** projects and synth patches, which store numbers. Library presets store paths and are safe.
- **Cause needed:** a full card, a card error, or a file edited by hand. A power cut alone should not do it, because the new length is recorded only when the file closes (from the code, not tested).
- **Change:** check every write; finish an incomplete last line before adding to it; if the index exists but cannot be read, give out no numbers and say so. Existing numbers never change.

**Also:** a read error in the middle of a folder looks the same as its end, so the remaining files seem missing. The reader must report the two separately.

## 3. Reading folders in slices

- **Shared access:** the directory reader (`nesDir`) is used by nothing but this scan, so it can stay open between passes.
- **While it is open:** it takes one of FatFs's 24 file locks, and that folder cannot be renamed or deleted. If the card is removed or mounted again, the next read fails: stop, keep the old list, start again later.
- **Never touch the card while a stream read is running.** That check exists (`isAsyncReadBusy`) but only once at the start; it must come before each card operation.
- **One slice a pass, limited by time and by count.** A pass makes one kind of card operation, then returns to the main loop, which refills streams.
- **Order:** by folder, then name, so sub-folders no longer split their parent. Files are put in place one by one, and only if the list changed. Today every re-scan sorts everything again: about 60,000 name comparisons for 4,000 files, changed or not (counted on the computer).
- **Loading a file** is also one long pass today: five frames, about 1.5 million filter steps. Split it into one frame a pass, with **bit-identical** waves.
- **Writing the index:** at most 64 lines a pass.

## 4. Budgets

Only the first column is known. The limits are proposals to be confirmed or changed by the Stage 0 measurements.

| | Known today | Limit for TG-111 |
|---|---|---|
| Audio interrupt | mean 22.3 %, peak 79.5 % playing | **No new code in it.** Same ITC, same callers |
| One browser pass (scan, load or index) | Not separated in the logs; `file_mgr` reached 110–141 ms in long playback | 5 ms target, 20 ms at most |
| SD gap a stream can survive | 371 ms held; gaps of 592–1,042 ms seen from other work | TG-111 adds no gap over 20 ms |
| One card operation | **Not known** | Measured in Stage 0: a single read cannot be cut short |
| External RAM free | 28,148 B production, 15,316 B diagnostic | No net growth is the aim; up to 1 KB only with approval |
| ITC, DTC, heap, sample memory | ITC 127,816 of 131,064 B | +0 |
| Deepest call chain | 7,272 B, accepted for `fc60c05` only | Not deeper, and aimed under 6,144 B in new code |

**Correction to the proposal:** it said the folder list could reuse the scan's own 34 KB. It cannot, because that memory is in use during a re-scan while the screen still needs the folders. Instead, folder positions (1 KB) can replace part of `sortPos` (8 KB),
which a search of the ordered list makes unnecessary. To be proven in Stage 1.

## 5. Stages (each: ChatGPT's review, then Jamie's approval)

| Stage | Work | Size (estimate) | CI | Jamie |
|---|---|---|---|---|
| **0 Measure** | Diagnostic-only timers: folder read, single card operation, file load, index write. No change in behaviour | about 100 lines | 1 | 15 min, own card |
| **1 Correct** | TWP-078, TWP-079, separate read errors, sliced scan and load, new order | 350–500 lines, plus tests | with 2 | – |
| **2 Screen** | Three rows, names, SHIFT, states | 250–350 lines, plus tests | 1 | 20 min |
| **3 Finish** | Messages at the limits, manual page | about 100 lines | with 2 if possible | – |

Two CI runs (the last took 37 minutes) and two sessions on the Tracker, if nothing fails. Reviews set the pace, not the coding. Stage 1 can be released alone if the faults should not wait for the screen.

## 6. Risks

| Risk | Guard |
|---|---|
| Wavetable numbers change | Test: existing index files give the same number for every path, before and after |
| Sound changes | Waves byte-compared with `fc60c05` for every accepted WAV type; `run_dsp_checks.sh` |
| One slow card operation passes the limit | Stage 0 measures it. If it is over 20 ms, ChatGPT rules before Stage 1 |
| Screen rows confused with real parameters (macros, Mutate, Random, copy) | Rows hold no parameter number; tests for each of these actions |
| Longer scans, as the work is spread out | `Scanning` shown; the old list stays usable |
| Unusual letters in names (card names use code page 437) | Tested on the computer; if such a name cannot be opened, it is reported, not hidden |

## 7. Regression tests (on the computer, simulated card)

1. A re-scan at every step: stepping, loading and labels never change for files that are present.
2. Index: short write at every byte, no final line end, repeated lines, unreadable file, 4,000 lines.
3. Read error at every entry of a folder; card removed and put back mid-scan.
4. Order: nested folders, files at the top, upper and lower case, same name in two folders.
5. Navigation: both ends, SHIFT near an end, one-file folder, Off, a missing file.
6. Limits: 4,001 files, 513 folders, 200 KB of names, paths of 167, 168, 299 and 300 characters.
7. Every state, with broken WAVs: not RIFF, wrong bits, cut short, silent.
8. Old projects, patches, and version 1 and 2 banks load the same, and files saved here load in `fc60c05`.
9. Existing suites: `mandatory_tests.sh`, `compare_arm.sh`, `test_ui_text.py`, ITC scans, start-up audit.

## 8. Acceptance on the Tracker (Jamie's own folders; no files renamed or removed)

1. Folder, File and Status are readable. Files show without their folder, with the right position and total.
2. Jog stops at both ends of a folder; SHIFT moves ten.
3. An existing project and an existing Library preset show and play the same wavetables as before.
4. A long streamed sample plays while folders are browsed for two minutes: no gap heard. The log shows 0 underruns, 0 overruns, and no browser pass over the limit.
5. A small text file renamed to `.wav`, supplied in the package, shows `Not a WAV`; the sound carries on.

## 9. Approvals needed

ChatGPT: this plan, the budgets, and whether TWP-079 changes the order of work. Jamie: Stage 0 (code and one CI run). Nothing starts before v1.21.0 is out, unless Jamie says otherwise.
