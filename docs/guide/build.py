import base64
from figs import *

splash = base64.b64encode(open("img/splash.png", "rb").read()).decode()
VERSION = "v1.20.1"


def fig(svgcode, caption):
    return f'<figure>{svgcode}<figcaption>{caption}</figcaption></figure>'


def steps(*items):
    return "<ol class='steps'>" + "".join(f"<li>{i}</li>" for i in items) + "</ol>"


def bullets(*items):
    return "<ul>" + "".join(f"<li>{i}</li>" for i in items) + "</ul>"


def note(title, body, kind="tip"):
    return f'<div class="note {kind}"><b>{title}</b> {body}</div>'


def k(*names):
    return " + ".join(f"<kbd>{n}</kbd>" for n in names)


chapters = []


def chapter(title, html):
    chapters.append((title, html))


# ---------------------------------------------------------------- content
chapter("Before you start", f"""
<p>This guide walks through every feature added in the Twisted PolyEnd Tracker firmware, one at a time, with a
drawing of the screen for each. It covers firmware {VERSION}.</p>
<h3>Install the firmware</h3>
{steps("Download <b>TrackerPlus_Twisted_&lt;version&gt;.ptf</b> from the latest release on GitHub "
       "(TwistedGenetics/Twisted-PolyEnd-Tracker, Releases).",
       "Back up your SD card, or at least the <b>Projects</b> folder.",
       "Copy the .ptf file into the <b>Firmware</b> folder on the SD card. Keep a stock Polyend file there too, "
       "so you can always go back.",
       f"On the Tracker+: <b>Config › Firmware › Firmware update</b>, pick the Twisted file and confirm. "
       "Don't switch off while it runs; it restarts by itself.",
       "You'll see the Twisted Tracker graffiti logo as it starts.")}
<h3>The keys</h3>
{fig(fig_keys(), "The keys and controls named in this guide. <kbd>F1</kbd>–<kbd>F8</kbd> are the eight buttons under "
     "the screen; what they do is written on the screen above each one.")}
{note("About the drawings", "The screens are drawn on a light background so they print clearly. The real "
      "Tracker screen is dark; the layout and labels are the same. A <b>red outline</b> marks the button to press.")}
""")

chapter("Song tools page", f"""
<p>All the song arrangement tools live on one page of the Song screen.</p>
{steps("Open the <b>Song</b> screen.",
       f"Press {k('Insert')}. The labels under the screen change to the song tools.",
       f"Press {k('Insert')} again to go back to the normal song buttons.")}
{fig(fig_song_tools(), "<b>1</b> the title shows a running loop. <b>2</b> red lines mark where sections start. "
     "<b>3</b> the red bar marks the looped slots. Blocks are coloured by track.")}
<table><tr><th>Button</th><th>Tool</th><th>Needs REC?</th></tr>
<tr><td><kbd>F1</kbd></td><td>Section Name (<kbd>Shift</kbd> + <kbd>F1</kbd>: remove a section)</td><td>Yes</td></tr>
<tr><td><kbd>F2</kbd></td><td>Pattern Name</td><td>No</td></tr>
<tr><td><kbd>F3</kbd></td><td>Loop Section</td><td>No</td></tr>
<tr><td><kbd>F4</kbd></td><td>Loop Selection</td><td>No</td></tr>
<tr><td><kbd>F5</kbd></td><td>Clone In Place</td><td>Yes</td></tr>
<tr><td><kbd>F6</kbd></td><td>Make Variation (<kbd>Shift</kbd> + <kbd>F6</kbd>: unlink)</td><td>Yes</td></tr>
<tr><td><kbd>F7</kbd></td><td>Block Colour</td><td>No</td></tr>
<tr><td><kbd>F8</kbd></td><td>Solo Track</td><td>No</td></tr></table>
{note("Greyed out?", "Tools that change the song need edit mode: press <kbd>Rec</kbd> first. Otherwise the "
      "screen says <b>Press REC to edit the song</b>.")}
""")

chapter("Song sections", f"""
<p>Name the parts of your song (INTRO, DROP, BREAK…). Each section starts at a slot and runs to the next one.</p>
{steps(f"Press {k('Rec')} so edit mode is on.",
       "In the song list, select the <b>first slot</b> of the part.",
       f"Press {k('Insert')}, then {k('F1')} <b>Section Name</b>.",
       "Type the name with the pads (each pad types the letter shown), or move with the arrows and press "
       f"{k('F1')}.",
       f"Press {k('F8')} <b>Save</b>.")}
{fig(fig_section_name(), "Typing a section name. <kbd>F7</kbd> cancels, <kbd>F8</kbd> saves.")}
{bullets("A red line now runs across the blocks where the section starts, and its first slot shows "
         "<b>DROP: AMEN CHOP</b>.",
         "<b>Rename:</b> select the section's first slot and press <kbd>F1</kbd> again.",
         "<b>Remove:</b> select any slot in it and press <kbd>Shift</kbd> + <kbd>F1</kbd>. The slots stay.",
         "Up to 32 sections, names up to 16 characters. Dividers move with the slots when you insert or delete.")}
<h3>Pattern names</h3>
{steps("Select a slot.", f"Press {k('F2')} <b>Pattern Name</b>.", f"Type the name and press {k('F8')} <b>Save</b>.")}
<p>It's the pattern's own name, shared with the pattern editor, so every slot playing that pattern shows it.</p>
""")

chapter("Loop Section and live jumping", f"""
<p>Keep one part of the song cycling while you play over it, then move to another part on the beat.</p>
{steps("Select a slot in the part you want to loop.",
       f"Press {k('F3')} <b>Loop Section</b>. The title shows <b>LOOP: DROP</b>.",
       f"Press {k('Play')}. The song loops round that section.",
       "To jump: while it plays, select a slot in another section with the arrows or encoder. It gets a "
       "<b>green bar</b>: the jump is queued.",
       "At the end of the current pattern, playback jumps there and loops the new section.",
       f"Press {k('F3')} again to stop looping; the song carries on to the end.")}
{fig(fig_live_jump(), "Red bar: the looped section. Green bar: the queued jump, taken at the end of the pattern.")}
{note("Tip", "Pick the first slot of a section for a clean entry, or a later slot to land part-way in. Moving the "
      "selection back into the playing section cancels the jump.")}
""")

chapter("Loop Selection", f"""
<p>Loop any run of slots, whether or not they match your sections.</p>
{steps("Move into the block grid on the left (the arrows move between grid and list).",
       f"Hold {k('Shift')} and use the arrows to highlight the slots.",
       f"Press {k('F4')} <b>Loop Selection</b>. The title shows <b>LOOP: 5-7</b>.",
       f"Press {k('F4')} again to stop.")}
{fig(fig_loop_selection(), "<b>1</b> the highlighted slots (dashed outline) become the loop.")}
{bullets("Only one loop at a time: Loop Selection replaces a section loop and the other way round.",
         "Adding or deleting a slot turns the loop off (the slot numbers changed). Turn it on again.",
         "Song export ignores loops and always renders the song straight through.")}
""")

chapter("Clone In Place", f"""
<p>A pattern used in several slots is the same pattern everywhere. Clone In Place gives one slot its own copy, so you
can change that bar without touching the others.</p>
{steps(f"Press {k('Rec')}.", "Select the slot in the song list.", f"Press {k('Insert')}, then {k('F5')} <b>Clone In Place</b>.",
       "Read the message: it tells you the new pattern number. Open the slot in the pattern editor and edit away.")}
{fig(fig_clone(), "Clone In Place copies the pattern into the next free pattern, from 11 up.")}
{note("Patterns 1–10 are yours", "Copies never go in patterns 1–10, so those stay free for your own ideas. "
      "If every pattern from 11 up is used, you'll see <b>No free pattern left</b>.")}
""")

chapter("Linked variations", f"""
<p>A variation is a copy that keeps following the original, track by track, until you change that track in the
variation.</p>
{steps(f"Press {k('Rec')} and select the slot.", f"Press {k('Insert')}, then {k('F6')} <b>Make Variation</b>.",
       "The slot now plays a new pattern, marked with <b>~</b> in the song list (for example <b>~AMEN CHOP</b>).",
       "Change one track in the variation (say, the snare). From now on that track is the variation's own.",
       "Edit the original: tracks you haven't touched in the variation update to match.")}
{fig(fig_variation(), "Untouched tracks follow the original; a track you changed belongs to the variation.")}
{bullets("Updates arrive when the original is saved to the workspace: when you switch pattern or screen, or the "
         "Tracker autosaves.",
         "The pattern length follows too, until you change the variation's length.",
         "<b>Unlink:</b> select the slot, press <kbd>Rec</kbd>, then <kbd>Shift</kbd> + <kbd>F6</kbd>. "
         "It becomes an ordinary pattern and the ~ goes.")}
""")

chapter("Block colours and Solo Track", f"""
<p>Colour-code blocks (drums blue, bass red…) so a long song reads like a map. Colours never change the sound.</p>
{steps("In the block grid, hold <kbd>Shift</kbd> and use the arrows to select blocks (from the first slot to the "
       "last colours a whole track).",
       f"Press {k('Insert')}, then {k('F7')} <b>Block Colour</b>.",
       f"Press {k('F1')}–{k('F8')} for the colour. {k('Delete')} removes colour, {k('Insert')} cancels.")}
{fig(fig_colour_picker(), "The colour picker: the eight buttons are the colours.")}
{bullets("A colour belongs to the pattern's track: every slot playing that pattern shows it.",
         "Copy and paste blocks and the colour goes with them. Clone and Make Variation keep colours.",
         "Only blocks with notes show colour; a muted track shows a darker shade.")}
<h3>Colours in the pattern editor</h3>
{steps("Put the cursor on the track (or select across several).",
       f"Press {k('F8')} <b>More</b> until you see <b>Pattern Name</b> and <b>Track Name</b>.",
       f"Press {k('F3')} <b>Track Colour</b>, then {k('F1')}–{k('F8')}.")}
{fig(fig_pattern_colours(), "Each track's colour shows behind its name, the same colour as in the song view.")}
<h3>Solo a track</h3>
{steps("On the Song tools page, move the cursor in the block grid onto the track you want to hear.",
       f"Press {k('F8')} <b>Solo Track</b>. Every other track mutes and its blocks dim; the label shows <b>ON</b>.",
       f"Press {k('F8')} on the soloed track again to end the solo. Your previous mutes come back.")}
{fig(fig_solo(), "Soloing track 3: the other tracks dim. Works while playing, no REC needed.")}
{note("Also", "The standard mixer solo still works: on the Mixer screen hold <kbd>Shift</kbd> and press the button "
      "under a track.")}
""")

chapter("Akaizer timestretch", f"""
<p>The classic jungle timestretch, ported line for line from Akaizer v1.2. Use it three ways: as a Sample Editor
effect, as a live play mode, and as FX commands per step.</p>
<h3>1. In the Sample Editor (render it)</h3>
{steps("Open the Sample Editor on the instrument.",
       "Select the part to stretch, or leave the whole sample.",
       "Choose <b>Akaizer</b> in the effect list.",
       "Set <b>Stretch</b>, <b>Cycle Len</b>, <b>Cycle Freq</b>, <b>Pitch</b> and <b>Loop BPM</b> with the encoder.",
       f"Press {k('Preview')} to hear it, then {k('Apply')} to keep it.")}
{fig(fig_akaizer_editor(), "Stretch 200 % doubles the length at the same pitch. Set Loop BPM to the break's tempo "
     "and it fits the project tempo instead.")}
<h3>2. As a live play mode</h3>
{steps("Open the instrument's <b>Sample Playback</b> screen.",
       "In the play mode list (far right) choose <b>Akaizer</b>.",
       "Set Start and End as for 1-Shot.",
       f"{k('F3')} sets <b>Stretch</b> (press again for <b>Loop BPM</b>); {k('F4')} sets <b>Cycle Len</b> "
       "(press again for <b>Cycle Freq</b>).")}
{fig(fig_akaizer_play(), "With Loop BPM set, the stretch follows the project tempo live.")}
<h3>3. Per step, with FX</h3>
{fig(fig_fx_column(), "K changes the stretch and Y the grain size, on that step and the note already playing.")}
""")

chapter("Faster sample browser", f"""
<p>The Sample Loader opens folders much faster, shows up to 499 samples as one list, and remembers folders it has
already checked.</p>
{steps("Open the Sample Loader and go into a folder. The first time, it checks each sample as before.",
       "Next time you open that folder, the list appears straight away.",
       "Add, remove or rename samples and that folder is checked again once, then remembered again.")}
{fig(fig_browser(), "A 312-sample folder: four split entries before, one list now.")}
{note("Tip", "Keep folders under 499 samples (Breaks, Bass, FX…). The index is in the hidden folder "
      "<b>/.TwistedIndex</b>; it's safe to delete, folders are just checked again.")}
""")

chapter("Crop to New", f"""
<p>Copy part of a sample into a new instrument, leaving the original untouched. Ideal for chopping a break.</p>
{steps("Open the sample in the <b>Sample Editor</b>.",
       f"Set {k('F1')} <b>Start</b> and {k('F2')} <b>End</b> around the hit or loop ({k('F3')} Zoom helps).",
       f"Press {k('F5')} <b>Crop to New</b>.",
       "The part goes into the first empty instrument slot; the message says which. The editor opens it.",
       "To chop the next hit, pick the original again with <kbd>Instr</kbd>, move the points and repeat.")}
{fig(fig_crop(), "Start and End mark the part to copy. The new instrument is named after the original with “crop”.")}
""")

chapter("The new synths", f"""
<p>Five synth engines are added to the Tracker+, next to the stock ones.</p>
{steps("Go to the <b>Instrument</b> screen and pick a synth slot (SYN 1–3).",
       "Choose the model: <b>REESE</b>, <b>CRAFTY</b>, <b>SUB</b>, <b>JUNO</b> or <b>DX7</b>.",
       f"Press {k('Params')} to open the patch editor, turn <b>Preset</b> (DX7: <b>Voice</b>) to pick a sound.",
       "Shape it on the other pages. Every knob moves the preset's own value; switches start on "
       "<b>Preset (…)</b> showing the preset's choice.")}
{fig(fig_models(), "The model list: the five red ones are added by this firmware.")}
<table><tr><th>Engine</th><th>What it is</th><th>Notes</th></tr>
<tr><td><b>REESE</b></td><td>DREADNOUGHT's Reese bass: detuned saws, notch sweep, sub, drive, chorus</td><td>Mono, 10 presets</td></tr>
<tr><td><b>CRAFTY</b></td><td>Crafty Synth (CRAFTsynth 2.0 style) wavetable synth with mod matrix, arp and effects</td><td>Mono, 64 presets, your wavetables</td></tr>
<tr><td><b>SUB</b></td><td>SH-101-style jungle bass with accent, drive and a clean sub split</td><td>Mono, 13 presets</td></tr>
<tr><td><b>JUNO</b></td><td>Juno-60/106-style poly with HPF and Chorus I / II</td><td>6 voices, 17 presets</td></tr>
<tr><td><b>DX7</b></td><td>Six-operator FM that reads your DX7 banks</td><td>6 voices, 10 voices + 8 banks</td></tr></table>
{fig(fig_patch_editor(highlight=()), "The patch editor: pages on the left, the page's settings on the right.")}
{note("Sharing projects", "Stock firmware can't play these engines. Resample a part to audio before sharing a "
      "project with someone on stock firmware.", "warn")}
""")

chapter("CRAFTY: your wavetables", f"""
<p>CRAFTY can play wavetables from the SD card in two ways.</p>
<h3>Wavetable files (up to 4,000, recommended)</h3>
{steps("Put WAV wavetables anywhere under <b>/Crafty/Wavetables</b> on the card. Sub-folders (Basses, Pads…) "
       "make browsing easy. Serum and Vital tables work.",
       "Choose CRAFTY on a synth slot (or load a project with it). The folders are scanned in the background.",
       "Open the patch editor, go to the <b>Oscillators</b> page.",
       "Turn <b>Table 1 File</b> (or <b>Table 2 File</b>). It steps through your files as <b>Folder/Name</b>; "
       "stop on one and it loads a moment later, so you can scroll and listen.",
       f"Hold {k('Shift')} while turning to jump a whole folder at a time. <b>Off (Bank)</b> goes back to "
       "the bank.")}
{fig(fig_crafty_osc(), "Table 1 File set to a file in the Basses folder.")}
{bullets("The file is saved with the patch and the project.",
         "Each file gets a permanent number in <b>/Crafty/TableIndex.txt</b>. Don't delete that file.",
         "Adding or deleting tables is fine. Renaming or moving one makes it a new file: patches using the old "
         "name show <b>Missing</b> and play the bank.")}
<h3>USER banks (32, shared with the plugin and FM-1)</h3>
{bullets("WAVs directly in <b>/Crafty/Wavetables</b> also become banks <b>USER 1, USER 2…</b> on Bank 1 / Bank 2.",
         "Copy the plugin's user file to <b>/Crafty/Crafty Synth.user</b> to get its 128 user presets "
         "(after the factory ones) and its banks.")}
<h3>Where everything goes on the card</h3>
{fig(fig_sd_tree(), "The folders and files the Twisted features use.")}
""")

chapter("Saved patches and Random Patch", f"""
<h3>Your saved patches in the Preset list</h3>
<p>On REESE, CRAFTY, SUB, JUNO and DX7 the Preset list also shows the patches you've saved for that model.</p>
{steps("Save a patch as usual (<b>Save</b> / <b>Save As</b> in the patch editor).",
       "Turn <b>Preset</b> (DX7: <b>Voice</b>) past the built-in presets.",
       "Your patches follow, each starting with <b>&gt;</b>. Stop on one and it loads.")}
{fig(fig_preset_list(), "Built-in presets first, then your saved patches.")}
<h3>Random Patch</h3>
{steps("Open the patch editor of any synth.",
       f"Press {k('F4')} <b>Random Patch</b>. Each press is a new sound.",
       "Found one you like? Press <b>Save As</b> to keep it.")}
{fig(fig_patch_editor(highlight=(3,), preset_value="Neuro (random)"), "Random Patch is the fourth button, next to Init Patch.")}
{fig(fig_random_shift(), "On CRAFTY, Shift keeps the current wavetables.")}
{bullets("REESE, CRAFTY, SUB, JUNO, DX7: a random preset, then knobs nudged around it, so results stay playable.",
         "Stock models: every setting random, with envelopes leaning short.",
         "Volume, tuning, tempo, arp, glide and pan are left alone, so it stays in key and at the same level.",
         "Settings that could leave a note droning (Amp EG amount, DX7 algorithm, delay feedback, reverb tails) "
         "are left alone too.")}
""")

chapter("Capture", f"""
<p>The Tracker always listens to what you play on the pads or a MIDI keyboard. Played something good? Capture puts
it into the pattern, quantised to the steps.</p>
{steps("Play: over the pattern while it plays, or with it stopped.",
       "In the pattern editor, put the cursor on the track (and the start step, if you played while stopped).",
       f"Hold {k('Shift')} and press {k('Instr')}. (Or {k('F8')} <b>More</b> to the third page, "
       f"{k('F4')} <b>Capture Played</b>.)",
       "The message says how many notes went in. Don't like it? <b>Undo</b> takes the whole capture back.")}
{fig(fig_capture_flow(), "Play, press Shift + Instr, and the notes are in the pattern.")}
{fig(fig_capture_passes(), "Over a looping pattern every time round is a separate take, so loops never pile up.")}
{bullets("<b>While playing:</b> each note lands on the nearest step to where you played it.",
         "<b>While stopped:</b> the notes since your last pause of over 4 seconds, from the cursor at the tempo.",
         "Notes use the current instrument. Chords spread over the next free tracks of the same kind.",
         "It never writes over a note; the message says how many were skipped.",
         "Note-offs go where you let go, unless the next note ends the note anyway.",
         "Velocity is written if your recording options record velocity.",
         "If you played over another pattern (in song mode), it tells you which one to open.")}
""")

chapter("Random names", f"""
<p>Whenever the keyboard offers a random name (projects, patches, samples, patterns), it now starts with
<b>TG - </b> and every word starts with a capital letter.</p>
{steps("Open any name keyboard (for example <b>Save Project</b>).",
       f"Press {k('F2')} <b>Auto Name</b>. Press again for another.")}
{fig(fig_names(), "Auto Name always starts TG - .")}
""")

chapter("Performance and crash reports", f"""
<h3>The audio load box</h3>
<p>A coloured box at the top right appears when the audio processing is busy.</p>
{fig(fig_load_box(), "Yellow is fine. Red means the audio can't keep up.")}
{bullets("CRAFTY is the heaviest synth. Its Reverb, OTT, Spread, Chorus and Phaser cost the most: turn them down on a "
         "patch to lighten it.",
         "The synths stop working out sound 2 seconds after they go silent, so idle instruments cost nothing.")}
<h3>If the Tracker freezes</h3>
<p>Instead of staying stuck, the Tracker restarts itself after about 10 seconds and notes where it was.</p>
{fig(fig_restart(), "After a restart you'll see this message.")}
{steps("After the restart, take the SD card out (or connect it) and open <b>TwistedCrash.txt</b> in its top level.",
       "Send the last few lines, with what you were doing at the time. That pinpoints the cause.")}
""")

QUICK = [
    ("Song tools on / off", "Song screen, <kbd>Insert</kbd>"),
    ("Name a section", "<kbd>Rec</kbd>, first slot, <kbd>F1</kbd>, type, <kbd>F8</kbd>"),
    ("Remove a section", "<kbd>Rec</kbd>, slot in it, <kbd>Shift</kbd> + <kbd>F1</kbd>"),
    ("Name a pattern", "Slot, <kbd>F2</kbd>, type, <kbd>F8</kbd>"),
    ("Loop this section / jump", "<kbd>F3</kbd>, then select a slot elsewhere while playing"),
    ("Loop highlighted slots", "<kbd>Shift</kbd> + arrows in the grid, <kbd>F4</kbd>"),
    ("Own copy of a slot", "<kbd>Rec</kbd>, slot, <kbd>F5</kbd>"),
    ("Linked variation / unlink", "<kbd>Rec</kbd>, slot, <kbd>F6</kbd> / <kbd>Shift</kbd> + <kbd>F6</kbd>"),
    ("Colour blocks", "Select, <kbd>Insert</kbd>, <kbd>F7</kbd>, <kbd>F1</kbd>–<kbd>F8</kbd>"),
    ("Colour a track (pattern editor)", "<kbd>F8</kbd> More to the Name page, <kbd>F3</kbd>"),
    ("Solo a track", "Grid cursor on the track, <kbd>F8</kbd>"),
    ("Capture what you played", "Pattern editor, <kbd>Shift</kbd> + <kbd>Instr</kbd>"),
    ("Akaizer a sample", "Sample Editor, effect Akaizer, Preview, Apply"),
    ("Live Akaizer", "Sample Playback, play mode Akaizer, <kbd>F3</kbd> / <kbd>F4</kbd>"),
    ("Stretch / grain per step", "FX <b>K</b> (stretch %) / <b>Y</b> (cycle ÷ 10)"),
    ("Chop to a new instrument", "Sample Editor, Start / End, <kbd>F5</kbd>"),
    ("New synth engine", "Instrument, SYN slot, model REESE / CRAFTY / SUB / JUNO / DX7"),
    ("Random patch", "Patch editor, <kbd>F4</kbd> (<kbd>Shift</kbd>: keep wavetables)"),
    ("Load a saved patch", "Preset list, scroll past the built-ins to <b>&gt;</b> names"),
    ("CRAFTY wavetable file", "Oscillators page, Table 1 / 2 File (<kbd>Shift</kbd>: by folder)"),
    ("DX7 banks", "Copy .syx banks to <b>/DX7</b>, choose DX7"),
]

# ---------------------------------------------------------------- page
css = """
@page { size: A4; margin: 16mm 15mm 18mm 15mm; }
* { box-sizing: border-box; }
body { margin:0; color:#1a1a1a; background:#fff; font-family:"Helvetica Neue",Helvetica,Arial,sans-serif;
       font-size: 12pt; line-height: 1.5; }
h2 { font-size: 22pt; margin: 0 0 4mm; padding-bottom: 2mm; border-bottom: 3px solid #1a1a1a; }
h2 .n { color:#b3121b; margin-right: 3mm; }
h3 { font-size: 14pt; margin: 6mm 0 2mm; break-after: avoid; }
p { margin: 0 0 3mm; }
section.ch { break-before: page; } section.ch:first-of-type { break-before: auto; }
ol.steps { counter-reset: s; list-style: none; padding: 0; margin: 0 0 4mm; break-inside: avoid; }
ol.steps li { counter-increment: s; position: relative; padding: 1.5mm 0 1.5mm 11mm; margin: 0;
              border-bottom: 1px solid #e3e3e3; }
ol.steps li::before { content: counter(s); position: absolute; left: 0; top: 1.2mm; width: 7.5mm; height: 7.5mm;
              border-radius: 50%; background:#b3121b; color:#fff; font-weight:bold; text-align:center;
              line-height: 7.5mm; font-size: 11pt; }
ul { margin: 0 0 4mm; padding-left: 6mm; } ul li { margin-bottom: 1.2mm; }
figure { margin: 4mm 0 5mm; break-inside: avoid; }
figure svg { display:block; }
figcaption { font-size: 10.5pt; color:#444; margin-top: 2mm; border-left: 3px solid #b3121b; padding-left: 3mm; }
kbd { display:inline-block; font: bold 10.5pt Helvetica,Arial,sans-serif; border: 1.6px solid #1a1a1a;
      border-radius: 4px; padding: 0 2mm; background:#fff; line-height: 1.45; white-space: nowrap; }
table { width:100%; border-collapse: collapse; margin: 2mm 0 5mm; font-size: 11pt; break-inside: avoid; }
th, td { text-align:left; border-bottom: 1px solid #c8c8c8; padding: 1.8mm 2mm; vertical-align: top; }
th { border-bottom: 2px solid #1a1a1a; }
.note { border: 2px solid #1a1a1a; border-radius: 6px; padding: 3mm 4mm; margin: 3mm 0 5mm; background:#f4f4f4;
        break-inside: avoid; }
.note b:first-child { color:#b3121b; margin-right: 1.5mm; }
.note.warn { border-color:#b3121b; background:#fff3f3; }
.cover { break-after: page; }
.cover img { width: 88%; display:block; margin: 0 auto; }
.cover h1 { font-size: 34pt; margin: 6mm 0 2mm; }
.cover .sub { font-size: 15pt; }
.cover .meta { margin-top: 8mm; font-size: 10.5pt; color:#555; border-top: 1px solid #c8c8c8; padding-top: 3mm; }
.toc ol { columns: 2; font-size: 13pt; padding-left: 7mm; } .toc li { margin-bottom: 2mm; }
"""

toc = "".join(f"<li>{t}</li>" for t, _ in chapters) + "<li>Quick reference</li>"
body = f"""
<div class="cover">
  <div>
    <img src="data:image/png;base64,{splash}" alt="Twisted Tracker logo">
    <h1>New Features Guide</h1>
    <div class="sub">Step-by-step walkthroughs of everything added in the Twisted PolyEnd Tracker firmware,
    with a picture for each.</div>
  </div>
  <div class="toc"><h3>Contents</h3><ol>{toc}</ol></div>
  <div class="meta"><b>Firmware {VERSION}</b> for the Polyend Tracker+ · Twisted Genetics · December 2026<br>
  An unofficial community fork of Polyend Tracker Community Edition. Not made or supported by Polyend.
  Keep backups of your projects.</div>
</div>
"""
for i, (t, h) in enumerate(chapters, 1):
    body += f'<section class="ch"><h2><span class="n">{i}</span>{t}</h2>{h}</section>'
rows = "".join(f"<tr><td><b>{a}</b></td><td>{b}</td></tr>" for a, b in QUICK)
body += (f'<section class="ch"><h2><span class="n">{len(chapters)+1}</span>Quick reference</h2>'
         f'<table><tr><th>To do this</th><th>Press</th></tr>{rows}</table></section>')

open("guide.html", "w").write(f"<!doctype html><html><head><meta charset='utf-8'><title>Twisted Tracker New "
                              f"Features Guide</title><style>{css}</style></head><body>{body}</body></html>")
print("chapters", len(chapters))
