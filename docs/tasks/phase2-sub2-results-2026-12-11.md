# TWP-F04 / TWP-F05 — SUB2 built, measured, 128 presets (for independent review)

Branch `feature/sub-engine-v2`. SUB2 is a separate engine appended after DX7 (`InstrumentTypeId::kSub2Synth`, last in
`kSynthTypes`), as approved. **Classic SUB is untouched and bit-exact** (`compare_arm.sh fd914ed`: sub 0/120, and
crafty, juno, reese, graph, voice 0 differing; `run_dsp_checks.sh`: PASS). Proposal and assessment:
`phase2-sub-v2-proposal-2026-12-11.md`.

## What was built (`core/synth/engines/Sub2SynthVoice.cpp`)
As the approved proposal, with these decisions for review:
- **51 values in 9 sections** (Sub, Upper, Pitch, Punch, Filter, Filter Env, Drive, Amp, LFO). The 51st is
  **Legato** (On: overlapping notes slide, as SUB; Off: every note starts again), part of "improved glide/legato".
- **Sub layer**: sine (the SDK's polynomial, about −124 dB), triangle (2-point polyBLAMP), square (polyBLEP); EVEN
  and ODD are T2/T3 of the sine. No filter, no drive.
- **Upper layer** at the master phase × 1/2/4/8 (one accumulator: the layers keep their relation). Split: two TPT SVF
  high-passes, Q 0.707. Drive before the VCA by default (Drive Position: Pre/Post). DC blocker 5 Hz on the upper only.
- **Drive types**: Soft, Warm (new: soft curve plus a little 2nd harmonic), Hard and Fold with **ADAA1**, Rect (as
  SUB). Fold's period by `floor`, not `fmod` (no library call).
- **Phase reset**: Free (the phase runs on, even from silence), Every Note, From Silence; Start Phase 0–357°.
  **A fresh start on a sounding voice** (Every Note, or Retrigger Hard) first takes the level to zero in a straight
  line over 2 control ticks (**1.45 ms**; the proposal said 1 ms), then starts. Click: 0.73 ms attack from 90°.
- **Pitch envelope** ±48 st and **Punch** (up to +4 dB) fall exponentially; their times (1–500 ms, 2–40 ms) are
  **time constants** (to 37 %). The increment is interpolated across each 32-sample tick (glide and pitch envelope).
- **No noise floor.** The ladder is seeded at each fresh start; self-oscillation was validated (below).
- **Gain**: a full sine sub at Level 100 (no accent) peaks at −6.0 dBFS; output clamp as SUB.

## Measurements (`tools/perf/dsp/sub2_assess/run.sh`, host renders, `-ffp-contract=off`)
| Check | SUB2 | Classic SUB / note |
|---|---|---|
| Tuning, sub sine/triangle/square, 8–131 Hz | within ±0.17 cent (±0.03 from 16 Hz) | 0.03 cent |
| Sine purity, harmonics 2–10 | −112 dB at 65 Hz, −119 dB at 131 Hz | the window limits the lowest notes (−61 dB at 8 Hz) |
| EVEN / ODD 127 | H2 / H3 at −6.0 dB, other harmonics ≤ −48.5 dB | new |
| Aliasing, saw 880 Hz, drive 100 (off-series energy) | Soft −26.2, Warm −27.6, **Hard −34.4 (−23.4 without ADAA1), Fold −22.8 (−13.1 without)**, Rect −16.4 dB | ADAA1: +11.0 / +9.7 dB |
| ADAA1, drive jumping every 8 blocks | finite, no spikes | |
| ADAA1, near-zero input differences (30 Hz low-passed) | finite; within 3.3e-3 of the plain curve | |
| DC, the 10 mode presets (sustained) | ≤ −79 dBFS; 808 −58.6 (a decaying note's mean) | SUB: −0.148 in one mode |
| Low end after the drive (upper alone, split 144 Hz, <60 Hz) | −65.7 (Rect) to −77.2 dB (Soft) below the sub | SUB split leakage −12.6 dB at 30 Hz |
| Repeated notes (8, still sounding) | Every Note + Hard: peak spread 0.02–0.03 dB, correlation ≥ 0.975 | SUB: 0.41 dB, correlation −0.33 |
| Clicks: energy > 1 kHz at note starts | **Every Note: −55.5 dB**; Free + Hard −36.3; Start 90° from silence −36.4 | SUB −35.3 dB |
| Split high-pass (noise, Welch) | 144 Hz: −10.5 at 120, −28.5 at 60, −35.1 at 30 Hz | measurement floor ≈ −35 dB |
| Envelopes | Attack 0/30/60/90: 1.0/2.5/20/178 ms (10–90 %); pitch env −12 st/82 ms: −4.5 st at 82 ms (exp. −4.4); Punch +3.6 dB | |
| Self-oscillation, no noise (Res 127) | every note the same level; half level after 51 ms (cutoff 70), 232 ms (40) | SUB with noise: 63 / 280 ms |

Free + Hard and a 90° start from silence are as SUB (the level returns at a non-zero phase); Every Note is the
click-free reset.

## Cost (emulated Cortex-M7, firmware compiler, `run_cost.sh`; estimates)
| | Instructions per 128-sample block |
|---|---|
| The 128 presets | mean median 51.3k; largest block median 51.7k, highest 59.7k |
| Everything on (triangle sub + T2/T3, 4 upper sources, +1 oct, split, Res 127, crush, tone, LFO, glide, pitch env) | Soft 67.3k, Warm 67.9k, Hard 68.6k, **Fold 70.7k**, Rect 68.2k |
| Classic SUB (engine_bench, 120 random cases) | median 40.8k, largest 57.1k |

**Above the proposal's estimate** (49.4k worst): everything-on is 70.7k, +24 % over classic SUB's largest. One mono
voice. The pure-sub presets cost about 20k (no ladder).

## Memory (local build, firmware compiler)
ITC 127,816 B (**+0**), DTC +216 B (the engine's parameter-handler table, as every engine has), OC +0, external RAM
+0, flash +49.6 KB (code and 128 presets). ITC hot and cold scans: the same as fd914ed.

## TWP-F05: 128 presets (`tools/sub2_presets`)
`make_presets.py` (deterministic, the same output every run) writes `Sub2Presets.inc`: Init, then the 9 sound modes
(Pure Sub 12, Harmonic Sub 14, 808 16, Punchy Jungle 18, Dark DnB 18, Garage 14, Acid 12, Distorted 12, Deep House 11),
each the mode preset and variations drawn from its ranges (`presets.py`). Every sound is rendered by the engine at
C3–C5, velocity 127 (accent): finite, level set to −3 dBFS peak, sustained DC < −50 dBFS, not silent, and not a
near-duplicate (spectrum and envelope). 174 tried, 47 skipped (near-duplicates 46, DC 1).

## For review / Jamie
1. Worst-case CPU above the estimate (70.7k vs 49.4k): accept, or limit (e.g. no ADAA on the post-VCA path)?
2. The 1.45 ms fade before a fresh start (proposal: 1 ms), and time constants for pitch envelope and Punch.
3. Listening: the 128 presets on hardware (with the integrated candidate).
