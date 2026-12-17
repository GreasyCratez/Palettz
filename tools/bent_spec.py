"""bent_spec.py - Palettz's BENT page: the palette board after a circuit bender got to it.

Drawn by tools/bent_board.py. This file only says what is on this board.

A four-tone PCM workstation: the wave ROM (U2), the TVF (U3), the DAC (U4) and the 16.934 MHz crystal (Y1).
The bends:
  CLOCK    a finger on the crystal                         -> playback slows, then the output sample-holds
  BITS     data lines lifted on the way out of the ROM     -> the wave is requantised
  ADDR     a loose address line                            -> the read index is XOR'd
  LEAK     a leaky cap on the envelope                     -> the release never quite reaches silence
  XMOD     a bodge from one partial into another's chop    -> extra FXM
  STARVE   a trimpot on the filter's supply                -> the cutoff falls and the resonance rises
  DAC      three jumpers on the word size: 24 / 12 / 8 bit (24 is stock)
  BEND     the toggle that switches all of it in
Graphite solder mask, a stack of four faders in the copper, REV GC-81.

Q-Links in columns: left Clock, Bits, Addr, Leak; right Xmod, Starve, DAC, Bend.
"""

import bent_board as bb

bb.MASKS.setdefault("palette-graphite", dict(
    sub=(18, 20, 23), pour=(38, 42, 46), hi=(78, 85, 90), hi2=(148, 155, 158),
    hatch=(99, 109, 115), panel=(17, 20, 23), line=(215, 219, 215), dim=(178, 183, 180),
    edge=(9, 12, 15), bevel=(61, 68, 74)))

_mascot_mask = bb.mascot_mask


def _fader_mask(kind, x, y, s=1.0):
    """Four faders in a rack: the palette, caps parked at different heights."""
    if kind != "four faders":
        return _mascot_mask(kind, x, y, s)
    from PIL import Image, ImageDraw
    m = Image.new("L", (bb.W * bb.K, bb.H * bb.K), 0)
    d = ImageDraw.Draw(m)

    def T(px, py):
        return (bb.P(x + px * s), bb.P(y + py * s))

    def rr(x0, y0, x1, y1, rad):
        a, b = T(x0, y0)
        c, e = T(x1, y1)
        d.rounded_rectangle([a, b, c, e], radius=max(1, bb.P(rad * s)), fill=255)

    # Four fader silhouettes, kept at the board renderer's supersampled scale.
    caps = (28, 78, 46, 108)
    for i in range(4):
        x0 = 8 + i * 36
        # travel slot punched by drawing the slot, then the cap covers the middle of it
        rr(x0, 8, x0 + 18, 160, 4)
        cy = caps[i]
        rr(x0 - 6, cy, x0 + 24, cy + 26, 4)
    return m, [], []


bb.mascot_mask = _fader_mask

COL_X = (40, 962)
ROW_Y = (44, 186, 328, 470)


def _slot_box(row, col):
    return COL_X[row], ROW_Y[col], bb.SLOT_W, bb.SLOT_H


def _qlink_rects():
    return ["%d %d %d %d" % (x - 6, ROW_Y[0] - 6, bb.SLOT_W + 12, ROW_Y[3] + bb.SLOT_H - ROW_Y[0] + 12) for x in COL_X]


bb.slot_box = _slot_box
bb.qlink_rects = _qlink_rects
bb.SLOT_X = list(COL_X)


def qlink_columns(spec):
    return [[c["param"] for c in spec["top"]], [c["param"] for c in spec["bottom"]]]


LPAD = bb.SLOT_W + 14
RPAD = -14


def lpad(k):
    return (COL_X[0] + LPAD, ROW_Y[k] + bb.SLOT_H + 14)


def rpad(k):
    return (COL_X[1] + RPAD, ROW_Y[k] - 14)


Y1 = (470, 150)          # 16.934 MHz crystal (CLOCK)
U2 = (680, 150)          # wave ROM (BITS, ADDR)
U3 = (520, 340)          # TVF (STARVE, XMOD)
U4 = (780, 360)          # DAC word-size jumpers
JP = (860, 250)          # DAC width
VR1 = (430, 360)         # starve trimpot
J1 = (700, 500)          # palette connector


def parts(d, lyr):
    _ = lyr
    bb.crystal(d, Y1[0], Y1[1], "16.934", w=70, h=24)
    bb.silk_text(d, (Y1[0] - 46, Y1[1] + 20), "Y1  16.934 MHz", 12)
    bb.dip(d, U2[0], U2[1], 20, 200, 60, ["PCM", "ROM"], print_size=14)
    bb.silk_text(d, (U2[0] - 102, U2[1] - 50), "U2", 14)
    bb.dip(d, U3[0], U3[1], 16, 160, 54, ["FILTER", "24 dB"], print_size=14)
    bb.silk_text(d, (U3[0] - 82, U3[1] - 46), "U3", 14)
    bb.dip(d, U4[0], U4[1], 16, 150, 52, ["DAC", "24 BIT"], print_size=14)
    bb.silk_text(d, (U4[0] - 78, U4[1] - 46), "U4", 14)
    for k in range(3):
        bb.silk_rect(d, (JP[0] - 34 + k * 34 - 12, JP[1] - 10, JP[0] - 34 + k * 34 + 12, JP[1] + 10), r=3)
    bb.silk_text(d, (JP[0] - 54, JP[1] + 16), "JP1  24  12  8", 12)
    bb.trimpot(d, VR1[0], VR1[1], 26, 40)
    bb.silk_text(d, (VR1[0] - 16, VR1[1] + 20), "VR1", 12)
    bb.silk_rect(d, (J1[0] - 46, J1[1] - 16, J1[0] + 46, J1[1] + 16), r=4)
    for k in range(-30, 31, 15):
        bb.solder_joint(d, J1[0] + k, J1[1], 4.5)
    bb.silk_text(d, (J1[0] - 36, J1[1] + 24), "J1  PALETTE", 12)
    bb.electrolytic(d, 600, 470, 14, "C12 47u")
    bb.film_box(d, 860, 120, 34, 18, "100n")
    bb.silk_text(d, (848, 138), "C3", 12)
    bb.resistor(d, 400, 470, 250)
    bb.silk_text(d, (420, 262), "R4", 13)
    bb.led(d, 400, 470, 8, (120, 230, 150))
    bb.silk_text(d, (372, 486), "D1", 12)


SPEC = dict(
    mask="palette-graphite",
    title="PALETTZ",
    rev="REV GC-81",
    mascot=("four faders", 375, 215, 0.85),
    seed=81,
    top=[
        dict(kind="knob", param="Clock", name="Clock", pad_dx=LPAD, to=(Y1[0] - 36, Y1[1] + 6),
             path=bb.route_hv(lpad(0), (Y1[0] - 36, Y1[1] + 6))),
        dict(kind="knob", param="Bits", name="Bits", pad_dx=LPAD, to=(U2[0] - 96, U2[1] - 10),
             path=bb.route_hv(lpad(1), (U2[0] - 96, U2[1] - 10))),
        dict(kind="knob", param="Addr", name="Addr", pad_dx=LPAD, to=(U2[0] - 90, U2[1] + 24),
             path=bb.route_hv(lpad(2), (U2[0] - 90, U2[1] + 24))),
        dict(kind="knob", param="Leak", name="Leak", pad_dx=LPAD, to=(600, 490),
             path=bb.route_hv(lpad(3), (600, 490))),
    ],
    bottom=[
        dict(kind="knob", param="Xmod", name="Xmod", pad_dx=RPAD, to=(U3[0] + 78, U3[1] - 8),
             path=bb.route_hv(rpad(0), (U3[0] + 78, U3[1] - 8))),
        dict(kind="knob", param="Starve", name="Starve", pad_dx=RPAD, to=(VR1[0] + 16, VR1[1] + 8),
             path=bb.route_hv(rpad(1), (VR1[0] + 16, VR1[1] + 8))),
        dict(kind="seg", param="DAC", name="DAC", options=["24 bit", "12 bit", "8 bit"]),
        dict(kind="toggle", param="Bend", name="BEND"),
    ],
    traces=[
        [(Y1[0] + 38, Y1[1]), (U2[0] - 102, U2[1])],
        [(U2[0], U2[1] + 32), (U3[0] + 20, U3[1] - 28)],
        [(U3[0] + 80, U3[1]), (U4[0] - 76, U4[1])],
        [(U4[0] + 20, U4[1] - 28), (JP[0], JP[1] + 12)],
        [(U3[0] - 40, U3[1] + 28), (VR1[0], VR1[1] - 14)],
        [(U4[0], U4[1] + 28), (J1[0] + 20, J1[1] - 16)],
    ],
    parts=parts,
    tape=[(390, 520, 64, 18, -6, 81)],
    wires=[
        ((Y1[0] - 8, Y1[1] - 10), (430, 90), (360, 90), (Y1[0] - 40, Y1[1] + 4), (226, 70, 70)),
        ((U2[0] + 40, U2[1] + 30), (760, 250), (620, 250), (U2[0] - 70, U2[1] + 20), (240, 190, 50)),
        ((U3[0] + 70, U3[1] + 26), (640, 430), (500, 430), (U3[0] - 60, U3[1] + 20), (80, 170, 230)),
    ],
    leads=[((U2[0] - 70, U2[1] + 28), (U2[0] + 50, U2[1] + 28), 18, 140, (230, 50, 50), 40)],
    glue=[(Y1[0], Y1[1], 44, 20)],
    kapton=[(U4[0] + 30, U4[1] + 36, 56, 14, -4, 11)],
    sticker=(900, 430),
    notes=[
        (400, 118, "finger = CLOCK", 18, -4),
        (560, 230, "D0-D3 lifted", 16, 2),
        (548, 254, "addr XOR", 16, 2),
        (560, 430, "leaky env cap", 17, -3),
        (700, 300, "cross the chop", 16, 3),
        (360, 330, "starve the filter", 17, -6),
        (820, 210, "word size", 16, 2),
        (820, 520, "flip it", 20, -4),
    ],
    arrows=[[(1040, 540), (1060, 532), (1088, 520)]],
    skulls=[(1140, 130, 10)],
    stars=[(360, 560)],
    tag=(880, 480),
    legend=(420, 36),
    mark=(344, 30),
    mark_w=100,
)

PRODUCT = "Palettz"
TABS = ["PALETTE", "TONE A", "ENV A", "FX", "SETUP", "BENT"]
ACTIVE = 5
DEMO = {"Clock": (0.35, "35 %"), "Bits": (0.0, "Off"), "Addr": (0.55, "55 %"), "Leak": (0.2, "20 %"),
        "Xmod": (0.4, "40 %"), "Starve": (0.0, "Off"), "DAC": (1, ""), "Bend": (1, "")}
