# More conditions for notes (v1.26.0, in development)
Tested on the computer only. Effect **C (Chance)**, after the values that were there before:

| Shown | The note plays |
|---|---|
| `1st` | only the first time the pattern plays |
| `!1s` | every time but the first |
| `TrL` | if the last condition on the track to the left was met |
| `!TL` | if it was not |
| `1/3` to `8/8` | in one turn of 3 to 8: `3/4` is the third of every four |

- **Fill:** put `4/4` or `8/8` on the extra snares in the last steps.
- **Call and answer:** a break slice on track 1 with Chance 50, another on track 2 with `!TL`: always one of the two.
- **Layers that stay together:** a kick on track 1 with Chance 70, its sub on track 2 with `TrL`.
- Turns count from Play, or from when the pattern was changed. They start again at 1.
- Older firmware, and Polyend's, plays these notes every time.
