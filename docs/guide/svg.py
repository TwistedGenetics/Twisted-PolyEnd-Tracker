"""SVG helpers for the Twisted Tracker feature guide: light, high-contrast screen mock-ups and key caps."""
from html import escape as e

INK = "#1a1a1a"
MUTED = "#555"
RULE = "#9a9a9a"
PANEL = "#f4f4f4"
ACCENT = "#b3121b"
ACCENT_BG = "#fde3e3"
GREEN = "#1d7a2e"

BLOCK = {  # block colours, as on the Tracker (light versions for a light page)
    "red": "#e2504a", "orange": "#f08a2c", "yellow": "#f2c230", "green": "#4cae4f",
    "cyan": "#33b8c9", "blue": "#3f7fe0", "purple": "#9a63d6", "pink": "#e85fa8",
}


def svg(w, h, body, label=""):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="100%" '
            f'role="img" aria-label="{e(label)}" style="font-family:Helvetica,Arial,sans-serif">{body}</svg>')


def text(x, y, s, size=16, weight="normal", fill=INK, anchor="start", italic=False):
    st = ' font-style="italic"' if italic else ""
    return (f'<text x="{x}" y="{y}" font-size="{size}" font-weight="{weight}" fill="{fill}" '
            f'text-anchor="{anchor}"{st}>{e(s)}</text>')


def rect(x, y, w, h, fill="none", stroke=INK, sw=2, r=6, dash=None):
    d = f' stroke-dasharray="{dash}"' if dash else ""
    return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}"{d}/>'


def line(x1, y1, x2, y2, stroke=INK, sw=2, dash=None):
    d = f' stroke-dasharray="{dash}"' if dash else ""
    return f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="{stroke}" stroke-width="{sw}"{d}/>'


def badge(x, y, n, fill=ACCENT):
    """A numbered step marker."""
    return (f'<circle cx="{x}" cy="{y}" r="15" fill="{fill}"/>'
            + text(x, y + 6, str(n), 17, "bold", "#fff", "middle"))


def arrow(x1, y1, x2, y2, stroke=ACCENT, sw=3):
    import math
    a = math.atan2(y2 - y1, x2 - x1)
    hx1 = x2 - 14 * math.cos(a - 0.45)
    hy1 = y2 - 14 * math.sin(a - 0.45)
    hx2 = x2 - 14 * math.cos(a + 0.45)
    hy2 = y2 - 14 * math.sin(a + 0.45)
    return (line(x1, y1, x2, y2, stroke, sw)
            + f'<polygon points="{x2},{y2} {hx1:.1f},{hy1:.1f} {hx2:.1f},{hy2:.1f}" fill="{stroke}"/>')


def key(x, y, label, w=None, pressed=False, size=16):
    """A hardware key cap."""
    w = w or max(56, 12 * len(label) + 24)
    fill = ACCENT_BG if pressed else "#ffffff"
    stroke = ACCENT if pressed else INK
    return (rect(x, y, w, 40, fill, stroke, 3 if pressed else 2, 8)
            + text(x + w / 2, y + 26, label, size, "bold", INK, "middle")), w


def keys_combo(x, y, labels, pressed=True, size=16):
    """Key + Key + Key, returns (svg, total width)."""
    out, cx = "", x
    for i, lab in enumerate(labels):
        if i:
            out += text(cx + 12, y + 28, "+", 22, "bold", INK, "middle")
            cx += 24
        k, w = key(cx, y, lab, pressed=pressed, size=size)
        out += k
        cx += w
    return out, cx - x


def screen(w, h, title, body="", buttons=None, highlight=(), title_right=""):
    """A Tracker screen: title bar, content area, eight button labels along the bottom."""
    out = rect(0, 0, w, h, PANEL, INK, 3, 10)
    out += rect(0, 0, w, 44, "#e2e2e2", INK, 3, 10)
    out += f'<rect x="1.5" y="30" width="{w-3}" height="14" fill="#e2e2e2"/>'
    out += line(0, 44, w, 44, INK, 2)
    out += text(18, 30, title, 21, "bold")
    if title_right:
        out += text(w - 18, 30, title_right, 19, "bold", ACCENT, "end")
    out += body
    if buttons:
        bw = (w - 18) / 8
        by = h - 74
        for i, b in enumerate(buttons):
            l1, l2 = (b if isinstance(b, tuple) else (b, ""))
            x = 9 + i * bw
            hi = i in highlight
            out += rect(x + 3, by, bw - 6, 62, ACCENT_BG if hi else "#ffffff", ACCENT if hi else RULE,
                        3 if hi else 1.5, 6)
            if l2:
                out += text(x + bw / 2, by + 26, l1, 16, "bold", INK, "middle")
                out += text(x + bw / 2, by + 47, l2, 16, "bold", INK, "middle")
            else:
                out += text(x + bw / 2, by + 37, l1, 16, "bold", INK, "middle")
        for i in range(8):
            out += text(9 + i * bw + bw / 2, h + 22, f"F{i+1}", 14, "bold", MUTED, "middle")
    return out


def popup(cx, cy, l1, l2="", w=420):
    h = 92 if l2 else 64
    out = rect(cx - w / 2, cy - h / 2, w, h, "#ffffff", INK, 3, 10)
    out += text(cx, cy - (8 if l2 else -8), l1, 20, "bold", INK, "middle")
    if l2:
        out += text(cx, cy + 24, l2, 17, "normal", INK, "middle")
    return out


def folder_tree(x, y, rows, size=17, step=30):
    """rows: list of (depth, name, note, kind) with kind 'dir' | 'file' | 'new'."""
    out = ""
    for i, (d, name, note, kind) in enumerate(rows):
        yy = y + i * step
        xx = x + d * 28
        if d:
            out += line(xx - 16, yy - step + 12, xx - 16, yy - 6, RULE, 1.5)
            out += line(xx - 16, yy - 6, xx - 4, yy - 6, RULE, 1.5)
        icon = "📁" if kind == "dir" else "📄"
        col = ACCENT if kind == "new" else INK
        out += rect(xx, yy - 18, 16, 14, "#ffe7a3" if kind == "dir" else "#ffffff", INK, 1.5, 2)
        out += text(xx + 24, yy - 5, name, size, "bold", col)
        if note:
            out += text(x + 400, yy - 5, note, size - 2, "normal", MUTED)
    return out
