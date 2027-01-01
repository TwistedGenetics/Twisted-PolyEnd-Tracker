# Variable Rate (v1.26.0, in development)
A sample effect (`variable_rate.ptfx`). It samples your sound again at a rate that moves, like turning an old sampler's rate knob while it records. Pitch and length stay the same.

| Knob | |
|---|---|
| From, To | the rate at the start and at the end, 1 to 44.1 kHz |
| Time | how long it takes |
| Move | Once, To and Fro, or Random (a new rate each Time) |
| Filter | Off: gritty, the top folds back. Input: cleaner. Both: smooth, it sounds like a filter closing |
| Mix | how much of it |

- **Break that falls apart:** From 30, To 5, Time = the length of the break, Filter Off.
- **Dusty pad:** From 12, To 20, To and Fro, Time 4000, Filter Both.
- **Reese with movement:** From 8, To 26, Random, Time 350, Filter Input, Mix 60.
