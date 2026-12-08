# Baseline Report

## 1. Baseline identity

| Item | Value |
|---|---|
| Audit baseline commit | `1dff845b088104306589aa0fe8a0f73821bdc249` |
| Firmware version | 1.20.1 (all three products) |
| Source difference from tag `v1.20.1` (`839d605`) | `docs/` only (6 files). Firmware sources are identical. |
| Toolchain | GNU Arm Embedded Toolchain 10.3-2021.10 (gcc 10.3.1 20210824), Ubuntu 22.04 GitHub runner |
| Build | `make all` (top-level Makefile), release flags `-O2 -DNDEBUG` |
| Core flags | `-std=gnu++20 -fno-rtti -fno-exceptions -ffunction-sections -fdata-sections -ffreestanding -fno-builtin -fno-common -fstack-usage -specs=nano.specs`; IMX adds `-mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfloat-abi=hard -mfp16-format=ieee` |
| Platform flags (IMX) | as core, but `-std=gnu++17`; link `--gc-sections -nostdlib -T linkerScript.ld -u _printf_float` |
| Floating point | No `-ffast-math` or related flags anywhere in the makefiles |
| Clocks | IMX 600 MHz, MK66 180 MHz (unchanged) |

## 2. Known-good recovery firmware

The recovery image is the published **v1.20.1** release. Its assets were rebuilt from `1dff845` by that commit's push build on 2026-12-02 at 11:49 UTC (see TWP-016).

| File | SHA-256 |
|---|---|
| `TrackerPlus_Twisted_1.20.1.ptf` | `3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da` |
| `TrackerMini_Twisted_1.20.1.ptf` | `68df4dc30891afa0ec93794c3669b990d4c961ec056d324d5cf2c250b502264c` |
| `PolyendTracker_Twisted_1.20.1.ptf` | `d1a45680cf9673b8722beb73860c6b384a49f1c1ac7f21192749e857c80ea174` |
| `Twisted_Symbols.zip` (`.axf` for crash decoding) | `22f4ce232d740f85d6626922263bb957783642f665c92e64dc081b1cf107df89` |

**Recovery procedure:**
1. Copy the `.ptf` to `/Firmware` on the SD card.
2. Flash it from Config → Firmware.
3. If the unit will not boot, use the reset pinhole: the bootloader flashes from `/Firmware`. The bootloader is not modified by this programme.

**Protection:**
- Creating a dedicated `recovery/v1.20.1` tag from the development environment was refused (HTTP 403), so the owner needs to create it (review 01, additional requirement 7). On GitHub: Releases → Draft a new release → tag `recovery/v1.20.1` on commit `1dff845`, attach the four files above, and tick "Set as a pre-release". Or from a computer: `git tag recovery/v1.20.1 1dff845 && git push origin recovery/v1.20.1`. The hashes in this table are the immutable reference.
- Until then, do not push to `main` without a version bump. A push to `main` at the same version would overwrite these release files.

## 3. Baseline build with reports

Branch `perf/baseline-1dff845` is the baseline plus the Phase 0 report tooling. It makes no firmware code change; it only adds the linker `.map` output and a CI step. Commit `23f2099`, CI run 46883874614.

| Image | SHA-256 |
|---|---|
| `TrackerPlus_CE_23f2099.ptf` | `4f507cee6dce5069d7dc46ed4fa30d4605b7aec53746e5289d1fdc6f6277533d` |
| `TrackerMini_CE_23f2099.ptf` | `c5809c88bf903598c153738e843a4e608b0182ad42a740bf371045984578bc37` |
| `PolyendTracker_CE_23f2099.ptf` | `d80e5d3670dac3c4af43cbbe62dd8b3347a2cd845734e3006ecedb13f3c34350` |
| `TrackerPlus.axf` | `ad84eb6e9ffeb33cd151d1ba2fae405c2dd313dbd1da58d825ba075c0678cb8e` |
| `TrackerMini.axf` | `b6f79f49356539774678817f9ea609bdbcb5d37782d4f66dde28d0b57be63df5` |
| `PolyendTracker.axf` | `c1ec188f7bea14dd9e5ea1210b84a23b97aeab7fb91427110847bc2f89cf3424` |

These `.ptf` files differ from the release files only by the build name string (`CE_23f2099` instead of `Twisted_1.20.1`).

The full reports are the `engineering-reports` artifact of each run:
- `.map` files
- sections (`size -A`)
- the 300 largest symbols
- fast-RAM symbols
- the 400 largest stack frames
- toolchain and flags
- linker regions

Region usage is in MEMORY_BUDGET.md.

## 4. Phase 1 builds

| Build | Commit | CI run | `TrackerPlus` `.ptf` SHA-256 |
|---|---|---|---|
| Release flags | `27e1349` | 46883879854 | `3519227f58d844cb2b62c2cfb6202141697dfd89ff313200ffa82ebdd5c20377` |
| Profiling (`TWISTED_PERF`) | `27e1349` | 46883885286 | `1b8015f93cd69e7214c4aec2581501fbb2334f9b0b14d028f870e51ee16a7977` |

| Build | `TrackerMini` `.ptf` | `PolyendTracker` `.ptf` |
|---|---|---|
| Release flags | `dd26736332ec45a902bc6a8cd7e36b0b6766840707925e3af9719811345f34ca` | `5d72b2f05c2433c2133f974882ca5c0bad2e7a4ebb8c33e3567ed8a5a670cdc7` |
| Profiling | `b1a72855331807f4e44d6207086df23ed87046c6bccbc32ae35b8f5f590dc3a3` | `74812402cb3955168df4f1c86a96b454dd9612562041480390e17c1a40229c69` |

Both builds compiled and linked for all three products with no new errors. The profiler host test passed in CI for the release and profiling configurations (`profiler_host_test.txt`).

### 4a. Review 02 builds (`74098ae`, review 01 corrections)

| Build | CI run | Product | `.ptf` SHA-256 |
|---|---|---|---|
| Release flags | 46888389562 | Tracker+ | `83aa73405808f755de839d1b3ef871061fc9693ca4c390d55e349184dc269759` |
| | | Tracker Mini | `e1b42f106be8dbf77c258f08d5cf7452a0793c5448b57d375de041cfb24126b9` |
| | | Original | `7f1096c7cab573d150bf83f768fc51973fbeb38fdbcb5c412910f560a496e778` |
| **Profiling (owner test artifact)** | 46888395621 | **Tracker+ `TrackerPlus_PERF_74098ae.ptf`** | **`a9d12665df4d7e84e434ebe8fdfbf2d2ce8dc322a31019f33379956bb81d2e8a`** |
| | | Tracker Mini | `4d1b958a8c3f7948ab3029370b965f80831070326cd5f3dc6a3297a32e844f8f` |
| | | Original | `081cd5df20d4897ab5853e52382104670cea153dde1b3b220d9b01efccfffc06` |

All three products built and linked in both runs. The host tests passed in CI, at -O2 and under AddressSanitizer and UndefinedBehaviorSanitizer, in both configurations. The artifact is `polyend-tracker-ce-firmware` in the run. The developer cannot download artifacts from this environment, so the owner downloads it from GitHub and checks the hash above.

### 4b. Review 03 builds

| Branch | Build | Commit | CI run | Tracker+ `.ptf` SHA-256 |
|---|---|---|---|---|
| `perf/phase0-1` | release flags | `4e24c62` | 46897859992 | `73888795d2b0430600650257658c741f190b8391b18ca6f464ae7f4efdd138f6` |
| `perf/p6-bench-automation` | release flags | `2eac23b` | 46897865309 | `572b0f197190f73633222586c067e22fafe2547e53e765e169083ab8fdab19dd` |
| `perf/p6-bench-automation` | **profiling, owner artifact** | `f7ada60` | **46899419834** | **`99644de311def773df2636b95e6d8c2f2817fdae2d5c313e444820111ca2c8af`** |

In all three runs, all three products built and linked. Host tests passed in both configurations, at -O2 and under ASan+UBSan, together with the analysis-tool and loopback self-tests.

Run 46897338682, the first `5ebb1eb` build, failed on the Original Tracker (MK66): `NVIC_GetEnableIRQ` is missing (TWP-036). It was fixed in `4e24c62`.

### 4c. Review 04 builds

| Branch | Build | Commit | CI run | Tracker+ `.ptf` SHA-256 |
|---|---|---|---|---|
| `perf/p6-bench-automation` | release flags | `ddd4ba9` | 47011555609 | `2f42fc0df3100959e4bb0c1f4139f716399e373ed742c0682376bc5456be6305` |
| `perf/p6-bench-automation` | **profiling, owner package** | `a89491c` | **47012657899** | **`0bafc2d11fc6e48f62460768583bdc7ea6288b57211565b3bcfd1e91bac95e92`** |
| `perf/p1-synth-engines` | release flags | `bcc4c28` | 47012598574 | `926fdf7c2342f211764334aa2d7aaab64d629392a708a305398efbc632a3d877` |

All three products built and linked in all three runs. Host tests, tool self-tests, the SHA-256 check and (on P1) the DSP comparisons passed in CI.

### 4d. Review 05 builds

| Branch | Build | Commit | CI run | Tracker+ `.ptf` SHA-256 |
|---|---|---|---|---|
| `perf/p6-bench-automation` | **profiling, owner package** | `edea604` | **47082449547** | **`afef11af11f14e330142a12f6928e2b6c25647f1996119b920b572770d1e85ae`** |
| `perf/p6-bench-automation` | release flags | `edea604` | 47082462533 | `5f668cea1f6ae4094a0f1320b8dd17682407a940374e1a9b5c5d49cdacbe9f17` |
| `perf/p1-synth-engines` | release flags | `28c1b12` | 47081452990 | `1765999dfc0b9d07e5065af2b8b9b7208f58bf3846e1d5c930dd78e05e880cde` |
| `perf/p3-sample-playback` | release flags | `86ed54f` | 47081636322 | `0aea166ab77a8c4d7457b444ccbb904e409518d81015ba1c428a934af680add5` |
| `perf/p4-compiler-dsp` | release flags | `a280afc` | 47081743172 | `1ce140b2995c1d78f7b45540909a891aa5aef90d3adc35f379364c1057531e79` |
| `perf/p4-compiler-dsp` | `-O3` on four engine files | `a280afc` | 47081758489 | `596b867a498df2804d8f0f2fc201c0fe69fa4090b64b21755dff55a0b2cee4c8` |
| `perf/p2-memory` | profiling | `9f043d2` | 47082487435 | `d7ea9abdc171d9cb98c522e8d03a4b71375ab94a822b893e94adfe527e84adc2` |
| `perf/p5-scheduling` | profiling | `2233966` | 47082502115 | `5240694245ebf4a509c73f771872d84e453e173611908f6284824aea2469c46f` |

All eight runs succeeded, and all three products built and linked in each. On P6: profiler tests pass in four configurations, benchmark runner 248 checks with 0 failed, SHA-256 3 of 3, analysis and loopback self-tests pass. On P1: DSP comparisons pass. On P3: glide test passes.

Two earlier P6 runs (47082340585, 47082355204) were cancelled by the developer: a merge had dropped a closing brace in a test file. Fixed in `edea604`. CI does not fail on a host-test failure, so the developer checks each test's exit status in the log; making CI fail by itself is a pending improvement.

### 4e. IR-013 builds

| Branch | Build | Commit | CI run | Tracker+ `.ptf` SHA-256 |
|---|---|---|---|---|
| `audit/ir-013-stable-1.20.1` | v1.20.1 source + audit tool only | `b63c733` | 48139436832 | (audit only; not for flashing) |
| `audit/ir-013-failed-edea604` | failed source + audit tool only, profiling | `8d9dfe9` | 48139465290 | (audit only; not for flashing) |
| `fix/ir-013-startup` | A: release flags + boot trace | `15ec684` | 48139706502 | `2f645d181b58bd64e99699c251743cca7c8ab305da8396c41a76eb7bd2a53c2a` |
| `fix/ir-013-startup` | B: profiling, runner compiled out | `15ec684` | 48139723673 | `901290b5eeab5bea5500859bb24551e849abe9f34724e00d513e7ff778bc3da8` |
| `fix/ir-013-startup` | C: profiling + runner | `15ec684` | 48139741327 | `a37b468b21aa817542f26e242609a52c1d1ffbc4841707e724dccccc30dcd766` |

All five runs succeeded; all three products built in each. On the fix branch the start-up gate, the profiler tests, the runner tests (248 checks, 0 failed) and the package check passed. **None of these builds has been started on hardware.**

Earlier runs of the fix branch failed as intended or by developer error, and are superseded: 48136134626, 48136165506, 48136197571 (the first version of the gate also failed on two constructors that are in v1.20.1 and only store a pointer); 48137699862, 48137715752, 48137731288 (same, and a host test that the correction had broken, fixed in `15ec684`); 48139485074 to 48139519206 cancelled.

### 4f. Review 06 builds

| Branch | Build | Commit | CI run | Tracker+ `.ptf` SHA-256 |
|---|---|---|---|---|
| `fix/ir-013-startup` | **A: release flags + boot trace (the only build proposed for flashing)** | `7d78123` | **48153175688** | **`b2649ff69c0c7f30b1c9eadc2e9117429a3c9c7a18cd2f69f150c4980b3f9919`** |
| `fix/ir-013-startup` | B: profiling, runner compiled out | `7d78123` | 48153186609 | `79ce50eea580ad6bdee22c56e3ce5c5e77dac310f626adde4e07a80fee2ebf5e` |
| `fix/ir-013-startup` | C: profiling + runner | `7d78123` | 48153199426 | `f6db0b87df2a55144b8287d8f26dd9379b4f32d488d58305cc5b7c0b2ed6ecdb` |
| `perf/p1-synth-engines` | release flags | `4e6d42e` | 48153212062 | `eaa8ad6275339ce61a6bc491d3bf34f8f2781454084706edac6b82705d8bfb84` |
| `perf/p3-sample-playback` | release flags | `7e66664` | 48153225240 | `6caf4a8119586ab1b497024a81790ddfb6b5a407e45b39f52d65444cea1b72cf` |
| `perf/p4-compiler-dsp` | release flags | `a315f40` | 48153236118 | `4de4857222443ca60a58a23645d6f7f7e1a7cee55c45eb1c83a36a35f0bfec4b` |
| `perf/p2-memory`, `perf/p5-scheduling`, `perf/p6-bench-automation` | fast-forwarded to `fix/ir-013-startup` | `7d78123` | as the fix branch | as the fix branch |

All six runs succeeded; all three products built in each; mandatory tests passed (11 on the fix branch and P4, 12 on P1 and P3); the start-up gate passed. **None of these builds has been started on hardware.**

Runs that failed on purpose, as evidence (REVIEW_06_PREFLIGHT.md): 48145677120, 48145689067, 48147531864 (deliberate test failures); 48151512587 to 48151565756 (deliberately defective images). Superseded or void runs are listed there too.

## 5. Runtime baseline

**Not measured yet.** No hardware run has been made. Phase 2 needs the owner's Tracker+ to run B01–B16 with the profiling build `TrackerPlus_PERF_27e1349.ptf`. The audio path at `27e1349` is the same as at `1dff845`: only counters on failure branches were added (DSP_VALIDATION.md §2). Its figures are therefore the baseline figures, plus the profiler's stated own cost.

| Benchmark | Mean % | p99 % | p99.9 % | Max µs | Overruns | Alloc fail | Underruns | Heap min | Stack HW | Duration | HW rev |
|---|---|---|---|---|---|---|---|---|---|---|---|
| B01–B16 | — | — | — | — | — | — | — | — | — | — | — |
