# `fc60c05` on the Tracker+: results, two investigations, release gates (23 Dec 2026)

Source: the owner's results and ChatGPT's independent engineering review, as given in Jamie's brief (TASK.md). **The raw logs are not in the
repo and Claude has not read them.** Package `pkg/phase2-crafty-fc60c05`, CI 51398627006. No code changed, no build, no merge.

## Results

| Item | Result |
|---|---|
| Playback | 383,721 audio blocks (18.6 min) |
| CPU | weighted mean 21.8 %, peak 70.4 % |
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
**Next:** Jamie names the quiet patches and their part volume. Any change to a preset or default alters existing sound and needs his approval. No global gain change is proposed.

## TWP-077: long main-loop delays

**Status: not attributed.** The brief gives no figure, and the raw `/TwistedPerf.txt` is needed.

- **Known:** audio runs in its own interrupt, not in the main loop. With 0 overruns, 0 late callbacks and 0 streaming underruns, the log shows
  **no audio dropout** in the measured playback. A long pass can still delay the screen, buttons, MIDI out and stream refills (TWP-009).
- **From the code:** `loop_period` is the whole pass, start to start. `update_all` leaves out the profiler's own work after it: the heap and
  stack check once a second, and writing the report to the card (only while stopped). So a long `loop_period` with a short
  `update_all` is the diagnostic build measuring itself, or time outside `update()`, and is not evidence about the production build.

| In the report's `main_loop:` block | Points to |
|---|---|
| `loop_period` long, `update_all` short | profiler, or time outside `update()` |
| `file_mgr` long | card work: project load, saving, preset banks |
| `interface` long | screen actions: Library steps (up to 8 KB read for each wavetable file), Save As, Mutate |
| `display` long | screen drawing |
| `sd_stream` long | a blocking stream read (TWP-009) |
| `sd_stream_gap` long | the sum: how long streams went unserved; the one that matters for underruns |

A report closed by `play-stop` covers playback; one closed by `play-start` covers stopped time (loading, saving).
**Next:** the `main_loop:` blocks of this session, with each report's heading. No new hardware run.

## Release gates still open

| # | Gate | Who |
|---|---|---|
| 1 | Wavetable preset recalled after a restart: same sound, same file (TWP-074) | Jamie |
| 2 | Wavetable file missing: the Library says so and asks; file put back, it loads exactly (TWP-074) | Jamie |
| 3 | LFO 1 aimed at LFO 1 Rate: Save As works, reloads, sounds the same (TWP-075) | Jamie |
| 4 | Production image of `fc60c05` confirmed in use (the measurements come from the diagnostic image) | Jamie |
| 5 | MIDI clock in and out, or Jamie's waiver after ChatGPT's review | Jamie (no equipment) |
| 6 | Closure of TWP-067 and IR-013; the stack ruling; ruling on TWP-077 once the log is read | ChatGPT |
| 7 | Approval to release and to merge to `main` | Jamie |

**Not named in the results; ChatGPT to say whether they are gates:** Save As label inside its button (TWP-073); pop-up text (TWP-072);
SUB2 preset after save and reload; a synth patch loaded during playback (TWP-068); stepping through wavetable presets during playback;
"Edit > Save As keeps all".
**Not gates:** TWP-076, TG-152. **Not to be repeated:** everything under Results, and all earlier accepted tests.
