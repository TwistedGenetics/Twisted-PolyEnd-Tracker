# Twisted PolyEnd Tracker — STATUS
_The front door for every chat. Under 40 lines. It only indexes: docs/engineering/, docs/tasks/ and docs/DEVELOPMENT_REGISTER.md win. Up to v1.21.0: docs/STATUS_HISTORY.md (hardware record, old rulings)._
_Updated 1 Jan 2027. Rulings: TASK.md, latest 1 Jan 20:59. Roadmap: docs/MASTER_DEVELOPMENT_ROADMAP.md, its state docs/DEVELOPMENT_REGISTER.md (search it)._

## Where everything is
| What | Branch | Commit | State |
|---|---|---|---|
| **Published: v1.23.1** | `main` | `5f3e8eb1` | Tag `v1.23.1` is the same commit, 31 Dec 21:25. v1.23.0 + the repair of its start freeze (TWP-086, 087, Safe Boot). Hardware 6 of 6 and 12 of 12. docs/tasks/twp-086-start-freeze.md |
| **v1.23.0: FAILED** | `release/1.23.0` | `29d76f2c` | **Froze at every start on the Tracker. Never install or publish.** Replaced by v1.23.1 |
| v1.24.0, tried by Jamie, not published | `release/1.24.0` | `2ab5e127` | **Final candidate**, firmware source `315c7ae8`, both integrity issues of the review resolved: v1.23.1, Milestones 10 and 11, Slice Auto, Project Archive, backups, TWP-090. docs/tasks/release-1.24.0.md. First build 53077860725 failed before compiling (a stray link, removed). Build 53114307514 on the Tracker, 1 Jan: **11 pass, 1 problem (TWP-091, library search), 1 skipped.** Repair `fix/1.24.0-search-pads` `e1971780`; comes with v1.25.0, no build of its own |
| Parts of it | `feature/project-archive` `a445dde5`, `fix/slice-auto` `93c9c846` | | Merged into v1.24.0; go on there. docs/tasks/project-archive.md, docs/tasks/twp-089-slice-auto.md |
| Older development | `feature/milestone-11` | `8827eb1c` | In v1.24.0. On top of `feature/milestone-10` `69a2d7a9` |
| **Next: v1.25.0** | `release/1.25.0` | `b687f922` | Source `c6be8a50` (`feature/v1.25.0`). On v1.24.0 with the search repair; 21 functions, ZIP, packed Undo. Suite 62 of 62. Clean-clone rehearsal passed, packaging 14 of 14. **Built: run 53178505083, 62 of 62 and 14 of 14; waits for Jamie's hardware test.** Not published. Checkpoint: docs/tasks/release-1.25.0.md, hardware list beside it |
| 64 slices | `feature/slices-64` | `2f66956f` | Faults of the review corrected; merged into v1.26.0 |
| **v1.26.0** | `feature/v1.26.0` | `196877f6` | On v1.25.0, with 64 slices. Suite 67 of 67. **For review: docs/tasks/review-package-2027-01-01.md**. No build yet |
| Plugin test firmware | `diag/plugins` | `0fa3f3e4` | v1.25.0 with plugins (`feature/psyn-prototype` `04b732c4`): own stacks, registers, boot loops, watchdog, self-test, corrected after the review; suite 64 of 64. **Waits for independent review, then Jamie's yes to one build.** Never a release. docs/tasks/psyn-prototype.md |
| These records | `feature/phase2-candidate` | | Docs and register only |
| Recovery | `recovery-files/v1.20.1` | `2258276` | Never delete, nor `built/v1.21.0` |

v1.21.0: tag on `ca2a076`. `release/1.21.0` `5a2c6ed` was `main` only from 29 to 30 Dec. v1.20.1: `1dff845`.

## Needs separate approval by Jamie
A paid GitHub build, publishing, merging into `main`. No hardware test and no production use of plugins before ChatGPT has reviewed the guard. No change of clock speed or FlexRAM. No sound change, no loss of sample memory, no new project format without approval.

## Limits now (Tracker+, v1.24.0's source)
ITC 129,792 of 131,064 B · **DTC 358,544 of 360,448 B (v1.25.0: 359,016), the next limit** · OC 28,840 of 32,768 B · external RAM 25 KB free (v1.25.0: 23) · stack limit 6,144 B, only the CRAFTY library chain may use 7,272 B and does. Suite: v1.24.0 58 of 58, packaging rehearsal 14 of 14.

## Open
- **TWP-089** (Slice Auto), **TWP-090** (DX7 voice after a start): repaired in v1.24.0. A real break (WAV) from Jamie would help.
- **Review package: docs/tasks/review-package-2027-01-01.md.** Waiting for ChatGPT: `196877f6`, `0fa3f3e4`. Waiting for Jamie: the 12 checks of v1.25.0.
- **Never run on a Tracker:** everything new in v1.25.0, and plugins; from v1.23.1 Safe Boot by itself and the repaired Move. The emulator has no data cache. MIDI clock is untested. No CPU saving is claimed.
- **Next:** freeze and dry bounce (TG-119, 135; section 7 of the package), then room in external RAM and ITC (v1.26.0: 8.9 KB and 656 B free).
- TWP-068 long holds (closed library) and TWP-077 (main-loop stalls up to 1,042 ms) stay open. TWP-078, 079 and 085 are fixed in v1.23.1. Details: `grep -n "TWP-0xx" docs/engineering/*.md`
- v1.20.1, the recovery firmware, still has the TWP-067 fault.
- Deferred: D7, OD-006, FlexRAM, CRAFTY DC blocker.

## For a new chat
- Worktrees and tools in the cloud workspace may be gone: clone, then `tools/perf/mandatory_tests.sh`. SUB and SUB2 factory presets are in **Edit → first tile → Preset**.
