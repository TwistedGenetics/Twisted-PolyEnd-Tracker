# Checkpoint, 1 January 2027, evening
Instruction: docs/specs/DEVELOPMENT_INSTRUCTION_2027-01-01_v1.25.0_build_and_v1.26.0.md. Nothing here is published or merged. Only v1.25.0 is built on GitHub.

## 1. Branches
| What | Branch | Commit | Mandatory suite | State |
|---|---|---|---|---|
| **v1.25.0** | `release/1.25.0` | `b687f922` | 62 of 62 on GitHub, 14 of 14 release checks, run 53178505083 | Waits for Jamie's 12 checks |
| **64 slices** | `feature/slices-64` | `3d9e9d75` | 62 of 63; the one failure was a test stub that did not know the new code, repaired in `3d9e9d75` and passed alone. Firmware source unchanged by it | Ready for review |
| **Plugin test firmware** | `diag/plugins` | `2046ddec` | 62 of 63 at `6ddf5cfe`; the failure was a name that the text test could not see after the merge, repaired in `2046ddec` and passed alone. All seven of Polyend's plugins pass its own tests | **Candidate for independent review**, then a separate yes to build |
| **v1.26.0** | `feature/v1.26.0` | `30a8af60` | 63 of 64 at `0f97a932`; the failure was the display test, which did not know the moved texts. Repaired in `30a8af60`, passed alone with the same pictures. Firmware source unchanged by it. Tracker Mini builds | In development |

## 2. Done, by roadmap ID
| ID | What | Where the player finds it |
|---|---|---|
| TG-013 | Up to 64 slices, way B. Octaves, copy, undo, save, archive, `.pti` with a companion file, older firmware with a message | docs/guide/Slices_64.md on its branch |
| TG-126, 127 | Ducking: a track's notes turn chosen tracks and synths down. Off by default; then the mixer is not touched, and the sound is as before | Master, Shift + Limiter |
| TG-133 | Eight mixer snapshots; now, at the bar or the pattern; with a fade; pads 1 to 8 | Master, Shift + EQ |
| TG-101, 102 | Export one section of the song, or its stems | File, Export, Part of Song |
| TG-109 | Morph between two sounds of a synth | Edit Patch, Shift + Save As |
| TG-115, partly | The envelope as a picture. Drawing in it is not there | Edit Patch, on Attack, Decay, Sustain, Release |
| TG-124 | Soft clipping of the mix was there already (stock) | Master, Saturation, Soft Clip |
| CE-009 | Plugins: own stacks, register check, boot-loop mark, watchdog, self-test | docs/tasks/psyn-prototype.md |

## 3. Memory (Tracker+), and the processor
| | ITC of 131,064 | DTC of 360,448 | OC of 32,768 | External RAM free |
|---|---|---|---|---|
| v1.25.0 | 129,792 | 359,020 | 28,840 | 23 KB |
| 64 slices | 129,784 | 359,096 | 30,376 | 14 KB |
| Plugin test | 129,792 | 359,536 | 28,840 | 20 KB |
| **v1.26.0** | 130,224 | **354,544** | 28,840 | 17 KB |

- **DTC: 4,560 B recovered** in v1.26.0: the texts of the Pattern screen are in external RAM now. 5,904 B are free, before 1,344.
- **ITC is the next limit:** 840 B free in v1.26.0. Ducking took 432 B, as it runs in the audio interrupt.
- No processor load has been measured on a Tracker. Ducking is one gain for each part and block. Plugin protection: about 1,130 instructions a call, by count.

## 4. Limits to know
- **64 slices:** the pads reach 48 at a time. A streamed sample has less ready for each slice when it has more slices; to be heard on a Tracker. Every further 16 slices cost about 1.5 KB of OC RAM, so 80 would fit; 96 would need the places moved to external RAM first.
- **Ducking:** follows notes, not sound; delay and reverb tails and separate stems are without it. A muted track triggers nothing.
- **Morph:** CRAFTY's knobs count from the preset; between two presets there is a jump at 50 %.
- **Section export:** begins without the tail of the part before.
- **Plugins:** the emulator has no data cache and no watchdog. Both are proven only on a Tracker. It is not a guarantee of audio deadlines.

## 5. To check on a Tracker
v1.25.0: 12 checks (release-1.25.0-checklist.md). Later: everything in section 2, and the plugin test with a second card.

## 6. Proposed v1.26.0
In: 64 slices, ducking, snapshots, section export, morph, envelope picture, DTC recovery. **Next, in this order:** extended conditional triggering, performance scenes, macro snapshots (TG-110), synth freeze and bounce to sample (TG-119, 135), filter picture (TG-116), variable-rate resampling. **Cost to be worked out first:** master EQ (TG-121), EQ for each track (TG-122): ITC is short, so they need room there first.
Not in: plugins.

## 7. For decision
- **ChatGPT:** review of `diag/plugins` `2046ddec` (`core/synth/psyn/PluginFence`, `PluginGuard`, `PluginCheck`, `PluginParts`), and of `feature/slices-64`.
- **Jamie, later:** one build of the plugin test firmware, after that review. He needs a second SD card.
