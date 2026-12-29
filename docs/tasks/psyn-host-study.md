# `.psyn` synth plugins: what a prototype needs (CE-009, 29 Dec 2026)

**Overtaken the same day: D8 approved, see psyn-prototype.md. Two statements below were too pessimistic: Polyend's new synth library is not needed (plugins run behind our present one), and an engine takes 0.1 to 0.2 MB, not a share of 6 MB.**

Read from CE 1.1.1's source. Nothing built.

| Fact | Size |
|---|---|
| Polyend's plugin pool, taken out of the sample memory | 6 MB: 1.9 MB for the engines, 4 MB for their samples, 0.1 MB effects |
| Polyend's seven engines as files | 65 to 146 KB each |
| Permanently free external RAM in our firmware | 16.7 KB |

- **No engine fits in the memory that is free.** A host must borrow memory, and the only large store is the sample memory.
- Polyend's host belongs to a new, open version of the synth library (91 source files, 16,700 lines). Ours is the older prebuilt library, with CRAFTY and SUB2 built around it. A prototype has to join the two, and prove CRAFTY, SUB2 and the stock engines sound the same.
- PHZ uses project number 10, which is CRAFTY here. It gets another number inside our firmware, and Polyend projects that use PHZ need a conversion on loading.

## Decision D8 (Jamie)
**A (recommended).** A project that uses a plugin gives up sample memory for it, as it does for one more sample, and the screen shows how much. A project without plugins keeps every byte.
**B.** No plugin synths. Stock engines, CRAFTY and SUB2 stay as they are.

The ruling "no reduction of available sample memory" excludes A as it stands, so A needs Jamie's word. Until then the prototype does not start.
