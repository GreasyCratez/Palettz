#!/usr/bin/env python3
"""Palettz skin. Brushed grey workstation, backlit amber LCDs, moulded black slider caps.

    python tools/make_skin.py build/params.json skins --preview docs/skin-preview

Every workstation page is four groups of four sliders; a group is one Q-Link row, left to right.
PALETTE is the program-mode page. BENT is the shared circuit board (GC-81), in columns.
Choice lists are stacked switch caps. On OSC each tone has a wave window: a 108-frame film strip
(name in dot-matrix letters, family, and the shape of the built-in wave from build/waves.json,
which tools/dump_waves.cpp writes). The drawn hardware is in tools/pal_art.py.
"""
import json
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
SDK = os.path.abspath(os.environ.get("MPC_SDK") or os.path.join(PROJ, "..", ".."))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(SDK, "tools"))

import bent_spec  # noqa: E402  registers the graphite mask and the four faders
import bent_board  # noqa: E402
import gc_mark  # noqa: E402
import pal_art as art  # noqa: E402
from gen_ui import (Obj, obj, dump_json, entry, component_definition, action,  # noqa: E402
                    knob_filmstrip_data, button_data, knob_overlay_data, overlay_component)

W, H = 1280, 628
SLIDER_W, SLIDER_H = 44, 320      # the slider's touch area; the cap travels inside it
THUMB_W, THUMB_H = 40, 46          # the cap image: a 40 px cap and its shadow
CAP_BODY = 40
SLOT_Y, SLOT_H = 144, 410          # one slot: caption, slider, LCD
SLIDER_TOP = 36
LCD_TOP, LCD_H = 372, 28           # the LCD sits under the slider, no wider than its slot
BUTTON = 66
WIN_Y, WIN_H = 146, 60             # a tone's wave window (OSC page), above its four sliders
WIN_EXTRA = 68                     # how far the window pushes that page's slots down
WINDOW_PAGES = ("OSC",)
N_WAVES = 108

CHASSIS = (76, 75, 75)
BONE = (230, 230, 226)
MUTED = (178, 179, 180)
PHOS = (240, 164, 55)
RED = (242, 65, 36)
LCD = (221, 137, 24)

GROUP_X = [34, 340, 646, 952]
GROUP_W = 292
LCD_INK = (44, 32, 14)

FONTS = os.path.join(HERE, "fonts")
FONT_NAME = "Titillium Web"

# Display names, in parameter order. The build fails if params.json disagrees.
EXPECTED = ["Level", "Key", "Octave", "Porta", "Porta On", "Bend Up", "Bend Dn", "Tune"]
for _pre in "ABCD":
    EXPECTED += ["%s %s" % (_pre, n) for n in (
        "On", "Wave", "Coarse", "Fine", "Gain", "Chop", "Cut", "Reso", "Mode", "F.Env",
        "F.Atk", "F.Dec", "F.Sus", "F.Rel", "Atk", "Dec", "Sus", "Rel", "Pan", "LFO", "Vib", "Level")]
EXPECTED += ["Cho Rate", "Cho Depth", "Cho Feed", "Cho Level", "Dly Time", "Dly Feed", "Dly Tone", "Dly Level",
             "Rev Type", "Rev Time", "Rev Damp", "Rev Level", "EQ Low", "EQ Mid", "EQ High", "Width",
             "Clock", "Bits", "Addr", "Leak", "Xmod", "Starve", "DAC", "Bend"]

BIPOLAR = set()
for _pre in "ABCD":
    BIPOLAR.update("%s %s" % (_pre, n) for n in ("Coarse", "Fine", "F.Env", "Pan", "Vib"))
BIPOLAR.update(["Octave", "Tune", "EQ Low", "EQ Mid", "EQ High"])

def tone(letter, names):
    return ["%s %s" % (letter, n) for n in names]


def by_tone(names):
    """Four groups of four sliders: tone A, B, C, D, each with the same four parameters."""
    return [tone(l, names) for l in "ABCD"]


def by_param(names):
    """Four groups of four sliders: one parameter (Level, Cutoff...) across tones A-D."""
    return [["%s %s" % (l, n) for l in "ABCD"] for n in names]


TONE_HEAD = ["TONE A", "TONE B", "TONE C", "TONE D"]

# One page per section of the original front panel. Every page is four groups of four,
# left to right. Each group is one Q-Link row: its four sliders are Q-Links 13-16 (top row),
# then 9-12, 5-8 and 1-4 for the next groups.
# (page, function key, sub page, LCD text, group headings, groups, per-slot width weights)
PAGES = [
    ("PALETTE", 0, 0, "FOUR-TONE PALETTE", ["LEVEL", "CUTOFF", "RESONANCE", "ATTACK"],
     by_param(["Level", "Cut", "Reso", "Atk"])),
    ("OSC", 1, 0, "OSC  /  PITCH", TONE_HEAD, by_tone(["Wave", "Coarse", "Fine", "Chop"])),
    ("FILTER", 2, 0, "FILTER", TONE_HEAD, by_tone(["Cut", "Reso", "F.Env", "Mode"])),
    ("FILTER ENV", 2, 1, "FILTER ENV", TONE_HEAD, by_tone(["F.Atk", "F.Dec", "F.Sus", "F.Rel"])),
    ("AMP", 3, 0, "AMP  /  LFO", TONE_HEAD, by_tone(["Level", "Pan", "LFO", "Vib"])),
    ("AMP ENV", 3, 1, "AMP ENV", TONE_HEAD, by_tone(["Atk", "Dec", "Sus", "Rel"])),
    ("FX", 4, 0, "COMMON EFFECTS", ["CHORUS", "DELAY", "REVERB", "EQ"], [
        ["Cho Rate", "Cho Depth", "Cho Feed", "Cho Level"],
        ["Dly Time", "Dly Feed", "Dly Tone", "Dly Level"],
        ["Rev Time", "Rev Damp", "Rev Level", "Rev Type"],
        ["EQ Low", "EQ Mid", "EQ High", "Width"],
    ]),
    ("SETUP", 4, 1, "KEY  BEND  GAIN", ["KEY", "BEND", "WAVE GAIN", "SENDS"], [
        ["Octave", "Porta", "Key", "Porta On"],
        ["Bend Up", "Bend Dn", "Tune", "Level"],
        ["A Gain", "B Gain", "C Gain", "D Gain"],
        ["Cho Level", "Dly Level", "Rev Level", "Width"],
    ]),
]
# The four tone switches are live buttons in the header of every page, so no page repeats them.
HEADER_PARAMS = ["A On", "B On", "C On", "D On"]


def font(name, size):
    return ImageFont.truetype(os.path.join(FONTS, name), size)


def argb(rgb, a=255):
    return "%02x%02x%02x%02x" % (a, rgb[0], rgb[1], rgb[2])


def tracked(d, xy, text, fnt, fill, track=1.6, anchor="mm"):
    if anchor != "mm":
        d.text(xy, text, font=fnt, fill=fill, anchor=anchor)
        return
    widths = [d.textlength(ch, font=fnt) for ch in text]
    total = sum(widths) + track * max(0, len(text) - 1)
    x = xy[0] - total / 2.0
    for ch, wch in zip(text, widths):
        d.text((x, xy[1]), ch, font=fnt, fill=fill, anchor="lm")
        x += wch + track


def screw(im, x, y):
    art.screw(im, x, y, 6)


def version_text():
    return json.load(open(os.path.join(PROJ, "plugin.json"), encoding="utf-8"))["version"]


_GLASS = {}


def small_lcd(w, h):
    if (w, h) not in _GLASS:
        _GLASS[(w, h)] = art.lcd_finish(art.lcd_glass(w, h, seed=w * 7 + h), w, h)
    return _GLASS[(w, h)]


def chassis(lcd_line, page_no):
    """Original panel artwork: brushed grey metal, moulded end cheeks, an amber LCD and a red page number."""
    im = art.brushed(W, H, (93, 92, 91), (64, 63, 64), seed=11).convert("RGBA")
    d = ImageDraw.Draw(im, "RGBA")
    for x0, x1 in ((0, 17), (1263, 1279)):           # end cheeks: dark moulded plastic
        for x in range(x0, x1 + 1):
            t = (x - x0) / float(x1 - x0)
            v = int(24 + 14 * math.sin(t * math.pi))
            d.line((x, 0, x, H), fill=(v, v, v + 3, 255))
    d.line((18, 0, 18, H), fill=(0, 0, 0, 120))
    d.line((1262, 0, 1262, H), fill=(0, 0, 0, 120))
    d.line((19, 1, 1261, 1), fill=(168, 167, 165, 255))             # the top edge catches the light
    d.line((19, 2, 1261, 2), fill=(120, 119, 118, 140))
    d.line((19, 102, 1261, 102), fill=(22, 22, 24, 255), width=2)   # the fold between header and panel
    d.line((19, 104, 1261, 104), fill=(140, 139, 137, 200))
    d.text((36, 19), "PALETTZ", font=font("ArchivoBlack-Regular.ttf", 34), fill=BONE)
    d.line((37, 65, 286, 65), fill=BONE, width=2)
    d.line((37, 70, 286, 70), fill=(176, 176, 174))
    d.text((37, 81), "PROGRAMMABLE  FOUR-TONE  SYNTHESIZER",
           font=font("BarlowSemiCondensed-Medium.ttf", 12), fill=BONE)
    # red LED page number behind smoked glass, like a patch number
    art.bezel(im, (314, 18, 376, 87))
    d = ImageDraw.Draw(im, "RGBA")
    d.rectangle((319, 23, 371, 82), fill=(24, 7, 7, 255))
    d.line((319, 23, 371, 23), fill=(0, 0, 0, 255), width=2)
    seg = art.seven_seg("%02d" % page_no, 40)
    im.alpha_composite(seg, (345 - seg.width // 2, 33))
    # the main LCD: page title in large dots, two short notes below
    art.bezel(im, (386, 18, 816, 87))
    gw, gh = 418, 57
    glass = art.lcd_glass(gw, gh, seed=5)
    art.dot_text(glass, 12, 5, " ".join(lcd_line.split()), 3)
    art.dot_text(glass, 12, 35, "4 TONES  108 WAVES", 2, ink=(66, 42, 12))
    note = "Q-LINK L>R"
    art.dot_text(glass, gw - 12 - art.dot_width(note, 2), 35, note, 2, ink=(66, 42, 12))
    im.alpha_composite(art.lcd_finish(glass, gw, gh), (392, 24))
    d = ImageDraw.Draw(im, "RGBA")
    d.text((944, 19), "TONE SWITCH", font=font("BarlowSemiCondensed-SemiBold.ttf", 13), fill=BONE, anchor="mm")
    gc_mark.stamp(im, 1100, 26, 130, BONE + (255,))
    d.line((26, 604, 1253, 604), fill=(22, 22, 24, 255))
    d.line((26, 605, 1253, 605), fill=(140, 139, 137, 170))
    d.text((36, 617), "PALETTZ  /  " + version_text(), font=font("BarlowSemiCondensed-Medium.ttf", 12), fill=MUTED, anchor="lm")
    d.text((1242, 617), "FOUR BANKS OF FOUR SLIDERS  /  TOUCH A SLIDER TO SELECT ITS BANK",
           font=font("BarlowSemiCondensed-Medium.ttf", 12), fill=MUTED, anchor="rm")
    for sx, sy in ((9, 16), (1271, 16), (9, 611), (1271, 611)):
        screw(im, sx, sy)
    return im


def thumb_image():
    """Moulded black cap with ribs and a white index line, like the panel's slider caps."""
    return art.cap(THUMB_W, THUMB_H, CAP_BODY)


def draw_track(im, cx, top, bottom, bipolar):
    """Recessed well with printed scale marks on both sides. top / bottom: where the index line stops."""
    d = ImageDraw.Draw(im, "RGBA")
    for j in range(11):
        yy = top + (bottom - top) * j / 10.0
        mid = bipolar and j == 5
        tick = 9 if (j in (0, 5, 10)) else 5
        col = PHOS if mid else (196, 196, 194)
        d.line((cx - 24, yy, cx - 24 + tick, yy), fill=col, width=2 if mid else 1)
        d.line((cx + 24 - tick, yy, cx + 24, yy), fill=col, width=2 if mid else 1)
    art.well(im, cx, top - CAP_BODY // 2 - 3, bottom + CAP_BODY // 2 + 3)


def draw_lcd(im, x, y, w, h):
    """The small amber screen under each slider. The live value is a label drawn over it."""
    art.bezel(im, (x - 3, y - 3, x + w + 2, y + h + 2), radius=2)
    im.alpha_composite(small_lcd(w, h), (x, y))


def lamp(on, w=BUTTON, h=42, text="ON"):
    return art.key_cap(on, w, h, text, lambda size: font("BarlowSemiCondensed-SemiBold.ttf", size))


def segment(text, on, w, h):
    return lamp(on, w, h, text)


def load_params(path):
    data = json.load(open(path, encoding="utf-8"))
    table = {}
    order = []
    for p in data["params"]:
        table[p["name"]] = p
        order.append(p["name"])
    if order != EXPECTED:
        missing = [n for n in EXPECTED if n not in order]
        extra = [n for n in order if n not in EXPECTED]
        sys.exit("make_skin: parameter names disagree with the plugin\n missing %s\n extra %s" % (missing, extra))
    return table


SHORT = {"Cut": "CUTOFF FREQ", "Reso": "RESONANCE", "F.Env": "ENV DEPTH", "F.Atk": "ATTACK",
         "F.Dec": "DECAY", "F.Sus": "SUSTAIN", "F.Rel": "RELEASE", "Atk": "ATTACK", "Dec": "DECAY",
         "Sus": "SUSTAIN", "Rel": "RELEASE", "Wave": "WAVEFORM", "Coarse": "PITCH COARSE",
         "Fine": "PITCH FINE", "Vib": "VIBRATO", "LFO": "LFO RATE", "On": "TONE SWITCH",
         "Mode": "FILTER MODE", "Gain": "WAVE GAIN", "Cho Rate": "RATE", "Cho Depth": "DEPTH",
         "Cho Feed": "FEEDBACK", "Cho Level": "LEVEL", "Dly Time": "TIME", "Dly Feed": "FEEDBACK",
         "Dly Tone": "TONE", "Dly Level": "LEVEL", "Rev Type": "TYPE", "Rev Time": "TIME",
         "Rev Damp": "DAMPING", "Rev Level": "LEVEL", "Bend Dn": "BEND DOWN", "Bend Up": "BEND UP",
         "Porta On": "PORTA SW", "Porta": "PORTA TIME", "Level": "MASTER", "Key": "KEY MODE"}


def is_tone_param(name):
    return len(name) > 2 and name[0] in "ABCD" and name[1] == " "


def short_label(name):
    n = name[2:] if is_tone_param(name) else name
    return SHORT.get(n, n.upper())


def slot_weights(group):
    return [1.7 if n.endswith(" Wave") else 1.0 for n in group]


def layout(groups, table, extra=0):
    """Four groups of four, left to right. A slot is a slider and its LCD, or a stack of buttons.
    extra: pixels taken off the top of every slot (the OSC page's wave windows)."""
    widgets = []
    slider_h = SLIDER_H - extra
    for g, names in enumerate(groups):
        weights = slot_weights(names)
        unit = GROUP_W / float(sum(weights))
        x = float(GROUP_X[g])
        for i, name in enumerate(names):
            w = int(round(unit * weights[i]))
            kind = table[name]["kind"]
            wd = dict(param=name, x=int(round(x)), y=SLOT_Y + extra, h=SLOT_H - extra, w=w, group=g, index=i,
                      bipolar=name in BIPOLAR, slider_h=slider_h, lcd_top=LCD_TOP - extra,
                      kind={"bool": "lamp", "choice": "seg"}.get(kind, "fader"))
            if wd["kind"] == "seg":
                opts = table[name]["choices"]
                gap = 8
                bh = min(76, (slider_h - gap * (len(opts) - 1)) // len(opts))
                wd["buttons"] = [dict(i=k, text=t, x=wd["x"] + 3, y=wd["y"] + SLIDER_TOP + k * (bh + gap), w=w - 6, h=bh)
                                 for k, t in enumerate(opts)]
            elif wd["kind"] == "lamp":
                wd["buttons"] = [dict(i=0, text="ON", x=wd["x"] + 3, y=wd["y"] + SLIDER_TOP, w=w - 6, h=76)]
            widgets.append(wd)
            x += unit * weights[i]
    return widgets


def label_lines(text, width):
    """Fit a caption into a slot: one line if it fits, else split at the space."""
    for size in (14, 13, 12, 11):
        f = font("BarlowSemiCondensed-SemiBold.ttf", size)
        if f.getlength(text) <= width:
            return [text], f
        if " " in text:
            a, b = text.split(" ", 1)
            if max(f.getlength(a), f.getlength(b)) <= width:
                return [a, b], f
    return text.split(" ", 1), font("BarlowSemiCondensed-SemiBold.ttf", 10)


def window_box(g):
    """A tone's wave window on the OSC page: (x, y, w, h) of the glass."""
    return GROUP_X[g] + 5, WIN_Y + 4, GROUP_W - 10, WIN_H - 8


def draw_page(name, lcd_line, page_no, headers, groups, table):
    windows = name in WINDOW_PAGES
    im = chassis(lcd_line, page_no)
    d = ImageDraw.Draw(im, "RGBA")
    widgets = layout(groups, table, WIN_EXTRA if windows else 0)
    for g, title in enumerate(headers):
        x = GROUP_X[g]
        d.rectangle((x, 113, x + GROUP_W, 137), fill=(15, 15, 17, 255))       # black anodised title strip
        d.line((x, 113, x + GROUP_W, 113), fill=(60, 60, 63, 255))
        d.line((x, 138, x + GROUP_W, 138), fill=(150, 149, 146, 110))
        d.text((x + 11, 125), title, font=font("BarlowSemiCondensed-SemiBold.ttf", 18), fill=PHOS, anchor="lm")
        d.text((x + GROUP_W - 10, 125), "%02d" % (g + 1), font=font("BarlowSemiCondensed-SemiBold.ttf", 15), fill=MUTED, anchor="rm")
        if "ENV" in name:
            art.adsr(d, x + GROUP_W - 96, 118, 54, 13, PHOS)
        if g < 3:
            sx = x + GROUP_W + 7
            d.line((sx - 1, 113, sx - 1, 592), fill=(20, 20, 22, 230))       # an engraved groove
            d.line((sx, 113, sx, 592), fill=(150, 149, 146, 150))
        first = 13 - 4 * g
        d.text((x + GROUP_W / 2.0, 579), "Q-LINK   %d   %d   %d   %d" % (first, first + 1, first + 2, first + 3),
               font=font("BarlowSemiCondensed-Medium.ttf", 12), fill=MUTED, anchor="mm")
        if windows:
            wx, wy, ww, wh = window_box(g)
            art.bezel(im, (wx - 5, wy - 4, wx + ww + 4, wy + wh + 3))
            im.alpha_composite(small_lcd(ww, wh), (wx, wy))
            d = ImageDraw.Draw(im, "RGBA")
    for wd in widgets:
        x, y, w = wd["x"], wd["y"], wd["w"]
        names = groups[wd["group"]]
        same = len(set(n[2:] for n in names if is_tone_param(n))) == 1 and all(is_tone_param(n) for n in names)
        label = "TONE " + wd["param"][0] if same else short_label(wd["param"])
        if headers[wd["group"]] == "SENDS":
            label = {"Cho Level": "CHORUS", "Dly Level": "DELAY", "Rev Level": "REVERB"}.get(wd["param"], label)
        lines, f = label_lines(label, w - 4)
        ly = y + 10 if len(lines) == 2 else y + 18
        d = ImageDraw.Draw(im, "RGBA")
        for k, t in enumerate(lines):
            d.text((x + w / 2.0, ly + k * 15), t, font=f, fill=BONE, anchor="mm")
        if wd["kind"] == "fader":
            cx = x + w // 2
            top = y + SLIDER_TOP + CAP_BODY // 2
            draw_track(im, cx, top, top + wd["slider_h"] - THUMB_H, wd["bipolar"])
        draw_lcd(im, x + 3, y + wd["lcd_top"], w - 6, LCD_H)
    return im, widgets


def widget_box(wd):
    return wd["x"], wd["y"], wd["w"], wd["h"]


def group_rects():
    return ["%d %d %d %d" % (x - 5, SLOT_Y - 4, GROUP_W + 10, SLOT_H + 8) for x in GROUP_X]


def assert_inside(name, widgets, rects):
    parsed = []
    for rect in rects:
        x, y, w, h = [int(v) for v in rect.split()]
        if x < 2 or y < 2 or x + w > 1278 or y + h > 626:
            raise SystemExit("%s: Q-Link frame %s leaves the screen" % (name, rect))
        parsed.append((x, y, x + w, y + h))
    for wd in widgets:
        x, y, w, h = widget_box(wd)
        hit = [r for r in parsed if x >= r[0] - 1 and y >= r[1] - 1 and x + w <= r[2] + 1 and y + h <= r[3] + 1]
        if len(hit) != 1:
            raise SystemExit("%s: %s is in %d Q-Link frames" % (name, wd["param"], len(hit)))


def lcd_label():
    return Obj([("version", 1), ("textStyle", obj(("version", 1),
        ("font", obj(("version", 1), ("name", FONT_NAME), ("style", "SemiBold"), ("height", 15.0))),
        ("colour", argb(LCD_INK)), ("justification", "horizontallyCentred verticallyCentred"), ("case", "Original"))),
        ("type", "Value"), ("handleName", "Data")])


def focus_child(w, h):
    return entry("focus", "Focus", obj(("version", 1), ("backgroundColour", "18ffffff"), ("outlineColour", argb(PHOS)),
                                       ("backgroundInset", 2.0), ("outlineThickness", 1.0)),
                 "0 0 %d %d" % (w, h), "No", "Show", "WhenFocussed")


def slider_actions(bipolar):
    overlay = "bipolar overlay" if bipolar else "knob overlay"
    return [action("Mouse Down", "Q-Link", "Data", ""),
            action("Double Click", "Show Overlay", "Data", overlay),
            action("Enter Pressed", "Show Overlay", "Data", overlay)]


def slider_data():
    return obj(("version", 4), ("sliderType", "TrackAndThumb"), ("direction", "Vertical"),
               ("thumbImage", "thumb.png"), ("thumbTrackVisible", False), ("revealedImage", ""),
               ("revealType", "Normal"), ("handleName", "Data"))


def seg_name(p, i):
    return "seg_%s_%d" % (p.replace(" ", "_").replace(".", "").lower(), i)


def build_children(widgets, H, assets, windows=False):
    defs, children = {}, []
    for wd in widgets:
        p, w = wd["param"], wd["w"]
        # a slot on a page with wave windows is shorter, so it gets its own definition
        key = "control_" + p.replace(" ", "_").replace(".", "") + ("_w" if wd["h"] != SLOT_H else "")
        kids = [focus_child(w, wd["h"])]
        if wd["kind"] == "fader":
            kids.append(entry("control", "Slider", slider_data(),
                              "%d %d %d %d" % ((w - SLIDER_W) // 2, SLIDER_TOP, SLIDER_W, wd["slider_h"]), "No", "Show", "Always"))
            actions = slider_actions(wd["bipolar"])
        else:
            n = len(wd["buttons"])
            for b in wd["buttons"]:
                img = seg_name(p, b["i"])
                for on in (True, False):
                    assets[img + ("_on.png" if on else "_off.png")] = segment(b["text"], on, b["w"], b["h"])
                kids.append(entry("opt %d" % b["i"], "Button", button_data(img + "_on.png", img + "_off.png", 1 if wd["kind"] == "lamp" else b["i"], 1 if wd["kind"] == "lamp" else n),
                                  "%d %d %d %d" % (b["x"] - wd["x"], b["y"] - wd["y"], b["w"], b["h"]), "No", "Show", "Always"))
            actions = [action("Mouse Down", "Q-Link", "Data", "")]
        kids.append(entry("value", "Label", lcd_label(), "%d %d %d %d" % (3, wd["lcd_top"], w - 6, LCD_H), "No", "Show", "Always"))
        defs[key] = component_definition(actions, kids, "00000000")
        children.append(entry(p, key, obj(("version", 1), ("handleName", "Data")),
                              "%d %d %d %d" % widget_box(wd), "Yes", "Hide", "Always", remap=[("Data", H(p))]))
    if windows:
        # One film strip, 108 frames, bound to each tone's Wave. Drag it up or down to step through the waves.
        for g, letter in enumerate("ABCD"):
            children.append(entry("wave " + letter, "Knob", knob_filmstrip_data("wave_lcd.png", N_WAVES, "Vertical"),
                                  "%d %d %d %d" % window_box(g), "No", "Show", "Always",
                                  remap=[("Data", H(letter + " Wave"))]))
    # Real, parameter-bound tone switches, repeated in a stable position on every page.
    for i, letter in enumerate("ABCD"):
        for on in (True, False):
            assets["tone_%s_%s.png" % (letter, "on" if on else "off")] = lamp(on, 48, 44, letter)
        children.append(entry("tone " + letter, "Button", button_data("tone_%s_on.png" % letter, "tone_%s_off.png" % letter, 1, 1),
                              "%d 33 48 44" % (836 + i * 56), "No", "Show", "Always", remap=[("Data", H(letter + " On"))]))
    return defs, children


def qmap(groups, index):
    """Group g is Q-Link row g from the top: sliders left to right are 13-16, then 9-12, 5-8, 1-4."""
    m = {}
    for g, params in enumerate(groups):
        for i, p in enumerate(params):
            if p:
                m[13 - 4 * g + i] = index[p]
    return Obj(("Q-Link %d" % q, m.get(q, -1)) for q in range(1, 17))


def bent_qmap(columns, index):
    m = {}
    for c, params in enumerate(columns):
        for r, p in enumerate(params):
            if p:
                m[13 + c - 4 * r] = index[p]
    return Obj(("Q-Link %d" % q, m.get(q, -1)) for q in range(1, 17))


def paint(bg, widgets, assets, table, windows=False):
    page = bg.convert("RGBA")
    if windows:
        for g, letter in enumerate("ABCD"):
            wx, wy, ww, wh = window_box(g)
            fr = int(round(float(table[letter + " Wave"]["default"]) * (N_WAVES - 1)))
            page.alpha_composite(assets["wave_lcd.png"].crop((0, fr * wh, ww, fr * wh + wh)).convert("RGBA"), (wx, wy))
    d = ImageDraw.Draw(page)
    fval = font("BarlowSemiCondensed-SemiBold.ttf", 15)
    for wd in widgets:
        info = table[wd["param"]]
        norm = float(info.get("default", 0))
        x, y, w = wd["x"], wd["y"], wd["w"]
        if wd["kind"] == "fader":
            ty = int(round(y + SLIDER_TOP + (1 - norm) * (wd["slider_h"] - THUMB_H)))
            page.alpha_composite(assets["thumb.png"], (x + (w - THUMB_W) // 2, ty))
        elif wd["kind"] == "lamp":
            b = wd["buttons"][0]
            page.alpha_composite(assets["%s_%s.png" % (seg_name(wd["param"], 0), "on" if norm >= .5 else "off")], (b["x"], b["y"]))
        else:
            which = int(round(norm * max(1, len(wd["buttons"]) - 1)))
            for b in wd["buttons"]:
                page.alpha_composite(assets["%s_%s.png" % (seg_name(wd["param"], b["i"]), "on" if b["i"] == which else "off")], (b["x"], b["y"]))
        d.text((x + w / 2.0, y + wd["lcd_top"] + LCD_H / 2.0 + 1), info.get("display", ""), font=fval, fill=LCD_INK, anchor="mm")
    for i, letter in enumerate("ABCD"):
        on = table[letter + " On"]["default"] >= .5
        page.alpha_composite(assets["tone_%s_%s.png" % (letter, "on" if on else "off")], (836 + i * 56, 33))
    return page.convert("RGB")


def main():
    if len(sys.argv) < 3:
        sys.exit("usage: make_skin.py params.json skins_dir --preview dir")
    table = load_params(sys.argv[1])
    out = sys.argv[2]
    preview = None
    if "--preview" in sys.argv:
        preview = sys.argv[sys.argv.index("--preview") + 1]
    os.makedirs(out, exist_ok=True)
    index = {name: p["index"] for name, p in table.items()}

    def H(name):
        return "Parameter %d" % index[name]

    assets = {"thumb.png": thumb_image()}

    # the wave windows: one frame per wave, from the shapes tools/dump_waves.cpp wrote
    waves_path = os.path.join(os.path.dirname(os.path.abspath(sys.argv[1])), "waves.json")
    if not os.path.isfile(waves_path):
        sys.exit("make_skin: no %s (tools/build_all.py writes it with tools/dump_waves.cpp)" % waves_path)
    waves = json.load(open(waves_path, encoding="utf-8"))["waves"]
    if len(waves) != N_WAVES:
        sys.exit("make_skin: waves.json has %d waves, not %d" % (len(waves), N_WAVES))
    _, _, ww, wh = window_box(0)
    glass = art.lcd_glass(ww, wh, seed=ww * 7 + wh)
    strip = Image.new("RGB", (ww, wh * N_WAVES))
    fval = font("BarlowSemiCondensed-SemiBold.ttf", 15)
    for i, wave in enumerate(waves):
        if art.dot_width(wave["name"], 3) > ww - 16 - art.SCOPE_COLS * 2 - 6:
            sys.exit("make_skin: wave name %r is too long for the window" % wave["name"])
        if fval.getlength(wave["name"]) > 96:
            sys.exit("make_skin: wave name %r is too long for the slider's LCD" % wave["name"])
        strip.paste(art.wave_frame(i, wave, ww, wh, glass).convert("RGB"), (0, i * wh))
    assets["wave_lcd.png"] = strip

    # every parameter except the eight bends must appear on a workstation page (the tone
    # switches are in the header of every page)
    seen = set(HEADER_PARAMS)
    local = {}
    tabs = []
    maps = []
    drawn = []
    for page_no, (name, fn, sub, lcd, headers, groups) in enumerate(PAGES, 1):
        for g in groups:
            seen.update(g)
        bg, widgets = draw_page(name, lcd, page_no, headers, groups, table)
        defs, children = build_children(widgets, H, assets, name in WINDOW_PAGES)
        rects = group_rects()
        assert_inside(name, widgets, rects)
        bg_name = "bg_%s.png" % name.lower().replace(" ", "_")
        bg.convert("RGB").save(os.path.join(out, bg_name))
        local.update(defs)
        tabs.append(obj(("version", 1), ("tabName", name), ("fnKeyIndex", fn), ("fnKeySubIndex", sub),
                        ("componentDefinition", component_definition([], children, argb(CHASSIS), bg_image=bg_name)),
                        ("qlinkBoundsData", rects)))
        maps.append(obj(("Tab", fn + 1), ("SubTab", sub + 1), ("Bank Direction", "RowTopDown"),
                        ("Q-Links", qmap(groups, index))))
        drawn.append((name, bg, widgets, rects))

    bent_names = [p for col in bent_spec.qlink_columns(bent_spec.SPEC) for p in col]
    seen.update(bent_names)
    missing = [n for n in EXPECTED if n not in seen]
    if missing:
        sys.exit("make_skin: these parameters are on no page: %s" % missing)

    bent_bg = bent_board.render_page(bent_spec.SPEC)
    bent_assets = bent_board.make_assets(bent_spec.SPEC)
    bdefs, bchildren, brects = bent_board.tui_page(bent_spec.SPEC, H)
    bent_bg.save(os.path.join(out, "bg_bent.png"))
    assets.update(bent_assets)
    local.update(bdefs)
    tabs.append(obj(("version", 1), ("tabName", "BENT"), ("fnKeyIndex", 5), ("fnKeySubIndex", 0),
                    ("componentDefinition", component_definition([], bchildren, argb(CHASSIS), bg_image="bg_bent.png")),
                    ("qlinkBoundsData", brects)))
    maps.append(obj(("Tab", 6), ("SubTab", 1), ("Bank Direction", "Column"),
                    ("Q-Links", bent_qmap(bent_spec.qlink_columns(bent_spec.SPEC), index))))

    local["knob overlay"] = overlay_component("KnobOverlay", knob_overlay_data(False), argb(CHASSIS))
    local["bipolar overlay"] = overlay_component("KnobOverlay", knob_overlay_data(True), argb(CHASSIS))

    for fn, im in assets.items():
        im.save(os.path.join(out, fn))

    replacements = []
    for name, p in table.items():
        if p["kind"] in ("bool", "choice") and p.get("choices"):
            replacements.append(obj(("key", H(name)), ("value", list(p["choices"]))))

    page = obj(("version", 1),
               ("componentDefinitions", obj(("version", 2), ("importFiles", []),
                                            ("localComponentDefinitions", [obj(("key", k), ("value", v)) for k, v in local.items()]))),
               ("replacementStrings", replacements),
               ("info", obj(("version", 1), ("type", "CompleteDescription"))),
               ("tabs", tabs))
    with open(os.path.join(out, "TUI.json"), "w", encoding="utf-8", newline="\n") as f:
        f.write(dump_json(obj(("pageData", page))))
        f.write("\n")

    program = qmap(PAGES[0][5], index)
    qlinks = obj(("version", 4), ("info", obj(("version", 1), ("type", "CompleteDescription"))),
                 ("Screen Mode Q-Links", obj(("version", 4), ("map", maps))),
                 ("Program Mode Q-Links", program))
    with open(os.path.join(out, "Q-Links.json"), "w", encoding="utf-8", newline="\n") as f:
        f.write(dump_json(qlinks))
        f.write("\n")

    if preview:
        os.makedirs(preview, exist_ok=True)
        shots = os.path.join(PROJ, "docs", "screenshots")
        os.makedirs(shots, exist_ok=True)
        for name, bg, widgets, rects in drawn:
            clean = paint(bg, widgets, assets, table, name in WINDOW_PAGES)
            clean.save(os.path.join(preview, "Palettz - %s (clean).png" % name))
            framed = clean.copy()
            d = ImageDraw.Draw(framed)
            for rect in rects:
                x, y, w, h = map(int, rect.split())
                d.rectangle((x, y, x + w, y + h), outline=PHOS, width=2)
            framed.save(os.path.join(preview, "Palettz - %s.png" % name))
        paint(drawn[1][1], drawn[1][2], assets, table, True).save(os.path.join(shots, "palettz.png"))
        shot = bent_board.page_with_widgets(bent_bg, bent_spec.SPEC, bent_assets, bent_spec.DEMO)
        shot.convert("RGB").save(os.path.join(preview, "Palettz - BENT (clean).png"))
        d = ImageDraw.Draw(shot)
        for rect in brects:
            x, y, w, h = map(int, rect.split())
            d.rectangle((x, y, x + w, y + h), outline=PHOS, width=2)
        shot.convert("RGB").save(os.path.join(preview, "Palettz - BENT.png"))
    print("skin written to " + out)


if __name__ == "__main__":
    main()
