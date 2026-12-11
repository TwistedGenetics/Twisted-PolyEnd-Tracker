# TWP-F04 — SUB assessment and SUB v2 proposal (for independent review)

Branch `feature/sub-engine-v2` (firmware identical to fd914ed). Nothing here changes the firmware: no SUB code is
touched until this proposal is reviewed. TWP-F05 (128 presets) waits for the approved architecture.

Measurements: `tools/perf/dsp/sub_assess/run.sh` (host renders of the firmware's own SubSynthVoice.cpp,
`-ffp-contract=off`; full output reproduced by the script). Cost: `tools/perf/arm/run_engine.sh` (firmware compiler,
emulated Cortex-M7, 40 random cases). Instruction counts are estimates, not hardware time.

## 1. Assessment of the current SUB

| Area | Finding | Evidence |
|---|---|---|
| Pitch accuracy | Good: within 0.03 cents, notes 24–84 | §2 |
| Oscillators | Saw and pulse are polyBLEP (clean: off-series energy −56 to −48 dB undriven). **No sine or triangle.** The sub is a square (or 25 % pulse) | §5, code |
| A pure sub | Not achievable. A square through the ladder is either note-dependent in level (CUT 20, KEY 0: −11 dBFS at C2 to −31 dBFS at C4, 20 dB) or rich in harmonics (CUT 40: h3 −18 to −29 dB). No setting gives a flat level and h3 below −40 dB | §3 |
| Low-frequency level | '808 Sub' plays at −35 dBFS rms at C2, its fundamental 9 dB below its total: weak and inconsistent across the keyboard | §1, §3 |
| DC offset | No DC blocking. '-2 Oct 25%' sub mode: DC −0.148 (−16.6 dBFS); 'Square Sub' preset −0.12 at its output. Pulse widths off 50 % add smaller DC (−0.01 to −0.02 in 5 presets) | §1, §9 |
| Clean-sub SPLIT | Not clean. The driven band is `y − LP2(y)`, a first-order slope: at SPLIT 100 (245 Hz) the drive still gets 30 Hz at −12.6 dB and 50 Hz at −8.4 dB. Measured: drive with the split on still lifts the sub's h3 by 3.6 dB | §4 |
| Distortion / aliasing | No oversampling or anti-aliasing. Saw at drive 120, filter open: off-series energy Soft −38…−29 dB, Hard −35…−26, Fold −24…−15, Rect −28…−19 dB (notes 36–72) | §5 |
| Noise floor | A noise source is always fed into the filter (−66 dB, so the ladder can self-oscillate): −83 dBFS at the output with nothing on the mixer, −64 dBFS at drive 100 Hard. Under every note, and not deterministic | §6, code |
| Gain staging | Drive and crush come after the VCA, so the distortion fades as a note decays; levels vary widely between presets (rms −10.6 to −35 dBFS at C2) | §1, code |
| Note start / punch | Attack floor ~3 ms; no pitch envelope, no transient control. Fresh notes start at a fixed phase (saw at its zero crossing, sub at its edge) | §7, code |
| Repeated notes | The envelope restarts from its current level and the phases run on: the same note 40 ms into the release peaks **+3.3 dB** above a fresh note, waveform correlation 0.84. Fast jungle basslines get uneven peaks | §8 |
| Glide / legato | Mono, legato, portamento OFF/AUTO/ON, exponential glide: works as designed | code |
| CPU | Emulated M7: 34.6k–53.0k instructions per 128-sample block, median 40.8k (about 2 % of a block's budget at 720 MHz, as an instruction count). All in flash (35 KB), none in ITC | bench, map |

**Conclusion:** extra presets alone cannot fix SUB. The sub layer is the main gap: no sine, a leaky split, DC and
note-dependent level. Punch, repeated-note consistency and drive aliasing come after that.

## 2. Proposed SUB v2

### Compatibility (decision for review)
SUB v2 is a **separate engine type** ("SUB2"), appended after DX7 (`InstrumentTypeId::kSub2Synth`, appended to
`kSynthTypes`), as REESE, CRAFTY, SUB, JUNO and DX7 were added. Projects store the engine as an index into
`kSynthTypes`, so appending keeps every old project on the classic SUB, **bit-exact and unchanged**, with its 13
factory presets. No old SUB patch changes silently.

Rejected: a version parameter inside SUB. Old patches lack the parameter and load with its default, so the default
would have to be "classic", and new SUB instruments would then start classic too. Mixing two engines in one parameter
list would also make the patch layout harder to review.

### Signal flow (one mono voice, legato)
```
one master phase (note pitch, glide, pitch envelope) ──┬── SUB LAYER: sine / triangle / square, 0 / -1 / -2 oct,
                                                       │   + HARMONICS (Chebyshev T2 even + T3 odd on the sine:
                                                       │   exactly the 2nd/3rd harmonic, no aliasing)
                                                       │   → its own level → amp envelope → output (no filter, no drive)
                                                       └── UPPER LAYER: saw, pulse (PW, PWM), triangle, noise
                                                           → SPLIT high-pass (24 dB/oct, 40-300 Hz, or off)
                                                           → ladder low-pass (the current one) + filter envelope
                                                           → drive (Soft, Warm, Hard, Fold, Rect; ADAA1 on Hard/Fold)
                                                           → crush → tone → DC blocker → amp envelope → output
```
- **Protected low layer by construction**: the sub is generated clean and never enters the filter or the drive, so
  no crossover has to separate it again. The upper layer's high-pass only keeps it out of the sub's range (two TPT SVF
  high-pass stages, 24 dB/oct; 30 Hz is at about −48 dB with SPLIT at 120 Hz).
- **Phase**: both layers run from one phase accumulator, so their relationship is fixed. PHASE RESET: Free (as SUB) /
  every note / from silence only, with START PHASE 0–360° (sine starts at 0°: no click even with a 0.5 ms attack).
- **Pitch envelope**: AMOUNT ±48 st, DECAY 1–500 ms, exponential; the increment is interpolated across each 32-sample
  control tick (no zipper on fast decays). For 808s and punchy jungle basses.
- **Punch**: PUNCH adds a short decaying lift to the amp envelope (time 2–40 ms); CLICK sets the attack to 0.5 ms
  with a 90° start (a deliberate transient).
- **Repeated notes**: RETRIGGER Smooth (as SUB) / Hard (a 1 ms ramp to zero, then a fresh start), so repeated notes
  hit the same peak.
- **Drive before the VCA** (option POST/PRE, default PRE for v2): the character stays constant as the note decays.
- **Anti-aliasing**: first-order antiderivative anti-aliasing (ADAA1) on Hard and Fold, where §5 shows the worst
  aliasing; Soft and Warm stay plain. No oversampling unless the prototype shows ADAA1 is not enough.
- **Noise floor**: no continuous noise. One small impulse into the ladder at note start seeds self-oscillation.
- **DC**: the sub layer is DC-free (sine, triangle, 50 % square); a 1-pole DC blocker (~5 Hz) on the upper layer only,
  so the sub's phase at 30 Hz is untouched.
- **Output gain**: layers normalised so a full sine sub at LEVEL 100 peaks at −6 dBFS; the final clamp stays as SUB's.

### Parameters (51, in 10 sections)
| Section | Parameters |
|---|---|
| Preset | Preset |
| Sub | Wave (Sine/Tri/Square), Octave (0/−1/−2), Level, Even (T2), Odd (T3) |
| Upper | Saw, Pulse, Pulse Width, PWM, PWM Rate, Triangle, Noise, Octave (0/+1) |
| Pitch | Pitch Env Amount, Pitch Env Decay, Phase Reset, Start Phase, Glide, Portamento, Transpose |
| Punch | Punch, Punch Time, Click, Retrigger |
| Filter | Split, Cutoff, Resonance, Env Amount, Key Track, Accent |
| Filter Env | Attack, Decay, Sustain, Release |
| Drive | Drive, Type, Pre/Post, Crush, Tone |
| Amp | Attack, Decay, Sustain, Release, VCA, Velocity, Level |
| LFO | Shape, Rate, Depth (cutoff), Key Reset |

Value ranges and display formats follow SUB's (TwistedPresetVoice: continuous values as offsets from the preset,
choices starting on "Preset"), so the preset browser and the future Mutate engine treat both the same way.

### Sound modes (preset categories for TWP-F05)
Pure sub · Harmonic sub · 808 · Punchy Jungle · Dark D&B · Garage · Acid · Distorted · Deep House. Each starts from a
defined mode preset; the 128 presets follow the TWP-F05 table and the same validation as CRAFTY's library.

### Estimated cost (to be measured on the prototype before anything is committed)
| Stage | Estimate, instructions per sample |
|---|---|
| Today's SUB (measured median) | ~319 (40.8k per block) |
| + sine (5th-order polynomial) and T2/T3 | +15 |
| + triangle (polyBLAMP) | +10 |
| + pitch envelope interpolation | +3 |
| + split high-pass, 2 SVF stages (upper layer) | +28 |
| + ADAA1 (Hard/Fold only) | +15 |
| + DC blocker | +4 |
| − the always-on noise source | −8 |
| **SUB v2, all features on, Soft drive** | **~371 (47.5k per block, +16 %)** |
| **SUB v2, Hard/Fold with ADAA1 (worst case)** | **~386 (49.4k per block, +21 %)** |

Still one voice, in flash like SUB (no ITC needed: 3,248 B free there is kept). Flash about +30 KB (code, 128
presets). No sample memory, heap, external RAM or idle cost (an idle voice returns at once, as SUB does).

## 3. Plan after review
1. Prototype SUB2 on this branch; measure with `sub_assess` (extended to SUB2) and `run_engine.sh`; confirm the cost
   estimate and the aliasing gain from ADAA1, or change the design.
2. Classic SUB: `run_dsp_checks.sh` and `compare_arm.sh` must show 0 differences (its source does not change).
3. Then TWP-F05: the 128 SUB2 presets, through the offline validator shared with CRAFTY's library.

## Questions for the reviewer
1. A separate engine type (recommended) rather than a version parameter?
2. ADAA1 on Hard/Fold, with oversampling only if the prototype shows ADAA1 is not enough?
3. Drive before the VCA as SUB2's default (the classic SUB keeps it after)?
4. Remove the continuous noise floor in SUB2 (an impulse seeds self-oscillation)?
