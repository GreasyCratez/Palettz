"""pal_art.py - the drawn hardware for the Palettz skin: brushed metal, recessed slider wells,
moulded caps, backlit amber LCDs with dot-matrix letters, a red LED page number, switch caps.

Everything is drawn from code. The dot-matrix letters are the common 5x7 character-display
shapes (eight rows with descenders), typed in by hand as column bytes, bit 0 at the top.
"""
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

BONE = (230, 230, 226)
PHOS = (240, 164, 55)
RED = (242, 65, 36)
LCD_INK = (38, 25, 8)

_GLYPHS = {
    " ": "0000000000", "!": "00005F0000", "#": "147F147F14", "%": "2313086462", "&": "3649562050",
    "'": "0008070300", "(": "001C224100", ")": "0041221C00", "*": "2A1C7F1C2A", "+": "08083E0808",
    ",": "0080703000", "-": "0808080808", ".": "0000606000", "/": "2010080402",
    "0": "3E5149453E", "1": "00427F4000", "2": "7249494946", "3": "2141494D33", "4": "1814127F10",
    "5": "2745454539", "6": "3C4A494931", "7": "4121110907", "8": "3649494936", "9": "464949291E",
    ":": "0000140000", "<": "0008142241", "=": "1414141414", ">": "0041221408", "?": "0201590906",
    "A": "7C1211127C", "B": "7F49494936", "C": "3E41414122", "D": "7F4141413E", "E": "7F49494941",
    "F": "7F09090901", "G": "3E41415173", "H": "7F0808087F", "I": "00417F4100", "J": "2040413F01",
    "K": "7F08142241", "L": "7F40404040", "M": "7F021C027F", "N": "7F0408107F", "O": "3E4141413E",
    "P": "7F09090906", "Q": "3E4151215E", "R": "7F09192946", "S": "2649494932", "T": "03017F0103",
    "U": "3F4040403F", "V": "1F2040201F", "W": "3F4038403F", "X": "6314081463", "Y": "0304780403",
    "Z": "6159494D43",
    "a": "2054547840", "b": "7F28444438", "c": "3844444428", "d": "384444287F", "e": "3854545418",
    "f": "00087E0902", "g": "18A4A49C78", "h": "7F08040478", "i": "00447D4000", "j": "2040403D00",
    "k": "7F10284400", "l": "00417F4000", "m": "7C04780478", "n": "7C08040478", "o": "3844444438",
    "p": "FC18242418", "q": "18242418FC", "r": "7C08040408", "s": "4854545424", "t": "04043F4424",
    "u": "3C4040207C", "v": "1C2040201C", "w": "3C4030403C", "x": "4428102844", "y": "4C9090907C",
    "z": "4464544C44",
}
SCOPE_COLS = 32
SS = 2      # the LCD artwork is drawn at twice the size, then reduced


def dot_width(text, pitch):
    return len(text) * 6 * pitch - pitch


def dot_cells(text):
    """Yield (column, row) of every lit dot in a line of text. Six columns per character."""
    for i, ch in enumerate(text):
        g = _GLYPHS.get(ch, _GLYPHS["?"])
        for c in range(5):
            bits = int(g[2 * c:2 * c + 2], 16)
            for r in range(8):
                if bits & (1 << r):
                    yield i * 6 + c, r


def _dot(d, x, y, cell, fill):
    gap = 1
    d.rectangle((x, y, x + cell - gap - 1, y + cell - gap - 1), fill=fill)


def dot_text(im, x, y, text, pitch, ink=LCD_INK, ghost=None):
    """Draw dot-matrix text on an image that is SS times the final size. x, y, pitch in final pixels."""
    d = ImageDraw.Draw(im, "RGBA")
    cell = pitch * SS
    if ghost:
        for i in range(len(text)):
            for c in range(5):
                for r in range(7):
                    _dot(d, (x + (i * 6 + c) * pitch) * SS, (y + r * pitch) * SS, cell, ghost)
    for c, r in dot_cells(text):
        _dot(d, (x + c * pitch) * SS, (y + r * pitch) * SS, cell, ink + (255,))


def lcd_glass(w, h, scale=SS, seed=3):
    """A backlit amber LCD: brighter in the middle, darker at the edges, a faint cell grain and a
    soft reflection across the top of the glass. Returns RGBA, `scale` times w x h."""
    W, H = w * scale, h * scale
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    u = (xx / max(1, W - 1)) * 2 - 1
    v = (yy / max(1, H - 1)) * 2 - 1
    fall = 1.0 - 0.17 * (u * u) ** 1.4 - 0.16 * (v * v)
    fall += 0.05 * np.exp(-((v + 0.2) ** 2) * 3.0)
    rng = np.random.default_rng(seed)
    grain = rng.normal(0, 0.012, (H, W)).astype(np.float32)
    base = np.array([232, 146, 30], np.float32)
    img = base[None, None, :] * (fall + grain)[:, :, None]
    # inner shadow: the glass sits below the bezel, lit from above
    top = np.clip(1.0 - yy / (5.0 * scale), 0, 1) ** 2
    left = np.clip(1.0 - xx / (4.0 * scale), 0, 1) ** 2
    img *= (1.0 - 0.42 * top - 0.22 * left)[:, :, None]
    # reflection: a soft diagonal band
    band = np.exp(-(((xx / W) * 0.9 + (yy / H) * 0.5 - 0.42) ** 2) * 60.0)
    img += (band * 13.0)[:, :, None]
    out = Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB").convert("RGBA")
    return out


def lcd_finish(big, w, h):
    return big.resize((w, h), Image.LANCZOS)


def bezel(im, box, radius=3):
    """A black window frame let into the panel: shadow above, a catch-light on its lower lip."""
    x0, y0, x1, y1 = box
    d = ImageDraw.Draw(im, "RGBA")
    d.rounded_rectangle((x0 - 1, y0 - 1, x1 + 1, y1 + 2), radius=radius + 1, fill=(0, 0, 0, 70))
    d.rounded_rectangle((x0, y0, x1, y1), radius=radius, fill=(17, 17, 19, 255))
    d.line((x0 + radius, y1 + 1, x1 - radius, y1 + 1), fill=(150, 149, 146, 150))
    d.line((x0 + radius, y0, x1 - radius, y0), fill=(4, 4, 5, 255))


def brushed(w, h, top, bottom, seed=7, streak=1.5, fine=1.0):
    """Brushed anodised metal: long horizontal streaks over a top-to-bottom shade."""
    rng = np.random.default_rng(seed)
    coarse = rng.normal(0, 1, (h, w // 40 + 3)).astype(np.float32)
    coarse = np.asarray(Image.fromarray(coarse).resize((w, h), Image.BICUBIC))
    f = rng.normal(0, 1, (h, w + 24)).astype(np.float32)
    c = np.cumsum(f, axis=1)
    f = (c[:, 24:] - c[:, :-24]) / np.sqrt(24.0)
    rows = rng.normal(0, 1, (h, 1)).astype(np.float32)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    t = yy / max(1, h - 1)
    lum = coarse * streak + f * fine + rows * 0.6
    u = xx / max(1, w - 1) * 2 - 1
    lum += 5.0 * np.exp(-(u * u) * 1.6) - 2.5          # the light sits over the middle of the panel
    img = np.zeros((h, w, 3), np.float32)
    for k in range(3):
        img[:, :, k] = top[k] + (bottom[k] - top[k]) * t + lum
    return Image.fromarray(np.clip(img, 0, 255).astype(np.uint8), "RGB")


def screw(im, x, y, r=7):
    k = 4
    s = (r * 2 + 6) * k
    t = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(t)
    c = s / 2.0
    d.ellipse((c - (r + 2) * k, c - (r + 1.2) * k, c + (r + 2) * k, c + (r + 2.6) * k), fill=(0, 0, 0, 120))
    for i in range(r * k, 0, -1):
        f = i / float(r * k)
        v = int(118 - 62 * f)
        d.ellipse((c - i, c - i - (1 - f) * k * 0.8, c + i, c + i - (1 - f) * k * 0.8), fill=(v, v, v + 2, 255))
    d.ellipse((c - r * k, c - r * k, c + r * k, c + r * k), outline=(22, 22, 24, 255), width=k // 2)
    for ang in (35, 125):
        a = np.deg2rad(ang)
        dx, dy = np.cos(a) * (r - 2.2) * k, np.sin(a) * (r - 2.2) * k
        d.line((c - dx, c - dy, c + dx, c + dy), fill=(14, 14, 16, 255), width=int(1.7 * k))
        d.line((c - dx + k * 0.6, c - dy + k * 0.6, c + dx + k * 0.6, c + dy + k * 0.6), fill=(150, 150, 152, 70), width=k // 2)
    t = t.resize((s // k, s // k), Image.LANCZOS)
    im.alpha_composite(t, (int(x - s / k / 2), int(y - s / k / 2)))


def well(im, cx, top, bottom, half=9):
    """The slot a slider runs in: a dark well, shaded at the top, with a catch-light on the far edge."""
    d = ImageDraw.Draw(im, "RGBA")
    d.rounded_rectangle((cx - half - 1, top - 1, cx + half + 1, bottom + 2), radius=3, fill=(0, 0, 0, 80))
    d.rounded_rectangle((cx - half, top, cx + half, bottom), radius=2, fill=(13, 13, 15, 255))
    for i in range(6):
        d.line((cx - half + 1, top + 1 + i, cx + half - 1, top + 1 + i), fill=(0, 0, 0, 150 - i * 25))
    d.line((cx - half + 1, top + 2, cx - half + 1, bottom - 2), fill=(0, 0, 0, 140))
    d.line((cx + half, top + 3, cx + half, bottom - 2), fill=(96, 96, 98, 150))
    d.line((cx - half + 2, bottom + 1, cx + half - 2, bottom + 1), fill=(150, 149, 146, 150))
    d.rectangle((cx - 2, top + 5, cx + 2, bottom - 5), fill=(3, 3, 4, 255))
    d.line((cx + 3, top + 6, cx + 3, bottom - 6), fill=(46, 46, 49, 255))


def cap(w, h, body_h):
    """A moulded black slider cap seen from above: lips at both ends, a scooped ribbed middle and a
    white index line. The image is w x h; the cap itself is body_h tall, its shadow fills the rest."""
    k = 4
    W, H = w * k, h * k
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    sh = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    ImageDraw.Draw(sh).rounded_rectangle((4 * k, 3 * k, W - 3 * k, (body_h + 3) * k), radius=2 * k, fill=(0, 0, 0, 190))
    im.alpha_composite(sh.filter(ImageFilter.GaussianBlur(1.6 * k)))
    x0, x1 = 3 * k, W - 3 * k
    bh = body_h * k
    body = np.zeros((bh, x1 - x0, 4), np.float32)
    yy = np.linspace(0, 1, bh)[:, None]
    xx = np.linspace(-1, 1, x1 - x0)[None, :]
    lum = 34 - 12 * np.sin(yy * np.pi) + 0 * xx                    # scooped: darker in the middle
    lum = lum + 26 * np.exp(-((yy - 0.05) ** 2) * 900) + 12 * np.exp(-((yy - 0.95) ** 2) * 900)
    lum = lum * (1.0 - 0.30 * xx ** 6) + 5 * np.exp(-((xx + 0.55) ** 2) * 14)
    body[:, :, 0] = lum
    body[:, :, 1] = lum
    body[:, :, 2] = lum + 3
    body[:, :, 3] = 255
    b = Image.fromarray(np.clip(body, 0, 255).astype(np.uint8), "RGBA")
    mask = Image.new("L", b.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, b.width - 1, b.height - 1), radius=int(1.6 * k), fill=255)
    im.paste(b, (x0, 0), mask)
    d = ImageDraw.Draw(im)
    mid = bh // 2
    for j in range(5, body_h - 4, 3):
        y = j * k
        if abs(y - mid) < 3 * k:
            continue
        d.line((x0 + 2 * k, y, x1 - 2 * k, y), fill=(6, 6, 8, 255), width=k)
        d.line((x0 + 2 * k, y + k, x1 - 2 * k, y + k), fill=(74, 74, 78, 255), width=max(1, k // 2))
    d.rectangle((x0 + 1.5 * k, mid - k, x1 - 1.5 * k, mid + k - 1), fill=(236, 236, 228, 255))
    d.line((x0 + 1.5 * k, mid + k, x1 - 1.5 * k, mid + k), fill=(120, 120, 116, 255), width=max(1, k // 2))
    d.rounded_rectangle((x0, 0, x1 - 1, bh - 1), radius=int(1.6 * k), outline=(2, 2, 3, 255), width=max(1, k // 2))
    d.line((x0 + 2 * k, k // 2 + 1, x1 - 2 * k, k // 2 + 1), fill=(128, 128, 132, 255), width=max(1, k // 2))
    return im.resize((w, h), Image.LANCZOS)


def led(im, cx, cy, r, on, k):
    """A red LED in its hole, with a halo when lit. Coordinates in the image's own (scaled) pixels."""
    d = ImageDraw.Draw(im)
    d.ellipse((cx - r - k, cy - r - k, cx + r + k, cy + r + k), fill=(5, 5, 6, 255))
    if on:
        glow = Image.new("RGBA", im.size, (0, 0, 0, 0))
        ImageDraw.Draw(glow).ellipse((cx - r * 3, cy - r * 3, cx + r * 3, cy + r * 3), fill=RED + (120,))
        im.alpha_composite(glow.filter(ImageFilter.GaussianBlur(r * 1.1)))
        d = ImageDraw.Draw(im)
        d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(255, 70, 40, 255))
        d.ellipse((cx - r * 0.55, cy - r * 0.6, cx + r * 0.45, cy + r * 0.4), fill=(255, 170, 130, 255))
    else:
        d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(70, 22, 18, 255))
        d.ellipse((cx - r * 0.5, cy - r * 0.6, cx, cy - r * 0.1), fill=(120, 52, 44, 255))


def key_cap(on, w, h, text, fnt):
    """A black switch cap in a recess, LED top right, legend below. fnt(size) returns a font."""
    k = 3
    W, H = w * k, h * k
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((0, 0, W - 1, H - 1), radius=4 * k, fill=(8, 8, 10, 255))
    d.line((4 * k, H - 1, W - 4 * k, H - 1), fill=(140, 139, 136, 255), width=1)
    x0, y0, x1, y1 = 2 * k, 2 * k, W - 2 * k - 1, H - 3 * k - 1
    grad = np.zeros((y1 - y0, x1 - x0, 4), np.float32)
    t = np.linspace(0, 1, y1 - y0)[:, None]
    lum = 66 - 34 * t + (8 if on else 0)
    grad[:, :, 0] = lum
    grad[:, :, 1] = lum
    grad[:, :, 2] = lum + 4
    grad[:, :, 3] = 255
    face = Image.fromarray(np.clip(grad, 0, 255).astype(np.uint8), "RGBA")
    mask = Image.new("L", face.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, face.width - 1, face.height - 1), radius=3 * k, fill=255)
    im.paste(face, (x0, y0), mask)
    d.rounded_rectangle((x0, y0, x1, y1), radius=3 * k, outline=(18, 18, 20, 255), width=1)
    d.line((x0 + 3 * k, y0 + k, x1 - 3 * k, y0 + k), fill=(132, 132, 136, 255), width=max(1, k // 2))
    d.line((x0 + 3 * k, y1 - k, x1 - 3 * k, y1 - k), fill=(12, 12, 14, 255), width=k)
    led(im, W - 11 * k, 10 * k, 3 * k, on, k)
    d = ImageDraw.Draw(im)
    d.text((W / 2, y0 + (y1 - y0) * 0.64), text, font=fnt(14 * k), fill=BONE + (255,), anchor="mm")
    return im.resize((w, h), Image.LANCZOS)


_SEG = {"0": "abcdef", "1": "bc", "2": "abged", "3": "abgcd", "4": "fgbc", "5": "afgcd", "6": "afgedc",
        "7": "abc", "8": "abcdefg", "9": "abcdfg", " ": ""}


def seven_seg(text, h):
    """Red seven-segment digits behind smoked glass, slanted a little. Returns RGBA."""
    k = 4
    dw, dh = int(h * 0.56), h
    W, H = (len(text) * (dw + int(h * 0.2)) + int(h * 0.3)) * k, dh * k
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    lit = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    t = max(2, int(h * 0.11)) * k

    def seg_poly(name, ox):
        w, hh = dw * k, dh * k
        m = hh / 2.0
        g = t * 0.22
        horiz = lambda y: [(ox + t * 0.6 + g, y), (ox + t + g, y - t / 2), (ox + w - t - g, y - t / 2),
                           (ox + w - t * 0.6 - g, y), (ox + w - t - g, y + t / 2), (ox + t + g, y + t / 2)]
        vert = lambda x, ya, yb: [(x, ya + g), (x + t / 2, ya + t * 0.4 + g), (x + t / 2, yb - t * 0.4 - g),
                                  (x, yb - g), (x - t / 2, yb - t * 0.4 - g), (x - t / 2, ya + t * 0.4 + g)]
        return {"a": horiz(t / 2), "g": horiz(m), "d": horiz(hh - t / 2),
                "f": vert(ox + t / 2, t / 2, m), "e": vert(ox + t / 2, m, hh - t / 2),
                "b": vert(ox + w - t / 2, t / 2, m), "c": vert(ox + w - t / 2, m, hh - t / 2)}[name]

    d, dl = ImageDraw.Draw(im), ImageDraw.Draw(lit)
    for i, ch in enumerate(text):
        ox = (i * (dw + int(h * 0.2)) + int(h * 0.15)) * k
        for name in "abcdefg":
            p = seg_poly(name, ox)
            d.polygon(p, fill=(58, 14, 10, 255))
            if name in _SEG.get(ch, ""):
                dl.polygon(p, fill=(255, 62, 34, 255))
    im.alpha_composite(lit.filter(ImageFilter.GaussianBlur(1.6 * k)))
    im.alpha_composite(lit)
    im = im.transform(im.size, Image.AFFINE, (1, 0.10, -0.05 * H, 0, 1, 0), Image.BICUBIC)
    return im.resize((W // k, H // k), Image.LANCZOS)


# ----------------------------------------------------------------------------- wave windows
# Families by position in the 108-wave list (our own grouping, for the second line of the window).
_FAMILY = [(0, "SYNTH"), (12, "DIGITAL"), (35, "BASS"), (37, "STRING"), (39, "ORGAN"), (41, "VOX"),
           (45, "MALLET"), (56, "PLUCK"), (61, "BELL"), (67, "ATTACK"), (91, "WIND"), (97, "NOISE"),
           (99, "AIR"), (106, "CHIME")]


def family(i):
    name = _FAMILY[0][1]
    for start, n in _FAMILY:
        if i >= start:
            name = n
    return name


def wave_frame(i, wave, w, h, glass):
    """One frame of a tone's wave window: the name in large dots, number / family / kind below,
    and the shape of the built-in wave on the right (one cycle, or the outline of the sample)."""
    big = glass.copy()
    name = wave["name"]
    kind = "TABLE" if wave["table"] else ("LOOP" if wave["loop"] else "SHOT")
    dot_text(big, 8, 5, name, 3, ghost=None)
    dot_text(big, 8, 33, "%03d %s %s" % (i + 1, family(i), kind), 2, ink=(66, 42, 12))
    # the scope: SCOPE_COLS columns by 21 rows of 2 px dots
    cols, rows, pitch = SCOPE_COLS, 21, 2
    ox, oy = w - 8 - cols * pitch, 5
    d = ImageDraw.Draw(big, "RGBA")
    cell = pitch * SS
    for c in range(cols):
        for r in range(rows):
            if r == rows // 2 or c % 8 == 0 and r % 2 == 0:
                _dot(d, (ox + c * pitch) * SS, (oy + r * pitch) * SS, cell, (150, 88, 14, 150))
    lo, hi = wave["lo"], wave["hi"]
    n = len(lo)

    def row(v):
        return int(round((1.0 - (v * 0.92 + 1.0) / 2.0) * (rows - 1)))

    prev = None
    for c in range(cols):
        a, b = c * n // cols, max(c * n // cols + 1, (c + 1) * n // cols)
        mn, mx = min(lo[a:b]), max(hi[a:b])
        r0, r1 = row(mx), row(mn)
        if wave["table"] and prev is not None:          # join the trace between columns
            if prev < r0:
                r0 = prev + 1
            elif prev > r1:
                r1 = prev - 1
        for r in range(r0, r1 + 1):
            _dot(d, (ox + c * pitch) * SS, (oy + r * pitch) * SS, cell, LCD_INK + (255,))
        prev = (row((mn + mx) / 2.0)) if wave["table"] else None
    return lcd_finish(big, w, h)


def adsr(d, x, y, w, h, col):
    """The little envelope drawing printed in an ENV section's title strip."""
    pts = [(x, y + h), (x + w * 0.18, y), (x + w * 0.38, y + h * 0.45), (x + w * 0.72, y + h * 0.45), (x + w, y + h)]
    d.line(pts, fill=col, width=1)
    for px, py in pts[1:4]:
        d.rectangle((px - 1, py - 1, px + 1, py + 1), fill=col)
