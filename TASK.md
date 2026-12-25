Twisted Tracker — Final Phase 2 Release Preparation

Proceed with the final release preparation for v1.21.0, based on the accepted fc60c05 firmware.

1. Scope

* Proposed stable release: v1.21.0 for Tracker+ only.
* MIDI clock input/output testing waived by Jamie and documented as untested.
* All previously accepted hardware results remain valid.
* TG-111, TWP-078, TWP-079 and TG-152 remain separate future development work.

2. Release preparation

* Protect and verify the v1.20.1 emergency recovery firmware.
* Correct the publishing workflow so pushes to main cannot overwrite existing releases.
* Prepare the release branch from fc60c05.
* Preserve the existing DSP, sound quality, sample capacity, memory configuration and project compatibility.
* Include the 512 CRAFTY presets, updated manual, release notes, checksums and recovery instructions.
* Prepare for one final production build. Avoid unnecessary recompilation.

3. Engineering checkpoint

Provide ChatGPT with:

* Exact proposed release commit.
* Changes relative to fc60c05.
* Recovery protection evidence.
* Release workflow changes.
* Known limitations.
* Confirmation that the proposed production build will be the exact artifact subsequently published.

Stop for ChatGPT’s review and Jamie’s approval before triggering CI.

4. Final firmware

Following approval, produce:

TrackerPlus_Twisted_1.21.0.ptf

Provide a working direct download link, build identifier, SHA-256 and automated test results.

5. Jamie’s final hardware checklist

Only the following tests are required:

1. Install the firmware and confirm version 1.21.0.
2. Play an existing busy project for three minutes.
3. Check CRAFTY and SUB2 playback.
4. Load a CRAFTY factory preset.
5. Load a saved CRAFTY preset containing an external wavetable.
6. Browse wavetable presets during playback and listen for glitches.
7. Use normal Edit → Save As and reload the saved patch.
8. Save the project, restart and confirm correct sound recall.

No repeat diagnostic campaign or MIDI clock testing is required.

6. Restrictions

Do not merge to main, publish the release, trigger CI or begin the next development phase without explicit approval.

The priority is completing Phase 2 safely, not adding new functionality.
