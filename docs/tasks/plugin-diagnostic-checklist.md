# Plugin test firmware on the Tracker: 8 steps
Branch `diag/plugins`, `dae70955`. Built only after Jamie's own yes. Never published. File: `TrackerPlus_PLUGIN_TEST_<commit>.ptf`.

**Before:** a **second SD card** with a copied project that may be lost. Your own card stays out of the Tracker. Have the recovery card at hand. Turn the volume down. Polyend's `.psyn` files come from Polyend's own release: put them into `System/Synths`.

`System/PluginTest.txt` is a plain text file. Its first word says what is tested.

| # | Word in the file | Do | Good if |
|---|---|---|---|
| 1 Watchdog | `watchdog` | Switch on without touching anything. If it still stands still after a minute, switch it off and on | `/PluginWatchdog.txt` says **WORKS**. Otherwise stop here |
| 2 Protection, stack | `on` | Load any plugin (synth, Model PLUG), play 10 s, stop | `/PluginTest.txt`: `fence: GOOD`, all writes stopped, overrun ok, registers ok. Otherwise stop here |
| 3 One plugin | `on` | Play it for 5 minutes with a pattern | No message, no dropout |
| 4 Several | `on` | Three plugins, 5 minutes | the same |
| 5 CPU | `on` | Three plugins and a busy project, many voices, until it is too much | Either it plays, or one part goes silent with a message. The rest plays on |
| 6 Save, restart | `on` | Save, switch off and on, open | The same plugins, the same sound |
| 7 Missing, other version | `on` | On the computer rename one `.psyn`; then put another plugin there under the first one's name | Missing: silent, a message, patch kept. Other: a message. Right file back: as before |
| 8 Stopped on purpose | `hang`, then once more with `crash` | Play one plugin and a drum pattern for 30 s | After about 20 s the plugin goes silent and a message says so; the drums play on. Load it again: it sounds |

Stop playback after each step: the figures are then added to `/PluginTest.txt`. Send `/PluginTest.txt`, `/PluginWatchdog.txt` and `/TwistedCrash.txt`.

**Ends the test at once:** loud noise, a Tracker that stands still for more than a few seconds outside step 1, or `NOT GOOD`.
**Back:** install the production firmware again. Nothing of the test is in your own projects or card.
