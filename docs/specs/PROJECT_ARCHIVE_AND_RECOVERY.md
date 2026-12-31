# Project Archive & Recovery: specification
_Sent by Jamie on 31 Dec 2026, 14:12, as section 2 of the combined development instruction. The owner's text, unchanged: don't edit it. State: docs/tasks/project-archive.md. Roadmap IDs: TG-157 to TG-178 in docs/DEVELOPMENT_REGISTER.md._

## 2. NEW HIGH-PRIORITY WORKSTREAM — Project Archive & Recovery

Jamie has approximately 600 GB of samples on his SD card.

He must be able to back up, restore and transfer complete projects between compatible Tracker+ devices without copying the entire sample library, manually resaving every older project or exporting every instrument as a WAV file.

Develop a comprehensive, extensible project archive and dependency management system.

### 2.1 Project dependency scanner

Implement both individual project scanning and batch scanning of all projects on the SD card.

The scanner must:

- Support existing and older Twisted projects.
- Operate without opening or resaving every project.
- Identify missing, corrupt, incomplete or inaccessible dependencies.
- Identify embedded instrument sample data and externally referenced files.
- Detect streamed sample dependencies.
- Detect external wavetable dependencies.
- Check synthesiser and plugin engine requirements.
- Identify incompatible project or asset versions.
- Produce a clear project integrity and portability report.
- Provide progress and cancellation during large scans.
- Offer missing dependency relinking where practical.
- Operate read-only unless the owner explicitly requests a repair or relink.

### 2.2 Collect All & Save

Implement a Collect All & Save function that creates a self-contained, portable copy of a project.

Collect everything required to reproduce the project, including:

- Standard samples.
- Streamed and long audio samples.
- Embedded `.pti` instrument audio and parameter settings.
- Sample playback modes, loops and slice markers.
- External CRAFTY wavetables.
- User-imported wavetables, including Virus TI2 wavetables.
- Wavetable references and assignments.
- CRAFTY, SUB2 and other synthesiser patch states.
- Required DX7 banks and voices.
- Referenced impulse responses.
- Required effects and effect presets where applicable.
- Custom groove templates.
- Break Lab settings.
- Pattern Tools settings where persisted.
- Track lengths and polymeter information.
- Patterns, automation and effects commands.
- Mixer settings.
- Song arrangements and sections.
- MIDI configuration required by the project.
- Future synthesiser plugin resources.

Collect only assets actually required by the project. Avoid unnecessary duplication of samples already embedded in saved instrument files.

Preserve the original project and original source assets.

### 2.3 Future plugin synthesiser compatibility

Design the dependency system to support future `.psyn` plugin synthesisers and effect plugins from the outset.

Each engine or plugin should have a mechanism to declare, or otherwise reliably identify, its dependencies.

Record:

- Unique plugin identity.
- Exact plugin version.
- Plugin binary checksum.
- Firmware and host compatibility requirements.
- Parameter state.
- Presets.
- Required external samples.
- Required wavetables.
- Additional resources and tables.
- Other necessary dependencies.

Where copying and redistribution are permitted, collect the exact required plugin binary in the archive.

Where licensing prevents inclusion, record the plugin identity, version, checksum and installation requirements instead.

When restoring a project:

- Check whether required plugins are installed.
- Identify missing or incompatible versions.
- Offer a supported installation or relinking workflow.
- Preserve the original patch state if a plugin is unavailable.
- Never silently substitute a different synthesiser engine.
- Never silently overwrite an existing plugin version.
- Never silently change the sound of an existing project.

The system must be extensible so that introducing new Twisted synthesisers or Polyend plugins does not require redesigning the entire archive system.

### 2.4 New and modified instruments

Normal project saving must continue working as before.

The archive system must automatically detect changes when:

- New instruments are added.
- Samples are recorded or imported.
- Existing samples are edited.
- Wavetables are changed.
- Synth patches are modified.
- New plugin engines are introduced.
- Plugin versions change.
- Instruments are removed.
- External dependencies are replaced.

When updating an existing archive, copy only newly required or changed assets wherever practical.

Maintain previous backup versions so deleted or replaced material can still be recovered.

### 2.5 Automatic and incremental backups

Implement configurable backup management:

- Manual Backup.
- Backup on Save.
- Optional timed backups.
- Configurable intervals, such as 5, 10, 15 and 30 minutes.
- Incremental backups.
- Backup history.
- Configurable retention.
- Storage usage reporting.
- Batch backup of multiple projects.
- Backup integrity verification.
- Progress indicators.
- Safe cancellation.
- Restoration of previous versions.

Backup activity must not compromise audio playback or introduce significant interface stalls. If safe background operation cannot be achieved, defer intensive operations until playback stops.

Clearly distinguish backups stored on the same SD card from independent backups stored on another device.

### 2.6 Portable project archives

Support portable project folders and investigate ZIP archive creation and extraction.

Use a versioned manifest containing:

- Project identity.
- Firmware compatibility.
- Dependency inventory.
- Relative file paths.
- File sizes.
- File checksums.
- Plugin identities and versions.
- Archive format version.

The archive must be transferable to another compatible Tracker+ or suitable future Twisted device.

Restoration must safely handle:

- Duplicate filenames.
- Existing projects.
- Conflicting wavetable files.
- Conflicting plugin versions.
- Missing dependencies.
- Insufficient storage.
- Corrupt files and archives.
- Interrupted operations.
- Power loss.

Never overwrite existing projects or assets silently.

### 2.7 File Manager integration

Integrate the functionality into the existing Twisted File Manager and project workflow.

Assess suitable commands including:

- Check Project.
- Scan All Projects.
- Collect All & Save.
- Back Up Project.
- Batch Backup.
- Restore Project.
- Backup History.
- Relink Missing Files.
- Verify Archive.

Keep the interface consistent with Tracker+ controls and screen limitations.

Reuse the existing File Manager, project backup, copy verification and SD recovery infrastructure wherever practical.

### 2.8 Verification and performance

Test the archive system against:

- Large sample libraries of approximately 600 GB.
- Older Tracker projects.
- Twisted projects.
- CRAFTY and SUB2 projects.
- External wavetable projects.
- Streamed audio.
- Future plugin-based projects.
- Missing and corrupted dependencies.
- Interrupted writes and power loss.
- Full SD cards.
- Repeated incremental backups.
- Added, deleted and modified instruments.
- Plugin updates and version conflicts.

Use bounded memory and streaming file operations. Do not require complete archives to be loaded into RAM.

Preserve existing sample memory capacity.

The final acceptance test must restore a complete archived project onto a clean SD card containing only compatible firmware assets and the project archive, without access to Jamie's original 600 GB sample library.

Confirm that the restored project loads correctly and reproduces its original sound. Where a required external resource cannot legally or technically be included, explicitly report that dependency rather than claiming the archive is self-contained.

### 2.9 Permanent specification and roadmap

Save this entire Project Archive & Recovery specification in a dedicated document within the GitHub repository.

Add individual roadmap IDs for its component features to the authoritative development register.

Do not reduce this specification to a single Collect All & Save roadmap entry.

Prioritise:

1. Read-only dependency scanner.
2. Project integrity checker.
3. Collect All & Save.
4. Portable project restoration.
5. Missing dependency relinking.
6. Incremental and automatic backups.
7. Full future plugin dependency compatibility.
8. Batch archive and advanced recovery management.

Aim to deliver the first useful archive functionality in v1.24.0 or v1.25.0, depending on engineering readiness.
