Phase 2 — Integrated Candidate Review

Provisionally accept the integrated candidate f6e931a.

Accept SUB2’s separate engine architecture, measured DSP improvements, 128 presets, 1.45 ms retrigger fade and envelope time constants.

Retain ADAA anti-aliasing. Do not sacrifice sound quality to meet the original estimated instruction count. Hardware CPU validation remains required.

Before packaging:

* Ensure CRAFTY Mutate exposes the complete 0–100% range, including 0%.
* Confirm cancellation, Undo and Revert restore the original patch exactly.
* Prevent mutations from worsening excessive DC offset. Keep the optional DC blocker deferred.
* Verify the external RAM startup correction and startup audit.
* Confirm existing project compatibility and exact preset recall without the SD expansion banks.
* Verify interrupt holds during staged patch application.
* Include all 512 CRAFTY presets and 128 SUB2 presets.
* Include concise instructions for accessing every new feature.
* Update the keyboard shortcut documentation to NOTE + screen buttons, not arrows.

Prepare one consolidated Phase 2 owner package containing production and diagnostic firmware, CRAFTY SD-card banks, recovery firmware and checksum verification.

Avoid further incremental owner builds.

Preserve the fd914ed baseline and do not merge to main without owner approval.

Proceed with final checks and packaging.
