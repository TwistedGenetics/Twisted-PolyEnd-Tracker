# Twisted PolyEnd Tracker — STATUS
_The front door for every chat. Under 40 lines. It only indexes: docs/engineering/, docs/tasks/ and docs/DEVELOPMENT_REGISTER.md win. Up to v1.21.0: docs/STATUS_HISTORY.md (hardware record, old rulings)._
_Updated 31 Dec 2026, 21:30. Rulings: TASK.md, latest 31 Dec 21:24. Roadmap: docs/MASTER_DEVELOPMENT_ROADMAP.md, its state docs/DEVELOPMENT_REGISTER.md (search it)._

## Where everything is
| What | Branch | Commit | State |
|---|---|---|---|
| **Published: v1.23.1** | `main` | `5f3e8eb1` | Tag `v1.23.1` is the same commit, 31 Dec 21:25. v1.23.0 + the repair of its start freeze (TWP-086, 087, Safe Boot). Hardware 6 of 6 and 12 of 12. docs/tasks/twp-086-start-freeze.md |
| **v1.23.0: FAILED** | `release/1.23.0` | `29d76f2c` | **Froze at every start on the Tracker. Never install or publish.** Replaced by v1.23.1 |
| **Next: v1.24.0** | `release/1.24.0` | `48738102` | `8863259d` (provisionally approved, 31 Dec 14:12) + the repair: docs/tasks/release-1.24.0.md. Not built on GitHub. Before a build: merge `main`, compare with v1.23.1 in `tools/release/accepted.sh` |
| **Project Archive** (high priority) | `feature/project-archive` | `a445dde5` | Milestone 11 + the repair. Check, Collect All, Verify, Restore, Relink: docs/tasks/project-archive.md. For review; in v1.24.0 or v1.25.0: open |
| Development | `feature/milestone-11` | `8827eb1c` | `754f0c3d` is the firmware source of v1.24.0, after it only guides. On top of `feature/milestone-10` `69a2d7a9` (provisionally approved 31 Dec) |
| Plugin synths | `feature/psyn-prototype` | `d1a04146` | Milestone 11 + the repair, isolated. Freeze guard waits for independent review: docs/tasks/psyn-prototype.md |
| These records | `feature/phase2-candidate` | | Docs and register only |
| Recovery | `recovery-files/v1.20.1` | `2258276` | Never delete, nor `built/v1.21.0` |

v1.21.0: tag on `ca2a076`. `release/1.21.0` `5a2c6ed` was `main` only from 29 to 30 Dec. v1.20.1: `1dff845`.

## Needs separate approval by Jamie
A paid GitHub build, publishing, merging into `main`. No hardware test and no production use of plugins before ChatGPT has reviewed the guard. No change of clock speed or FlexRAM. No sound change, no loss of sample memory, no new project format without approval.

## Limits now (Tracker+, v1.24.0's source)
ITC 129,792 of 131,064 B · **DTC 358,472 of 360,448 B, the next limit** (Project Archive: +16) · OC 28,840 of 32,768 B · external RAM 22 KB free · stack limit 6,144 B, only the CRAFTY library chain may use 7,272 B and does. Suite 55 of 55, v1.23.1 54 of 54, v1.24.0 57 of 57, Project Archive 58 of 58.

## Open
- **TWP-089:** Slice Auto missed close hits in fast breaks. Repaired on `fix/slice-auto`, for review, planned for v1.24.0: docs/tasks/twp-089-slice-auto.md. A real break (WAV) from Jamie would help.
- **Waiting for ChatGPT:** TWP-089; TWP-086, TWP-087 and Safe Boot (published before the review, on Jamie's yes); Project Archive review, and whether it goes into v1.24.0; plugin guard; 13 decisions in the register ("Needs a decision").
- **Never run on a Tracker:** Milestones 10 and 11, Project Archive, plugins; from v1.23.1 Safe Boot by itself and the repaired Move. The emulator has no data cache. MIDI clock is untested. No CPU saving is claimed.
- TWP-068 long holds (closed library) and TWP-077 (main-loop stalls up to 1,042 ms) stay open. TWP-078, 079 and 085 are fixed in v1.23.1. Details: `grep -n "TWP-0xx" docs/engineering/*.md`
- v1.20.1, the recovery firmware, still has the TWP-067 fault.
- Deferred: D7, OD-006, FlexRAM, CRAFTY DC blocker.

## For a new chat
- Worktrees and tools in the cloud workspace may be gone: clone, then `tools/perf/mandatory_tests.sh`. SUB and SUB2 factory presets are in **Edit → first tile → Preset**.
