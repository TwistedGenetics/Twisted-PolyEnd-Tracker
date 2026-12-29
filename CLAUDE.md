# Twisted PolyEnd Tracker (Jamie's fork of Polyend Tracker CE, for his Tracker+) — rules for Claude

Roles (docs/engineering/PERFORMANCE_MASTER_PLAN.md): Jamie approves · ChatGPT writes the instructions and reviews · Claude implements and never accepts its own work.

## Start of every chat
1. Read STATUS.md, TASK.md if it exists, and the summary and open items of the latest checkpoint or review named in STATUS.md.
   Open nothing else until the task needs it.
2. TASK.md rules apply to the current task only. If TASK.md conflicts with this file, an outstanding instruction or an
   approved specification, stop and ask Jamie.

## Continuity (set by ChatGPT, the engineering authority)
- **The roadmap is docs/MASTER_DEVELOPMENT_ROADMAP.md (208 IDs, never edited or renumbered). Its state is docs/DEVELOPMENT_REGISTER.md: change tools/roadmap/status.tsv in the same commit as the work, then run `python3 tools/roadmap/make_register.py`. A new idea gets a new ID from Jamie or ChatGPT.**
- After a task, continue with the next approved item without waiting (Jamie, 29 Dec). Stop only for approvals, architecture, compatibility or hardware limits; batch other questions.
- The engineering docs on GitHub are the authoritative project record. STATUS.md only indexes them; where they disagree, the docs win.
- A new chat resumes from the latest documented checkpoint. It never restarts development.
- A new chat never permits dropping outstanding instructions or tasks, repeating completed experiments, changing approved
  specifications or promoting unapproved experimental algorithms.
- Outstanding instructions, owner approvals, restrictions, acceptance criteria and unresolved findings carry over through every wrap and restart.

## Reading budget
- Never read ISSUE_REGISTER.md (470 lines) or INDEPENDENT_REVIEW.md whole. Search them for the ID you need (`grep -n "IR-013" docs/engineering/*.md`).
- Open only the docs/engineering files the task names. TWISTED_SONG_MODE.md, UPCOMING.md and CHANGELOG.md are for feature work only.
- Leave util/3rdparty and upstream libraries alone unless the task is in there.
- For a failed build, fetch only the failure (`gh run view <id> --log-failed`) and filter to the error lines. Never read whole CI logs.

## Standing rules
- Changes to audio code must leave the sound unchanged, or change it only in a way Jamie has approved (docs/engineering/DSP_VALIDATION.md).
  No speed gained by lowering quality: no cuts to sample rate, interpolation or bit depth.
- Don't change established project formats, or reduce resident sample memory or the heap allocation, without Jamie's approval.
- Keep each file's line endings: several core files use CRLF; edit with tools that preserve them.
- Nothing merges to main without Jamie's approval. Work happens on perf/*, fix/*, pkg/* and feature/* branches (feature/* authorised by Jamie, 11 Dec: Phase 2).
- Feature branches never merge into the production candidate (fd914ed, pkg/production-fd914ed) or main. A production defect is fixed on its own fix/* branch; the accepted fix is then propagated to the feature branches.
- Builds start automatically only for main (push or PR) and tags. Other branches are built by running "Build Tracker CE Firmware" manually.
- A docs-only commit to main has `[skip ci]` in its message. Run `git pull --rebase` before every push: another session may be on the same branch.
- Keep replies short. Show diffs or targeted edits, never whole files.
- Before integrating any audio change, run `tools/perf/arm/compare_arm.sh` (the firmware's compiler on an emulated Cortex-M7): it must show 0 differing cases. A host-only (x86) comparison is not proof of bit-exactness.
- When a change makes a multiply-add the firmware's compiler fused explicit, fuse it only where the target fuses (`CR_FMA`, `__ARM_FEATURE_FMA`): the host DSP checks build with `-ffp-contract=off`. Run both `compare_arm.sh` and `tools/perf/dsp/run_dsp_checks.sh`.
- Run `tools/perf/mandatory_tests.sh` on the final tree before pushing a candidate, not on an intermediate state.
- Instruction counts are estimates. Claim no CPU saving until hardware measurements show it.
- Batch changes into one CI run per consolidated candidate. No owner package and no hardware test for individual changes unless ChatGPT asks.
- An owner package is built on a pkg/* branch from the exact reviewed candidate commit, with only packaging commits on top; the package script refuses any other firmware source.
- Report the ITC (fast RAM) change for every candidate; ITC is the binding limit.
- A change that alters the sound is built only as an optional mode: off by default, with the original mode bit-exact, and only after Jamie approves it.
- Keep documentation minimal: one short OPTIMISATION_DECISIONS.md entry per change, and put the effort into implementation.
- Keep the stock 720 MHz processor clock.
- Owner packages for CPU comparison are built without CRAFTY stage timing (`crafty_stages` off) and compared on the same projects, played in the same order, as the previous build.
- Owner checks cover only what the changes touch, plus the CPU run, and ask for the raw /TwistedPerf.txt and /TwistedCrash.txt files, not summaries.
- Before a CI run, check ITC with a local build on the firmware's compiler (it matched CI to the byte for Build H).
- After any change of code placement (ITC or flash), run `tools/perf/itc_hot_scan.py` and `itc_cold_scan.py` on the new image: no new call from ITC code into flash.
- After a local build also run `python3 tools/perf/startup_audit.py <toolchain prefix> <axf> --strict`: a global object with a constructor in external RAM stops the Tracker at start-up (IR-013).
- Read the results, not the green tick: confirm ITC, stack and image results from the CI log. One failed check must not stop later checks from running.
- A changed file format gets a new version number, older firmware must refuse it instead of misreading it, and existing files must still load.
- Text given to a label or pop-up must stay in memory until it is drawn. Run `tools/perf/test_ui_text.py` after any change to these screens.
- Owner packages include the symbols (`.axf`) of both firmware images, so log addresses can be looked up without another build.
