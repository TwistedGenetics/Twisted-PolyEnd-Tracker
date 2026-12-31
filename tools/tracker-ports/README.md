# Tracker ports

Twisted Genetics sounds ported to the Tracker+, and a check that says when the other versions have moved on.

| Port | Made from | State |
|---|---|---|
| Horizon | Super-Massive, `mpc-sample` | Sample effect, not yet tried on a Tracker |
| Warp | Rollers_Bass, `mpc-sample` | Sample effect, not yet tried on a Tracker |
| Rollers | Rollers_Bass, `mpc-sample` | Playable synth plugin (`.psyn`), 32 presets, not yet tried on a Tracker |
| Hoover | TwistedGenetics-Hoover-, `mpc-sample` | Playable synth plugin (`.psyn`), 24 presets, not yet tried on a Tracker |
| Stretch Sampler | Twisted-Timestretch, `mpc-sample` | Not ported yet; already watched |

## Install
Build them (below), then copy `horizon.ptfx` and `warp.ptfx` from `build` into the card's `/Effects` folder (`/System/Effects` if your firmware uses that layout). Horizon needs Twisted firmware 1.22.0 or later: it uses 640 KB of working memory, and Polyend's own firmware allows an effect 384 KB.

## Horizon
Page 1: Mode, Time, Sync, BPM. Page 2: Fdback, Warp, Density, Mod. Page 3: Tone, Mix, Tail.
- Sync overrides Time. Set BPM to the song's: effects aren't told it. A delay over 800 ms is halved until it fits.
- Tail adds time after the sample for the reverb to ring out. The result is stereo, which takes twice the memory of mono.

## Warp
Page 1: Morph, To, Over, Warp. Page 2: Shape, Motion, Freq, Drive. Page 3: BPM.
- Over slides Morph to To once, from the start of the selection. Off holds Morph still.
- Motion moves by itself, in time with BPM. Below 100 Hz the sound is left alone.

## Rollers and Hoover
Need firmware with the `.psyn` plugin host. In Twisted firmware that is `feature/psyn-prototype`, which is not approved for a Tracker yet. When it is: the `.psyn` files go in `/System/Synths`, the `PLUG-` folders in `/Patches`; choose PLUG on the synth screen.
- Rollers has one voice, as on the MPC. Hoover has up to four with Play on Poly. The numbers of the controls are saved in projects: never move one.
- `shared/psyn/synth_voice.h` follows the MPC's `sxl_synth.h` by hand. When the check says that file changed, compare notes, filter, envelopes and modulation; its screens, recorder and preset store have no counterpart here.
- Left out: recorded knob moves, drawing single steps (the templates are there), and locking an LFO to the song position (Sync keeps the tempo; Sync Trig starts with the note).

## Has anything moved on?
`python3 tools/check_ports.py`

| It says | It means |
|---|---|
| UP TO DATE | Nothing to do |
| SOUND CHANGED | The engine changed: the port should follow |
| CONTROLS CHANGED | Knobs, presets or screens only: take what is useful |
| BRANCH GONE, HISTORY REWRITTEN | Merged or renamed: correct `ports.json` |

To follow a change: `check_ports.py --refresh warp`, then `tools/build.py`, then `test/test_ports.py`. If the change was looked at and nothing is needed: `--accept warp`.
`.github/workflows/check-ports.yml` runs the same check every Monday, once it is on `main`; a red run means something to look at.

## Build and test
    python3 tools/tracker-ports/tools/build_synths.py --kit <tracker-ce>/synth-plugin-sdk
    python3 tools/tracker-ports/test/test_synths.py --kit <tracker-ce>/synth-plugin-sdk --mpc-kit <mpc-plugin-builder-sdk> --mpc rollers=<Rollers_Bass>/mpc-sample/Rollers/src/Rollers.cpp --mpc hoover=<TwistedGenetics-Hoover->/mpc-sample/Hoover/src/Hoover.cpp
The second plays every preset next to the MPC's own plugin. `tools/rollers_presets.cpp` and `hoover_presets.cpp` make the `presets.json` files from the MPC versions' tables.

    python3 tools/tracker-ports/tools/build.py --sdk editor-fx-sdk
    python3 tools/tracker-ports/test/test_ports.py .
From the repository's root. The tests need `tools/fx/ptfx_arm.c`, which is on `feature/milestone-11` but not yet on `main`. Needs the ARM compiler, gcc, qemu-system-arm and numpy. `upstream` folders are unchanged copies: never edit them.
