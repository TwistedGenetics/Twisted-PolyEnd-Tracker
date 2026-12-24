# `fc60c05` on the Tracker+: results, two investigations, release gates (23 Dec 2026)

Source: the owner's results and ChatGPT's independent engineering review, as given in Jamie's brief (TASK.md). **Raw `/TwistedPerf.txt` read and
checked by Claude on 23 Dec:** 105 records, all checksums valid, 101 of them from `fc60c05` in two start-ups. Every figure below matches it. `/TwistedCrash.txt` was not supplied. Package `pkg/phase2-crafty-fc60c05`, CI 51398627006. No code changed, no build, no merge.

## Results

| Item | Result |
|---|---|
| Playback | 383,721 audio blocks (18.6 min) |
| CPU | weighted mean 21.8 %, peak 70.4 % |
| Playback runs | 50, of which 43 are under 0.2 s; four long ones (696, 268, 106 and 22 s) hold nearly all the blocks |
| Longest audio interrupt hold in playback | 2,782 µs (a block lasts 2,902 µs); longest gap between blocks 3,971 µs, not counted late |
| Overruns, late callbacks, allocation failures, streaming underruns | 0 |
| Stack, most used | 9,549 of 20,480 B (47 %; 10,931 B never touched). Before: 9,341 B |
| SUB2 | rendering during the last sustained session (it was almost silent in the `9254890` run) |
| Save As and Random Save As (CRAFTY) | both work; Random presets appear in Library → My Presets |
| NOTE shortcuts, Pattern Editor | work |

The CPU mean is of this workload. It is not a like-for-like comparison with earlier builds, so no saving is claimed.
Stack: the build report left +784 B in the deepest chain, over a 6 KB limit, for ChatGPT to judge. Measured use rose by only 208 B; the brief does not state the ruling.

**NOTE shortcuts in the Synth Editor: TG-152, a proposed enhancement.** TWP-F01 covered the Pattern Editor only. Not a regression, not
approved for work, not a release gate.

## TWP-076: some synth patches quieter than samples

**Measured** with the engines' own source at `fc60c05`, built for the host (`tools/perf/dsp/render_engine.cpp`): every factory
preset, one note held 6 s, notes 36, 48 and 60, velocity 100 and 127. Below: note 48, velocity 100, engine output, fader at 0 dB.

| Engine (presets) | Peak dBFS: min / **median** / max | Loudest 400 ms, LUFS: min / **median** / max | Median peak after the default −9 dB fader |
|---|---|---|---|
| SUB (13) | −12.4 / **−6.7** / −3.7 | −26.3 / **−14.9** / −12.2 | −15.7 |
| SUB2 (128) | −13.6 / **−6.1** / −4.8 | −37.2 / **−26.7** / −17.6 | −15.1 |
| REESE (10) | −7.2 / **−6.5** / −4.1 | −13.0 / **−11.1** / −9.2 | −15.5 |
| CRAFTY (64) | −17.2 / **−7.0** / −0.6 | −33.7 / **−12.9** / −5.4 | −16.0 |
| JUNO (17) | −23.0 / **−17.8** / −12.3 | −46.0 / **−27.5** / −17.7 | −26.8 |
| DX7 (10) | −16.5 / **−14.4** / −10.0 | −30.1 / **−23.2** / −17.9 | −23.4 |

**Causes, in order of size:**
1. **JUNO and DX7 leave room for chords.** One note peaks 8–12 dB below the other engines.
2. **Synth parts start at −9 dB; samples start at 0 dB.** `Synth::kGainDefault = -9`. A sample at its defaults (volume 50, track 86, dry mix 86)
   is at unity to within 0.2 dB. A sample normalised to 0 dBFS therefore starts 15–16 dB above the median preset of the other engines, 23–27 dB above JUNO or DX7.
   v1.20.1 has the same default.
3. **Bass is heard as quieter than it measures.** SUB2's sounds peak at −6 dBFS but their loudness at note 48 is −27 LUFS, because the energy is
   low. Through small speakers they nearly vanish. This is hearing and speakers, not a gain fault.
4. **Preset to preset spread.** CRAFTY 28 LU, JUNO 28 LU. Quietest: JUNO Pluck, Jungle Stab, Acid Poly, Rave Stab (short sounds); CRAFTY factory preset 40 of 64.
5. **Pattern notes play synths at velocity 100, not 127,** unless the step has a volume (`getInstrumentVelo`, marked "todo" in the source).
   It costs 0–3 dB, and SUB and SUB2 never reach their accent (above 100).

No sign of a gain fault: every engine gives what its code sets.
**Not covered:** the owner's own patches (not named); Polyend's prebuilt engines; the owner's samples (0 dBFS above is the
ceiling, not a measurement); the master section; the level on the unit.
**Available today, no change needed:** the part fader goes to +12 dB, which is 21 dB above its default.
**Owner, 23 Dec:** cannot recall which patches, or their part volume. Left as measured; to be noted if heard again. Any change to a preset or default alters existing sound and needs his approval. No global gain change is proposed.

## TWP-077: long main-loop delays

**Status: located by part of the loop; the exact actions are not recorded in the log.** `fc60c05`, longest single pass in each run:

| Run | Longest pass | Where |
|---|---|---|
| Start-up, stopped (both) | 582, 535 ms | `file_mgr`: project load. The same in `f92b542` (581) and `9254890` (535) |
| 22 s of playback | **1,042 ms** | `interface`; also 592 ms in `file_mgr` |
| 696 s of playback | **792 ms** | **outside** the timed update; also 124 ms in `file_mgr` |
| 268 s and 106 s of playback | 110, 141 ms | `file_mgr` |
| 43 short runs | 11–14 ms | `file_mgr`: the diagnostic build writing its own report on Stop. Not in production |

- **No audio dropout:** audio runs in its own interrupt. 0 overruns, 0 late callbacks and 0 underruns in every record.
- **The 792 ms:** button and encoder handlers run from the hardware update, before `TrackerImpl::update()`, so a slow screen action started by a
  button or encoder counts in `loop_period` only. That fits, but the log does not name the action. USB and card detection run there too.
- **Candidates for the long screen actions,** from the code: Mutate's DC check (renders a 1 s note for each try, up to five), Save As to
  a bank, loading a patch or a Library preset with wavetable files. Not proven.
- **`file_mgr` at 110–141 ms in playback:** autosave (every 10 s when the project has changed) or CRAFTY's wavetable service. Not separated by the log.
- **Risk found: streamed samples.** The main loop refills them, and each voice holds 371 ms (`kRingFrames` 16,384). A stall of 592, 792 or 1,042 ms would
  empty it. No underrun was counted, so no streamed voice ran dry in this session; the log cannot show that any was playing at those moments.
  **This session does not prove that streamed samples survive these actions.**
- **Correction:** the first version of this document said report writing falls outside `update_all`. It is in `file_mgr`.

**For ChatGPT:** accept as a known limit, or ask for one short check: a long streamed sample playing while Mutate and Save As are used. No fix is proposed.

## TWP-068: a synth patch loaded during playback

Now measured. In the 268 s and 106 s runs the longest holds, 2,782 and 2,074 µs, come from `601cff1f`. That is the patch loader seen in `9254890` (`601cf377`), moved by
2,984 B, exactly this build's flash growth; the address was not looked up in the symbols. The 696 s run has 2,277 µs from `60111cfd` (not
identified; several engines were switched in that run). No late callback, but the margin is thin: 2,782 µs is 96 % of a block.

## Second session, 24 December 2026

Source: ChatGPT's review of the logs and Jamie's feedback (TASK.md). **Claude has not seen these logs;** the figures are as reported.

| Item | Result |
|---|---|
| Long streamed WAV sample | **PASS** |
| Busy project | No audible glitches noticed |
| CRAFTY preset with an external wavetable: save and reload | **PASS** |
| SUB2 preset: save and reload | **PASS** |
| Access Virus TI2 wavetables: sound changes once the jog wheel settles | **PASS** (by design: a file loads after 150 ms at rest) |
| Playback | 250,960 more audio blocks; mean CPU 24.4 %, **peak 79.5 %** |
| Overruns, streaming underruns, allocation failures | 0 |
| Stack, most used | 9,389 of 20,480 B (the highest so far stays 9,549 B) |
| Records | 9, all checksums valid (checked by ChatGPT) |

**To keep in view:**
- **One CPU peak of 84.7 % outside sequencer playback.** No overrun. It is above the plan's 80 % ceiling, which is set for the benchmarks; those were never run.
  The playback peak is 0.5 points below it. Earlier: 85.1 % on `f92b542`.
- **SD service gaps of about 800 ms during playback.** A streamed voice holds 371 ms.

**TWP-077 after this session: acceptance test passed, risk stays open.** Streamed playback worked and nothing ran dry. That does not make streaming safe in every case:
a voice that needs a refill during a gap longer than 371 ms would still run out. The record does not say whether the gaps came while a sample was streaming.

**Both sessions together:** 634,681 playback blocks (30.7 min), mean 22.8 %, peak 79.5 %, 0 overruns, 0 underruns, 0 allocation failures.

## Release gates (24 December)

| # | Gate | State |
|---|---|---|
| 1 | Wavetable preset recalled after a restart (TWP-074) | PASSED, 23 Dec |
| 2 | Missing wavetable file (TWP-074) | **Open: ChatGPT.** Not run on hardware; host tests only. Jamie will not rename files on his card |
| 3 | Slot aimed at its own source (TWP-075) | PASSED, 23 Dec |
| 4 | Production image runs normally | CONFIRMED by Jamie, 23 Dec |
| 5 | MIDI clock in and out | **Open: Jamie.** Test it, or waive it explicitly |
| 6 | Streaming (TWP-077) | Acceptance PASSED, 24 Dec; documented risk |
| 7 | Closure of TWP-067 and IR-013; the stack ruling | **Open: ChatGPT** |
| 8 | Not named in either session: Save As label inside its button (TWP-073), pop-up text (TWP-072), stepping through wavetable presets during playback, "Edit > Save As keeps all" | **Open: ChatGPT** to say whether any is a gate |
| 9 | Approval to merge to `main` and release | **Open: Jamie** |

**Not gates:** TWP-076, TG-152, TG-111. **New, for ChatGPT to rule on:** TWP-078 (wavetable files look missing during a re-scan; also in v1.20.1).
**Not to be repeated:** everything that passed in either session, and all earlier accepted tests.
**Closed as unanswerable:** Table 1 and Table 2 File on the patch behind the earlier Save As warning (Jamie cannot recall).

## Is `fc60c05` suitable? (Claude's recommendation; ChatGPT and Jamie decide)

**Yes, as the Phase 2 release candidate. Not yet as the stable release.**

- **For:** two sessions without an audio fault, both images run, every fix the owner checked works, and all of `fd914ed` is included. The released v1.20.1 still has the TWP-067 crash fault, so waiting has a cost.
- **Before "stable":** gates 2, 5, 7, 8 and 9. None is a known failure of `fc60c05`; they are untested items and rulings.
- **If MIDI clock is waived,** the release notes should say it is untested.
- **Known limits for the release notes:** long card or screen actions could interrupt a streamed sample (TWP-077); loading a synth patch while playing leaves little spare time (TWP-068); older firmware cannot open version 2 banks.
- **What a release still needs, not authorised:** merging `fix/phase2-crafty` into the Phase 2 branch, then `main`, the version number, and a release build. That build would be a new image, so its source must be shown to match `fc60c05`.
