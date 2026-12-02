"""The guide's illustrations (all drawn, light background, big text). The Tracker's real screen is dark."""
from svg import *

W = 900


# ------------------------------------------------------------------ the keys used in this guide
def fig_keys():
    o = text(0, 24, "The keys this guide uses (schematic, not to scale)", 18, "bold", MUTED)
    y = 50
    groups = [
        ("Modifiers", ["Shift", "Insert", "Delete", "Copy"]),
        ("Transport", ["Play", "Rec"]),
        ("Step / screen", ["Note", "Instr", "Pattern", "Params"]),
    ]
    for gi, (name, ks) in enumerate(groups):
        x = 0
        o += text(x, y + gi * 70 + 27, name, 17, "bold", MUTED)
        x = 170
        for k in ks:
            s, w = key(x, y + gi * 70, k)
            o += s
            x += w + 14
    # F keys
    yy = y + 3 * 70
    o += text(0, yy + 27, "Screen buttons", 17, "bold", MUTED)
    for i in range(8):
        s, w = key(170 + i * 72, yy, f"F{i+1}", 60)
        o += s
    o += text(170, yy + 66, "the eight buttons under the screen: their labels change with the page", 15, "normal", MUTED)
    # encoder + arrows
    ex, ey = 836, 110
    o += f'<circle cx="{ex}" cy="{ey}" r="44" fill="#fff" stroke="{INK}" stroke-width="3"/>'
    o += f'<circle cx="{ex}" cy="{ey}" r="12" fill="{INK}"/>'
    o += text(ex, ey + 70, "Encoder", 16, "bold", INK, "middle")
    ax, ay = 836, 250
    for dx, dy, lab in ((0, -42, "▲"), (0, 42, "▼"), (-42, 0, "◀"), (42, 0, "▶")):
        o += rect(ax + dx - 18, ay + dy - 18, 36, 36, "#fff", INK, 2, 6) + text(ax + dx, ay + dy + 7, lab, 18, "bold", INK, "middle")
    o += text(ax, ay + 88, "Arrows", 16, "bold", INK, "middle")
    return svg(W, 360, o, "Keys used in this guide")


# ------------------------------------------------------------------ song screen helpers
SLOTS = [("01", "Intro beat", None), ("02", "Intro beat", None), ("03", "DROP: AMEN CHOP", "sec"),
         ("04", "~AMEN CHOP", None), ("05", "Reese roll", None), ("06", "BREAK: Pads", "sec"),
         ("07", "Pads 2", None), ("08", "Outro", None)]
TRACK_COL = ["blue", "blue", "red", "orange", "purple", None, "yellow", None]


def song_body(sel=4, loop=(2, 4), queued=None, grid_sel=None, solo=None, show_cols=True, rows=8, x0=20, y0=60):
    o = ""
    cw, rh = 34, 40
    # grid of blocks: 8 tracks x rows slots
    for r in range(rows):
        y = y0 + r * rh
        for t in range(8):
            x = x0 + t * (cw + 6)
            has = (r + t) % 5 != 3
            col = BLOCK.get(TRACK_COL[t]) if (show_cols and TRACK_COL[t]) else "#cfcfcf"
            if not has:
                o += rect(x, y + 4, cw, rh - 8, "#fff", RULE, 1, 3)
                continue
            dim = solo is not None and t != solo
            o += rect(x, y + 4, cw, rh - 8, col if not dim else "#e6e6e6", INK if not dim else RULE, 1.2, 3)
    gx1 = x0 + 8 * (cw + 6)
    # section dividers
    for r, (_, _, kind) in enumerate(SLOTS[:rows]):
        if kind == "sec":
            y = y0 + r * rh + 2
            o += line(x0 - 6, y, gx1 + 380, y, ACCENT, 4)
    # list
    lx = gx1 + 20
    for r, (n, name, kind) in enumerate(SLOTS[:rows]):
        y = y0 + r * rh
        if r == sel:
            o += rect(lx - 6, y + 4, 370, rh - 8, ACCENT_BG, ACCENT, 2, 4)
        o += text(lx + 8, y + 27, n, 18, "bold", MUTED)
        o += text(lx + 50, y + 27, name, 19, "bold")
    if loop:
        a, b = loop
        o += f'<rect x="{lx-18}" y="{y0 + a*rh + 4}" width="8" height="{(b-a+1)*rh - 8}" fill="{ACCENT}"/>'
    if queued is not None:
        o += f'<rect x="{lx-18}" y="{y0 + queued*rh + 4}" width="8" height="{rh - 8}" fill="{GREEN}"/>'
    if grid_sel:
        (r1, t1), (r2, t2) = grid_sel
        o += rect(x0 + t1 * (cw + 6) - 5, y0 + r1 * rh, (t2 - t1 + 1) * (cw + 6) + 4, (r2 - r1 + 1) * rh,
                  "none", ACCENT, 3, 4, "8 5")
    return o


TOOLS = [("Section", "Name"), ("Pattern", "Name"), ("Loop", "Section"), ("Loop", "Selection"),
         ("Clone", "In Place"), ("Make", "Variation"), ("Block", "Colour"), ("Solo", "Track")]


def fig_song_tools():
    b = song_body()
    b += text(20, 400, "block grid (8 tracks)", 15, "normal", MUTED)
    b += text(360, 400, "song list (slots)", 15, "normal", MUTED)
    o = screen(W, 500, "Song", b, TOOLS, title_right="LOOP: DROP")
    o += badge(W - 30, 140, 1) + badge(338, 184, 2) + badge(338, 300, 3)
    return svg(W, 530, o, "Song screen with the tools page")


def fig_section_name():
    b = text(40, 100, "Section name", 20, "bold", MUTED)
    b += rect(40, 116, 520, 56, "#fff", INK, 3, 6) + text(58, 154, "DROP_", 28, "bold")
    rows = ["1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM .:"]
    for r, s in enumerate(rows):
        for c, ch in enumerate(s):
            x, y = 40 + c * 50, 196 + r * 50
            hi = (r, c) == (2, 2)
            b += rect(x, y, 44, 44, ACCENT_BG if hi else "#fff", ACCENT if hi else RULE, 2 if hi else 1, 5)
            b += text(x + 22, y + 30, ch, 20, "bold", INK, "middle")
    b += text(600, 150, "Pads: type the letter", 18, "bold")
    b += text(600, 180, "Arrows: move on the keys", 18)
    b += text(600, 210, "F1 / Insert: type the key", 18)
    b += text(600, 240, "Delete: backspace", 18)
    o = screen(W, 500, "Song · Section Name", b,
               [("", ""), "", "", "", "", "", "Cancel", "Save"], highlight=(7,))
    return svg(W, 530, o, "Typing a section name")


def fig_live_jump():
    b = song_body(sel=5, loop=(2, 4), queued=5)
    b += arrow(810, 200, 810, 262, GREEN)
    b += text(700, 230, "jumps at the", 15, "bold", GREEN)
    b += text(700, 248, "end of the pattern", 15, "bold", GREEN)
    o = screen(W, 500, "Song", b, TOOLS, highlight=(2,), title_right="LOOP: DROP")
    return svg(W, 530, o, "Loop Section with a queued jump")


def fig_loop_selection():
    b = song_body(sel=None, loop=(4, 6), grid_sel=((4, 0), (6, 7)))
    o = screen(W, 500, "Song", b, TOOLS, highlight=(3,), title_right="LOOP: 5-7")
    o += badge(16, 226, 1)
    return svg(W, 530, o, "Loop Selection")


def fig_clone():
    o = ""
    for side, (title, pats, note) in enumerate((("Before", ["4", "4", "4", "4"], "every slot plays pattern 4"),
                                                ("After Clone In Place on slot 7", ["4", "4", "23", "4"],
                                                 "slot 7 has its own copy"))):
        x = side * 460
        o += text(x, 24, title, 19, "bold")
        for i, p in enumerate(pats):
            y = 44 + i * 50
            hi = side == 1 and i == 2
            o += rect(x, y, 400, 42, ACCENT_BG if hi else "#fff", ACCENT if hi else INK, 3 if hi else 2, 6)
            o += text(x + 14, y + 28, f"slot {5 + i}", 18, "bold", MUTED)
            o += text(x + 130, y + 28, f"pattern {p}", 19, "bold")
        o += text(x, 262, note, 16, "normal", MUTED, italic=True)
    o += arrow(410, 140, 452, 140)
    o += popup(450, 320, "Slot 7 now plays pattern 23", w=460)
    o += text(450, 395, "Copies only use patterns 11 and up: 1–10 stay free for your ideas.", 17, "bold", ACCENT, "middle")
    return svg(W, 410, o, "Clone In Place")


def fig_variation():
    o = text(0, 24, "Original: AMEN CHOP", 19, "bold") + text(500, 24, "Variation: ~AMEN CHOP", 19, "bold")
    tracks = [("Kick", False), ("Snare", True), ("Hats", False), ("Bass", False)]
    for i, (name, owned) in enumerate(tracks):
        y = 46 + i * 56
        o += rect(0, y, 380, 46, "#fff", INK, 2, 6) + text(16, y + 30, name, 19, "bold")
        o += rect(500, y, 380, 46, ACCENT_BG if owned else "#fff", ACCENT if owned else INK, 3 if owned else 2, 6)
        o += text(516, y + 30, name, 19, "bold")
        if owned:
            o += text(864, y + 30, "changed: its own", 16, "bold", ACCENT, "end")
            o += line(388, y + 23, 490, y + 23, RULE, 2, "6 6")
        else:
            o += arrow(388, y + 23, 490, y + 23, GREEN)
            o += text(864, y + 30, "follows", 16, "bold", GREEN, "end")
    o += text(0, 290, "Change the kick in the original and the variation's kick changes too.", 17)
    o += text(0, 316, "The snare was changed in the variation, so it no longer follows.", 17)
    return svg(W, 330, o, "Linked variation")


def fig_colour_picker():
    names = ["Red", "Orange", "Yellow", "Green", "Cyan", "Blue", "Purple", "Pink"]
    b = song_body(sel=None, loop=None, grid_sel=((2, 0), (5, 1)))
    o = screen(W, 500, "Block Colour:  DELETE clears,  INSERT cancels", b)
    bw = (W - 18) / 8
    for i, n in enumerate(names):
        x = 9 + i * bw
        o += rect(x + 3, 426, bw - 6, 62, BLOCK[n.lower()], INK, 2, 6)
        o += text(x + bw / 2, 464, n, 17, "bold", INK, "middle")
        o += text(x + bw / 2, 522, f"F{i+1}", 14, "bold", MUTED, "middle")
    return svg(W, 530, o, "Block colour picker")


def fig_pattern_colours():
    b = ""
    names = [("Kick", "blue"), ("Snare", "blue"), ("Bass", "red"), ("Break", "orange"), ("Pads", "purple"),
             ("FX", None), ("Lead", "yellow"), ("Vox", None)]
    cw = (W - 40) / 8
    for i, (n, c) in enumerate(names):
        x = 20 + i * cw
        b += rect(x + 2, 58, cw - 4, 40, BLOCK.get(c, "#ffffff") if c else "#ffffff", INK, 2, 4)
        b += text(x + cw / 2, 85, n, 18, "bold", INK, "middle")
        for s in range(6):
            y = 108 + s * 44
            note = ["C-4", "---", "D#4", "---", "OFF", "---"][(s + i) % 6]
            b += text(x + cw / 2, y + 28, note, 18, "bold" if note != "---" else "normal",
                      INK if note != "---" else RULE, "middle")
    o = screen(W, 470, "Pattern 04 · AMEN CHOP", b,
               [("Pattern", "Name"), ("Track", "Name"), ("Track", "Colour"), ("Capture", "Played"), "", "", "",
                "More"], highlight=(2,))
    return svg(W, 500, o, "Track colours in the pattern editor")


def fig_solo():
    b = song_body(sel=None, loop=None, solo=2)
    o = screen(W, 500, "Song", b, [("Section", "Name"), ("Pattern", "Name"), ("Loop", "Section"),
                                    ("Loop", "Selection"), ("Clone", "In Place"), ("Make", "Variation"),
                                    ("Block", "Colour"), ("Solo Track", "ON")], highlight=(7,))
    o += arrow(105, 52, 105, 76)
    return svg(W, 530, o, "Solo Track")


# ------------------------------------------------------------------ sample tools
def wave(x, y, w, h, seed=3, sel=None, col=INK):
    import math
    pts = []
    for i in range(int(w)):
        t = i / w
        a = (0.35 + 0.65 * abs(math.sin(t * 9.0 + seed))) * math.exp(-((t * 7) % 1.0) * 2.2)
        v = math.sin(i * 0.9 + seed) * a
        pts.append((x + i, y + h / 2 - v * h * 0.45))
    o = ""
    if sel:
        o += f'<rect x="{x + sel[0]*w}" y="{y}" width="{(sel[1]-sel[0])*w}" height="{h}" fill="{ACCENT_BG}"/>'
    o += '<polyline fill="none" stroke="%s" stroke-width="1.6" points="%s"/>' % (
        col, " ".join(f"{a:.1f},{b:.1f}" for a, b in pts))
    o += line(x, y + h / 2, x + w, y + h / 2, RULE, 1)
    return o


def fig_akaizer_editor():
    b = wave(30, 70, 520, 220, sel=(0.2, 0.7))
    b += text(30, 320, "selection (or the whole sample)", 15, "normal", MUTED)
    rows = [("Stretch", "200 %"), ("Cycle Len", "800 smp"), ("Cycle Freq", "Auto"), ("Pitch", "0 st"),
            ("Loop BPM", "Off")]
    for i, (k, v) in enumerate(rows):
        y = 74 + i * 48
        hi = i == 0
        b += rect(580, y, 300, 40, ACCENT_BG if hi else "#fff", ACCENT if hi else RULE, 2, 5)
        b += text(594, y + 27, k, 18, "bold") + text(866, y + 27, v, 18, "bold", INK, "end")
    o = screen(W, 470, "Sample Editor · Akaizer", b,
               [("Start", ""), ("End", ""), ("Zoom", ""), ("Undo", ""), ("Crop", "to New"), ("Apply", ""),
                ("Preview", ""), ("Effect", "")], highlight=(5, 6))
    return svg(W, 500, o, "Akaizer in the Sample Editor")


def fig_akaizer_play():
    b = wave(30, 70, 840, 220, seed=1.4, sel=(0.08, 0.92))
    o = screen(W, 470, "Sample Playback · Akaizer", b,
               [("Preview", "-"), ("Start", "0.000 s"), ("Stretch", "125 %"), ("Cycle Len", "800 smp"),
                ("End", "1.846 s"), ("Zoom", "1.00"), ("", ""), ("Akaizer", "")], highlight=(2, 3, 7))
    return svg(W, 500, o, "Akaizer play mode")


def fig_fx_column():
    o = text(0, 24, "A pattern track using the Akaizer FX", 19, "bold")
    head = ["Step", "Note", "Instr", "Vol", "FX 1", "FX 2"]
    xs = [0, 110, 250, 380, 500, 680]
    for x, h in zip(xs, head):
        o += text(x, 60, h, 18, "bold", MUTED)
    rows = [("00", "C-4", "03", "--", "K100", "Y080"), ("04", "---", "--", "--", "K200", "----"),
            ("08", "---", "--", "--", "----", "Y008"), ("12", "C-4", "03", "--", "K050", "----")]
    for r, row in enumerate(rows):
        y = 96 + r * 44
        o += rect(-6, y - 28, 880, 38, "#fff" if r % 2 else PANEL, RULE, 1, 4)
        for i, (x, v) in enumerate(zip(xs, row)):
            hi = i >= 4 and v.strip("-")
            o += text(x, y, v, 19, "bold" if hi else "normal", ACCENT if hi else INK)
    o += text(0, 300, "K = stretch % (K200 twice as long)    Y = cycle length ÷ 10 (Y008 = very grainy)", 17, "bold")
    return svg(W, 316, o, "Akaizer FX in a pattern")


def fig_browser():
    o = text(0, 24, "Stock firmware", 19, "bold") + text(470, 24, "Twisted", 19, "bold", ACCENT)
    left = ["/Breaks (1-99)", "/Breaks (100-198)", "/Breaks (199-297)", "/Breaks (298-312)"]
    right = ["/Breaks", "  amen_170.wav", "  apache_165.wav", "  think_172.wav", "  … 312 samples, one list"]
    for i, s in enumerate(left):
        o += rect(0, 44 + i * 46, 400, 38, "#fff", INK, 2, 5) + text(14, 70 + i * 46, s, 18, "bold")
    for i, s in enumerate(right):
        hi = i == 0
        o += rect(470, 44 + i * 46, 420, 38, ACCENT_BG if hi else "#fff", ACCENT if hi else INK, 2, 5)
        o += text(484, 70 + i * 46, s, 18, "bold")
    o += text(0, 300, "First visit: the folder is checked and indexed. Next visit: the list appears at once.", 17)
    return svg(W, 316, o, "Faster sample browser")


def fig_crop():
    b = wave(30, 70, 840, 220, seed=2.2, sel=(0.32, 0.5))
    b += line(30 + 0.32 * 840, 64, 30 + 0.32 * 840, 296, ACCENT, 3) + text(30 + 0.32 * 840, 316, "Start", 17, "bold", ACCENT, "middle")
    b += line(30 + 0.50 * 840, 64, 30 + 0.50 * 840, 296, ACCENT, 3) + text(30 + 0.50 * 840, 316, "End", 17, "bold", ACCENT, "middle")
    b += popup(640, 376, "Cropped to instrument 12", "amen_170 crop", 400)
    o = screen(W, 500, "Sample Editor · amen_170", b,
               [("Start", ""), ("End", ""), ("Zoom", ""), ("Undo", ""), ("Crop", "to New"), ("Select", "effect"),
                ("Preview", ""), ("Effect", "")], highlight=(0, 1, 4))
    return svg(W, 530, o, "Crop to New")


# ------------------------------------------------------------------ synths
def fig_models():
    stock = ["ACD", "FAT", "VAP", "WTFM", "PERC", "DIRT", "CHIP"]
    new = ["REESE", "CRAFTY", "SUB", "JUNO", "DX7"]
    b = text(30, 90, "Model", 19, "bold", MUTED)
    for i, m in enumerate(stock + new):
        col, row = i % 4, i // 4
        x, y = 30 + col * 215, 106 + row * 70
        isn = m in new
        b += rect(x, y, 200, 56, ACCENT_BG if isn else "#fff", ACCENT if isn else INK, 3 if isn else 2, 8)
        b += text(x + 100, y + 37, m, 24, "bold", INK, "middle")
    b += text(30, 345, "Red = added by Twisted firmware", 17, "bold", ACCENT)
    o = screen(W, 470, "Instrument · SYN 1", b)
    return svg(W, 470, o, "Choosing a synth model")


def fig_patch_editor(highlight=(3,), preset_value="Classic", title="REESE · Patch"):
    secs = ["Preset", "Oscillators", "Filter", "Filter Env", "Amp Env", "LFO", "Glide", "Voice", "FX"]
    b = ""
    for i, s in enumerate(secs):
        y = 62 + i * 36
        hi = i == 0
        b += rect(20, y, 220, 32, ACCENT_BG if hi else "#fff", ACCENT if hi else RULE, 2, 4)
        b += text(34, y + 23, s, 17, "bold")
    params = [("Preset", preset_value), ("Oscillators", "Preset (2 saws)"), ("Detune", "30 ct"), ("Sub", "60 %"),
              ("Cutoff", "900 Hz"), ("Drive", "20 %")]
    for i, (k, v) in enumerate(params):
        y = 62 + i * 52
        hi = i == 0
        b += rect(270, y, 600, 44, ACCENT_BG if hi else "#fff", ACCENT if hi else RULE, 2, 5)
        b += text(286, y + 29, k, 19, "bold") + text(854, y + 29, v, 19, "bold", INK, "end")
    o = screen(W, 470, title, b,
               ["Save", "Save As", ("Init", "Patch"), ("Random", "Patch"), "", "Parameter", "", "Back"],
               highlight=highlight)
    return svg(W, 500, o, "Synth patch editor")


def fig_preset_list():
    items = ["Hoover", "Init", "> TG - Dread Roller", "> TG - Night Bus", "> My Tech Reese"]
    b = text(40, 90, "Preset", 19, "bold", MUTED)
    for i, s in enumerate(items):
        y = 104 + i * 52
        hi = i == 3
        saved = s.startswith(">")
        b += rect(40, y, 560, 44, ACCENT_BG if hi else "#fff", ACCENT if hi else (INK if saved else RULE),
                  3 if hi else 2, 5)
        b += text(58, y + 30, s, 21, "bold", INK)
    b += text(630, 140, "built-in presets", 17, "bold", MUTED)
    b += text(630, 260, "your saved patches", 17, "bold", ACCENT)
    b += text(630, 284, "(start with >)", 17, "normal", ACCENT)
    b += line(620, 120, 620, 206, RULE, 3) + line(620, 214, 620, 360, ACCENT, 3)
    o = screen(W, 420, "REESE · Patch", b)
    return svg(W, 420, o, "Saved patches in the Preset list")


def fig_crafty_osc():
    params = [("Bank 1", "Preset (ANALOG)"), ("Table 1 File", "Basses/Growl 01"), ("Wave 1", "42 %"),
              ("Bank 2", "Preset (VOCAL)"), ("Table 2 File", "Off (Bank)"), ("Wave 2", "10 %"),
              ("Mix", "35 %"), ("Spread", "Preset (Uni 2)")]
    b = ""
    for i, (k, v) in enumerate(params):
        y = 60 + i * 46
        hi = i == 1
        b += rect(30, y, 840, 40, ACCENT_BG if hi else "#fff", ACCENT if hi else RULE, 2 if hi else 1.5, 5)
        b += text(46, y + 27, k, 19, "bold") + text(854, y + 27, v, 19, "bold", INK, "end")
    b += text(30, 452, "Turn: next / previous file.   Shift + turn: a whole folder at a time.", 17, "bold", ACCENT)
    o = screen(W, 470, "CRAFTY · Oscillators", b)
    return svg(W, 470, o, "CRAFTY wavetable files")


def fig_sd_tree():
    rows = [(0, "SD card", "", "dir"),
            (1, "Crafty", "", "dir"),
            (2, "Wavetables", "WAV tables, sub-folders allowed (up to 4,000)", "dir"),
            (3, "Basses", "", "dir"),
            (3, "Pads", "", "dir"),
            (2, "Crafty Synth.user", "plugin / FM-1 user presets and banks", "file"),
            (2, "TableIndex.txt", "file numbers: don't delete", "new"),
            (1, "DX7", "32-voice .syx banks (up to 8)", "dir"),
            (1, ".TwistedIndex", "sample-browser index (safe to delete)", "dir"),
            (1, "TwistedCrash.txt", "written after a freeze or crash", "new"),
            (1, "Projects", "your projects (twistedSong file inside)", "dir")]
    o = folder_tree(10, 34, rows, 21, 38)
    return svg(W, 450, o, "SD card folders")


def fig_random_shift():
    o, w = keys_combo(0, 10, ["Shift", "Random Patch"])
    o += text(w + 24, 38, "new settings, keep the wavetables", 19, "bold")
    s, w2 = key(0, 70, "Random Patch", pressed=True)
    o += s + text(w2 + 24, 98, "everything new, wavetables included", 19, "bold")
    return svg(W, 120, o, "Random Patch keys")


# ------------------------------------------------------------------ capture
def fig_capture_flow():
    o = ""
    # panel 1: play
    o += rect(0, 0, 270, 250, "#fff", INK, 2, 10) + badge(26, 26, 1)
    o += text(135, 34, "Play", 21, "bold", INK, "middle")
    for i in range(4):
        for j in range(3):
            o += rect(40 + i * 50, 60 + j * 50, 40, 40, ACCENT_BG if (i + j) % 3 == 0 else "#fff", INK, 2, 5)
    o += text(135, 236, "pads or a MIDI keyboard", 16, "normal", MUTED, "middle")
    # panel 2: keys
    o += rect(315, 0, 270, 250, "#fff", INK, 2, 10) + badge(341, 26, 2)
    o += text(450, 34, "Capture", 21, "bold", INK, "middle")
    k1, _ = key(345, 90, "Shift", 90, True)
    o += k1 + text(450, 118, "+", 24, "bold", INK, "middle")
    k2, _ = key(465, 90, "Instr", 90, True)
    o += k2 + text(450, 200, "in the pattern editor", 16, "normal", MUTED, "middle")
    # panel 3: pattern
    o += rect(630, 0, 270, 250, "#fff", INK, 2, 10) + badge(656, 26, 3)
    o += text(765, 34, "In the pattern", 21, "bold", INK, "middle")
    notes = ["C-4", "---", "D#4", "---", "G-4", "OFF"]
    for i, n in enumerate(notes):
        o += text(700, 74 + i * 28, f"{i*2:02d}", 17, "bold", MUTED)
        o += text(750, 74 + i * 28, n, 18, "bold", ACCENT if n not in ("---",) else RULE)
    o += arrow(272, 125, 312, 125) + arrow(587, 125, 627, 125)
    o += popup(450, 300, "Captured 3 notes", "", 360)
    return svg(W, 340, o, "Capture in three steps")


def fig_capture_passes():
    o = text(0, 22, "Playing over a looping pattern: each time round is a take", 18, "bold")
    passes = [("Pass 1", [0.1, 0.35, 0.6]), ("Pass 2", [0.12, 0.3, 0.55, 0.8]), ("Pass 3", [])]
    for i, (name, ns) in enumerate(passes):
        x = i * 300
        last = i == 1
        o += rect(x, 40, 280, 90, ACCENT_BG if last else "#fff", ACCENT if last else INK, 3 if last else 2, 8)
        o += text(x + 14, 66, name + (" (no notes)" if not ns else ""), 18, "bold")
        for n in ns:
            o += rect(x + 14 + n * 240, 84, 18, 30, ACCENT if last else INK, "none", 0, 3)
    o += text(300, 156, "Capture writes the last time round that had notes: pass 2", 18, "bold", ACCENT)
    return svg(W, 170, o, "Capture passes")


# ------------------------------------------------------------------ misc
def fig_names():
    b = text(40, 100, "Name", 19, "bold", MUTED)
    b += rect(40, 116, 820, 64, "#fff", INK, 3, 6) + text(60, 160, "TG - Nonchalant Cheese", 32, "bold")
    b += text(40, 230, "Auto Name always gives TG - and a capital on each word:", 18)
    for i, n in enumerate(("TG - Cake-Burn", "TG - Velvet Thunder", "TG - Sleepy Robot")):
        b += text(40 + i * 280, 266, n, 20, "bold", ACCENT)
    o = screen(W, 420, "Save Project", b, ["Enter", ("Auto", "Name"), "", "", "", "", "Cancel", "Save"],
               highlight=(1,))
    return svg(W, 450, o, "Random names")


def fig_load_box():
    o = ""
    for i, (col, lab, txt) in enumerate((("#f2c230", "Yellow", "85 %+ busy, fine"),
                                         ("#f08a2c", "Orange", "93 %+ near the limit"),
                                         ("#e2504a", "Red", "99 %+ overloaded: clicks, slow screen"))):
        y = i * 64
        o += rect(0, y, 400, 52, "#e2e2e2", INK, 2, 6) + text(16, y + 34, "Pattern 04", 20, "bold")
        o += rect(320, y + 10, 64, 32, col, INK, 2, 4)
        o += text(420, y + 34, f"{lab}: {txt}", 19, "bold")
    return svg(W, 190, o, "Audio load box")


def fig_restart():
    o = rect(0, 0, W, 170, PANEL, INK, 3, 10)
    o += popup(W / 2, 86, "Restarted after a freeze", "Details: TwistedCrash.txt", 520)
    return svg(W, 172, o, "Restart message")


def fig_splash_frame():
    return ""
