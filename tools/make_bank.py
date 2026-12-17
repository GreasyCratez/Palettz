#!/usr/bin/env python3
"""Writes src/pal_bank2.h: factory programs 21-70 (the 50 added in 0.2.0).

    python tools/make_bank.py            write the header with the stored trims (tools/bank2_trims.json)
    python tools/make_bank.py --measure  render every program, re-solve the pan and level trims, write both files

A program is up to four tones T(...), one FX block and, for a few, a bend. `semi` / `fine` are the MUSICAL interval:
the built-in mallet, bell and string waves are not recorded at their root (Crystal sounds 5 semitones sharp), so
TUNE below is taken off here and the numbers stay readable. If the stand-in waves are ever retuned in pal_waves.h,
empty TUNE and run this again.
"""
import json
import math
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
SRC = os.path.join(PROJ, "src")
TRIMS = os.path.join(HERE, "bank2_trims.json")

_h = open(os.path.join(SRC, "pal_patch.h"), encoding="utf-8").read()
NAMES = re.findall(r'"([^"]*)"', _h[_h.index("static const char* n[] = {"):_h.index("static_assert")])
assert len(NAMES) == 108

# semitones the built-in wave sounds above the played note, measured from the generated waves
TUNE = {"Funk Bass 1": -2.97, "Funk Bass 2": 2.03, "Hellow Bs": -2.97, "Strat Sust": .06, "Nylon Str": .06,
        "Muters": .07, "Strat Atk": .07, "Harp Harm": .10, "Pluck Harp": .10,
        "Kalimba": -6.13, "Xylo": -4.63, "Marim Wave": -4.30, "Log Drum": -2.79, "Agogo Bells": -2.48,
        "Bottle Hit": -.96, "Gamelan 1": .54, "Gamelan 2": .87, "Gamelan 3": 2.37,
        "Crystal": 5, "Digi Bell": 7, "FingerBell": 9, "Digi Chime": 11, "Bell Wave": 13, "Org Bell": 15}

LEVEL = 74          # the master level of every program; loudness is balanced on the tones
HP, BP = 0, 1
ROOM, HALL, PLATE, GATE = 0, 1, 2, 3


def T(wave, semi=0, fine=0, lvl=80, cut=70, res=0, fenv=0, f=(0, 40, 50, 40), a=(4, 40, 80, 40), pan=0, vib=0,
      lfo=50, chop=0, mode=2, gain=1):
    cents = round((semi - TUNE.get(wave, 0)) * 100 + fine)
    coarse = round(cents / 100)
    return [1, NAMES.index(wave), coarse, cents - coarse * 100, gain, chop, cut, res, mode, fenv, *f, *a,
            pan, lfo, vib, lvl]


def FX(cho=(0, 0, 0, 0), dly=(0, 0, 50, 0), rev=(HALL, 40, 40, 0), eq=(0, 0, 0), width=50):
    return [*cho, *dly, *rev, *eq, width]


BANK = []


def P(name, tones, fx, key=0, porta=None, bend=2, bent=None):
    assert len(name) <= 24 and 1 <= len(tones) <= 4, name
    BANK.append(dict(name=name, tones=tones, fx=fx, key=key, porta=porta, bend=bend, bent=bent or [0] * 8))


# Time settings: 40 = 84 ms, 50 = 181 ms, 60 = 388 ms, 70 = 832 ms, 80 = 1.8 s, 90 = 3.8 s (time constants).
# Delay time at 120 BPM: 1/8 = 29, dotted 1/8 = 45, 1/4 = 61.
# PCM waves loop or end after about half a second, so they are attack layers that die away; the body is a table.

# --- Keys: the classics ---------------------------------------------------------------------------------------------
P("House Piano 92", [
    T("Syn Saw 1", 0, 0, 78, cut=54, res=4, fenv=26, f=(0, 62, 0, 40), a=(0, 77, 0, 42), pan=-8),
    T("Syn Pulse 4", 0, 4, 50, cut=56, fenv=24, f=(0, 56, 0, 40), a=(0, 72, 0, 42), pan=14),
    T("Piano Atk", 0, 0, 74, cut=82, a=(0, 37, 0, 36), pan=-6),
    T("Block", 12, 0, 26, cut=70, a=(0, 26, 0, 25), pan=10)],
  FX(cho=(16, 14, 0, 14), rev=(ROOM, 34, 34, 22), eq=(-1.5, 2, 4), width=58))
P("Crystal Tines", [
    T("Triangle", 0, 0, 84, cut=62, fenv=10, f=(0, 66, 0, 45), a=(0, 79, 0, 48), pan=-10),
    T("Syn Sine", 36, 0, 24, cut=100, a=(0, 52, 0, 45), pan=22),
    T("Syn Sine", 19, 3, 22, cut=100, a=(0, 62, 0, 46), pan=-20),
    T("Soft Pad", 0, 6, 30, cut=56, a=(30, 78, 30, 54), pan=12)],
  FX(cho=(24, 42, 8, 52), dly=(45, 20, 60, 10), rev=(HALL, 56, 28, 32), eq=(0, -1, 3), width=68))
P("Metal Tines", [
    T("Triangle", 0, 0, 80, cut=70, a=(0, 76, 0, 44), pan=-8),
    T("Can Wave 2", 0, 5, 40, cut=56, res=10, fenv=26, f=(0, 52, 0, 40), a=(0, 66, 0, 42), pan=16),
    T("Digi Bell", 24, 0, 34, cut=94, a=(0, 40, 0, 36), pan=-20),
    T("Syn Sine", 28, 0, 18, cut=100, a=(0, 54, 0, 42), pan=20)],
  FX(cho=(30, 34, 10, 44), rev=(PLATE, 44, 30, 22), eq=(1, 0, 2.5), width=64))
P("Throat Clav", [
    T("MIDI Clav", 0, 0, 80, cut=44, res=26, fenv=34, f=(0, 46, 14, 30), a=(0, 66, 0, 24), pan=-8),
    T("Clav Wave", 0, 4, 52, cut=56, res=20, fenv=18, f=(0, 40, 0, 28), a=(0, 60, 0, 24), pan=12),
    T("Muters", 12, 0, 34, cut=84, a=(0, 32, 0, 24), pan=4)],
  FX(cho=(20, 18, 6, 18), rev=(ROOM, 24, 40, 12), eq=(1, 2, 3), width=54))
P("Wave Keys", [
    T("Wave Table", 0, 0, 74, cut=52, res=12, fenv=22, f=(2, 62, 20, 45), a=(0, 74, 26, 45), pan=-14),
    T("Digiwave", 0, 7, 48, cut=60, fenv=12, f=(0, 54, 10, 45), a=(0, 70, 20, 45), pan=18),
    T("Soft Pad", 12, -5, 34, cut=66, a=(24, 60, 60, 52), pan=0)],
  FX(cho=(26, 38, 12, 44), dly=(29, 22, 50, 10), rev=(HALL, 44, 34, 22), eq=(1, 0, 2), width=66))
P("Doo Organ", [
    T("Doo", 0, 0, 82, cut=68, a=(3, 30, 88, 28), pan=-10, vib=5, lfo=92),
    T("Org Vox", 12, 3, 48, cut=72, a=(3, 30, 84, 28), pan=14, vib=6, lfo=94),
    T("Full Draw", 0, -3, 36, cut=64, a=(2, 24, 80, 26), pan=2),
    T("Org Atk 1", 12, 0, 22, cut=80, a=(0, 24, 0, 20))],
  FX(cho=(46, 30, 14, 46), rev=(ROOM, 36, 34, 18), eq=(0, 1, 1.5), width=64))
P("Garage Organ", [
    T("Syn Sine", 0, 0, 92, cut=90, a=(0, 64, 0, 28)),
    T("Syn Sine", 19, 0, 40, cut=100, a=(0, 56, 0, 26), pan=-6),
    T("Triangle", 12, 0, 46, cut=74, a=(0, 60, 0, 26), pan=8),
    T("Org Atk 2", 0, 0, 34, cut=72, a=(0, 24, 0, 20))],
  FX(cho=(12, 10, 0, 10), rev=(ROOM, 26, 46, 14), eq=(2.5, 0, 1), width=50))
P("Cathedral Stops", [
    T("Full Organ", 0, 0, 74, cut=80, a=(12, 30, 92, 52), pan=-16),
    T("Full Organ", 12, 5, 46, cut=86, a=(14, 30, 90, 52), pan=20),
    T("Syn Pulse 5", -12, 0, 40, cut=58, a=(18, 30, 92, 54), pan=0),
    T("Pan Pipe", 24, -4, 24, cut=92, a=(16, 30, 88, 52), pan=-4)],
  FX(cho=(14, 20, 6, 22), rev=(HALL, 92, 22, 56), eq=(1.5, 0, 1.5), width=72))

# --- Pads: the classics ---------------------------------------------------------------------------------------------
P("Thousand Years", [
    T("FAT Saw", 0, 0, 66, cut=42, res=14, fenv=24, f=(62, 78, 40, 60), a=(46, 60, 84, 62), pan=-18),
    T("Spark Vox 1", 0, 8, 44, cut=58, fenv=10, f=(60, 70, 50, 60), a=(56, 60, 80, 64), pan=20, vib=4, lfo=64),
    T("Digi Bell", 12, 0, 30, cut=90, a=(0, 50, 0, 48), pan=10),
    T("Vox Noise 1", 12, 0, 13, cut=66, mode=BP, a=(58, 60, 70, 62), pan=-10)],
  FX(cho=(18, 46, 14, 52), dly=(45, 30, 56, 14), rev=(HALL, 78, 26, 46), eq=(1.5, -1, 2.5), width=76))
P("Heavy Pad", [
    T("FAT Saw", -12, 0, 66, cut=44, res=8, fenv=16, f=(40, 66, 50, 58), a=(40, 60, 86, 62), pan=-6),
    T("FAT Saw", 0, 9, 60, cut=50, res=8, fenv=14, f=(46, 66, 50, 58), a=(44, 60, 86, 62), pan=-24),
    T("FAT Saw", 0, -9, 60, cut=50, res=8, fenv=14, f=(50, 66, 50, 58), a=(46, 60, 86, 62), pan=26),
    T("Soft Pad", 12, 0, 34, cut=64, a=(56, 60, 86, 64), pan=4)],
  FX(cho=(16, 44, 10, 50), rev=(HALL, 66, 34, 34), eq=(2, -1.5, 1.5), width=78))
P("Pulse Weather", [
    T("Pulse Mod", 0, 0, 68, cut=46, res=22, fenv=20, f=(56, 76, 34, 60), a=(40, 60, 84, 60), pan=-20, vib=7, lfo=68),
    T("Syn Pulse 3", 0, 10, 54, cut=50, res=14, fenv=16, f=(66, 76, 40, 60), a=(46, 60, 84, 60), pan=22, vib=-7,
      lfo=62),
    T("Triangle", -12, 0, 50, cut=60, a=(34, 60, 88, 58)),
    T("Syn Pulse 1", 12, -6, 24, cut=70, a=(60, 60, 76, 62), pan=-8)],
  FX(cho=(34, 50, 18, 54), dly=(29, 34, 60, 14), rev=(HALL, 62, 32, 32), eq=(1, 0, 1.5), width=76))
P("Long Breath", [
    T("Male Vox", 0, 0, 62, cut=52, a=(60, 60, 86, 64), pan=-16, vib=5, lfo=62),
    T("Flute Tone", 12, 6, 44, cut=66, a=(64, 60, 84, 64), pan=18, vib=6, lfo=66),
    T("Throat Wind", 0, 0, 26, cut=58, res=24, mode=BP, fenv=14, f=(70, 76, 40, 62), a=(66, 64, 66, 64), pan=-4),
    T("Soft Pad", 0, -7, 50, cut=46, a=(58, 60, 88, 64), pan=4)],
  FX(cho=(14, 36, 8, 40), rev=(HALL, 84, 30, 50), eq=(1, -1, 2), width=74))
P("Northern Lights", [
    T("Wave Scan", 0, 0, 52, cut=40, res=30, fenv=36, f=(78, 82, 30, 62), a=(60, 60, 84, 66), pan=-24),
    T("Fine Wine", 7, 5, 36, cut=44, res=24, fenv=32, f=(84, 82, 30, 62), a=(66, 60, 80, 66), pan=26),
    T("Soft Pad", -12, 0, 60, cut=46, a=(54, 60, 88, 64)),
    T("Syn Sine", 24, 4, 18, cut=100, a=(72, 60, 70, 66), pan=10, vib=8, lfo=58)],
  FX(cho=(12, 54, 20, 50), dly=(61, 40, 64, 20), rev=(HALL, 88, 22, 48), eq=(0.5, -1, 2.5), width=82))
P("Frozen Lake", [
    T("BrightDigi", 0, 0, 46, cut=60, res=10, fenv=14, f=(30, 70, 30, 60), a=(34, 72, 56, 64), pan=-22),
    T("Syn Pulse 1", 12, 6, 30, cut=66, mode=HP, a=(48, 66, 64, 64), pan=24),
    T("Crystal", 12, 0, 34, cut=94, a=(0, 46, 0, 46), pan=-8),
    T("Soft Pad", 0, 0, 58, cut=54, a=(44, 60, 84, 64), pan=6)],
  FX(cho=(20, 44, 16, 46), dly=(45, 36, 74, 18), rev=(PLATE, 88, 14, 44), eq=(-1, -1, 4), width=80))
P("Planet Dust", [
    T("EML 5th", -12, 0, 56, cut=38, res=20, fenv=26, f=(74, 80, 40, 62), a=(56, 60, 86, 66), pan=-14),
    T("Cutters", 0, 8, 40, cut=48, res=16, fenv=20, f=(82, 80, 40, 62), a=(66, 60, 82, 66), pan=20),
    T("Metal Wind", 12, 0, 16, cut=62, res=30, mode=BP, a=(74, 70, 60, 66), pan=-22),
    T("Bell Wave", 24, 0, 20, cut=88, a=(0, 44, 0, 48), pan=16)],
  FX(cho=(10, 56, 22, 46), dly=(72, 46, 46, 22), rev=(HALL, 94, 30, 52), eq=(2, -1.5, 1), width=84))
P("Slow Bells", [
    T("Syn Sine", 0, 0, 62, cut=100, a=(2, 84, 0, 64), pan=-10),
    T("Syn Sine", 28, 0, 22, cut=100, a=(0, 74, 0, 62), pan=24),
    T("Syn Sine", 17, 8, 24, cut=100, a=(0, 78, 0, 62), pan=-24),
    T("Soft Pad", 0, 5, 56, cut=52, a=(68, 60, 84, 66), pan=8)],
  FX(cho=(18, 36, 10, 38), dly=(61, 30, 60, 14), rev=(HALL, 82, 22, 46), eq=(0, 0, 2), width=74))
P("Classic Sweep", [
    T("FAT Saw", 0, 0, 68, cut=22, res=46, fenv=42, f=(80, 84, 20, 62), a=(40, 60, 88, 62), pan=-18),
    T("Syn Saw 2", 0, 9, 46, cut=24, res=40, fenv=40, f=(84, 84, 20, 62), a=(44, 60, 86, 62), pan=24),
    T("FAT Square", -12, 0, 46, cut=34, res=10, fenv=20, f=(78, 84, 30, 62), a=(40, 60, 88, 62))],
  FX(cho=(16, 46, 18, 48), dly=(45, 28, 50, 12), rev=(HALL, 66, 32, 32), eq=(1.5, 0, 1), width=74))
P("Fantasy 91", [
    T("Crystal", 12, 0, 46, cut=94, a=(0, 50, 0, 48), pan=-14),
    T("Syn Sine", 24, 5, 24, cut=100, a=(0, 68, 0, 56), pan=20),
    T("Soft Pad", 0, 0, 66, cut=58, fenv=10, f=(50, 70, 50, 58), a=(36, 60, 84, 62), pan=-10),
    T("Syn Pulse 4", 0, 8, 34, cut=52, a=(44, 60, 80, 62), pan=20, vib=5, lfo=64)],
  FX(cho=(24, 46, 12, 54), dly=(45, 26, 66, 14), rev=(HALL, 68, 24, 38), eq=(0.5, -0.5, 2.5), width=76))

# --- Basses: the classics -------------------------------------------------------------------------------------------
P("Acid Daydream", [
    T("Syn Saw 1", -12, 0, 84, cut=30, res=66, fenv=42, f=(0, 58, 16, 26), a=(0, 58, 70, 20)),
    T("FAT Square", -12, 4, 46, cut=38, res=36, fenv=32, f=(0, 54, 12, 26), a=(0, 56, 64, 20))],
  FX(cho=(14, 12, 4, 10), dly=(45, 28, 42, 10), rev=(ROOM, 20, 40, 6), eq=(2, 1, 1), width=44), key=1, porta=8)
P("Meat Bass", [
    T("FAT Saw", -12, 0, 78, cut=44, res=18, fenv=24, f=(0, 54, 30, 28), a=(0, 60, 74, 24)),
    T("Syn Pulse 5", -12, 7, 54, cut=42, res=12, fenv=20, f=(0, 46, 20, 28), a=(0, 60, 72, 24)),
    T("Syn Sine", -12, 0, 52, cut=80, a=(0, 50, 82, 24)),
    T("Funk Bass 1", -12, 0, 34, cut=74, a=(0, 36, 0, 24))],
  FX(cho=(10, 10, 0, 8), eq=(2.5, 0, 1), width=40), key=1)
P("Rave Bass", [
    T("Nasty", -12, 0, 70, cut=40, res=44, fenv=30, f=(0, 46, 20, 24), a=(0, 56, 70, 20)),
    T("Syn Saw 2", -12, 10, 60, cut=44, res=30, fenv=26, f=(0, 42, 18, 24), a=(0, 56, 68, 20)),
    T("FAT Square", -12, -8, 54, cut=48, a=(0, 50, 80, 20)),
    T("Scrape Gut", 0, 0, 20, cut=72, a=(0, 28, 0, 20))],
  FX(cho=(18, 14, 8, 12), rev=(GATE, 16, 30, 10), eq=(2, 3, 2), width=46), key=1, porta=4)
P("Modular Low", [
    T("Syn Saw 1", -12, 0, 70, cut=38, res=34, fenv=34, f=(0, 48, 0, 24), a=(0, 52, 34, 22)),
    T("Triangle", -12, 0, 60, cut=64, a=(0, 56, 60, 22)),
    T("Syn Pulse 3", 0, -5, 30, cut=40, res=26, fenv=34, f=(0, 34, 0, 24), a=(0, 42, 0, 22))],
  FX(dly=(29, 18, 34, 6), eq=(2, -1, 0), width=44), key=1)

# --- Leads: the classics --------------------------------------------------------------------------------------------
P("Crying Wire", [
    T("Wire Str", 0, 0, 70, cut=50, res=34, fenv=22, f=(4, 62, 40, 34), a=(0, 60, 84, 32), vib=9, lfo=93, pan=-6),
    T("Nasty", 0, 6, 56, cut=52, res=24, fenv=18, f=(8, 60, 46, 34), a=(2, 60, 82, 32), vib=9, lfo=93, pan=8),
    T("Syn Saw 2", 12, -4, 24, cut=56, a=(10, 60, 76, 32), vib=9, lfo=93),
    T("Strat Atk", 0, 0, 40, cut=84, a=(0, 38, 0, 26))],
  FX(cho=(14, 18, 10, 18), dly=(45, 36, 46, 24), rev=(PLATE, 44, 34, 20), eq=(0, 3.5, 1), width=60), key=1, porta=12)
P("Fusion Lead", [
    T("FAT Square", 0, 0, 76, cut=50, res=22, fenv=22, f=(2, 54, 56, 34), a=(0, 56, 84, 30), vib=7, lfo=92, pan=-4),
    T("Syn Saw 1", 0, 12, 50, cut=52, res=18, fenv=18, f=(4, 54, 40, 34), a=(0, 56, 82, 30), vib=7, lfo=92, pan=6),
    T("Syn Sine", 12, 0, 22, cut=100, a=(0, 46, 40, 28))],
  FX(cho=(18, 20, 6, 22), dly=(45, 30, 52, 20), rev=(HALL, 40, 34, 18), eq=(0, 2, 1.5), width=58), key=1, porta=16)
P("Pipe Solo", [
    T("Pan Pipe", 0, 0, 82, cut=70, a=(14, 50, 84, 36), vib=8, lfo=88, pan=-4),
    T("Flute Tone", 12, 4, 36, cut=78, a=(18, 50, 76, 36), vib=8, lfo=88, pan=10),
    T("Throat Wind", 12, 0, 28, cut=66, res=20, mode=BP, a=(4, 40, 30, 34), pan=-8),
    T("Flute Push", 0, 0, 30, cut=70, a=(0, 28, 0, 24))],
  FX(cho=(12, 14, 0, 14), dly=(45, 26, 50, 16), rev=(HALL, 64, 28, 36), eq=(0, 0, 1.5), width=60))

# --- Brass and strings: the classics --------------------------------------------------------------------------------
P("Analog Horns", [
    T("FAT Saw", 0, 0, 74, cut=36, res=14, fenv=32, f=(26, 60, 46, 40), a=(14, 50, 84, 38), pan=-18),
    T("Syn Saw 1", 0, -8, 62, cut=36, res=14, fenv=30, f=(30, 60, 46, 40), a=(16, 50, 84, 38), pan=22),
    T("Syn Pulse 5", -12, 4, 42, cut=40, fenv=22, f=(28, 60, 50, 40), a=(16, 50, 86, 38))],
  FX(cho=(18, 28, 8, 34), rev=(HALL, 46, 36, 24), eq=(1.5, 1, 1.5), width=66))
P("Hybrid Bows", [
    T("Cello Wave", 0, 0, 72, cut=66, a=(38, 56, 86, 54), pan=-24, vib=6, lfo=84),
    T("FAT Saw", 0, 8, 48, cut=62, a=(44, 56, 86, 56), pan=26, vib=5, lfo=80),
    T("Syn Saw 2", 12, -7, 26, cut=62, a=(48, 56, 82, 56), pan=-10, vib=5, lfo=82),
    T("Soft Pad", -12, 0, 26, cut=54, a=(46, 56, 88, 56), pan=6)],
  FX(cho=(22, 48, 12, 52), rev=(HALL, 64, 32, 36), eq=(0.5, -1, 2.5), width=76))

# --- Bells, plucks, world: the classics -----------------------------------------------------------------------------
P("Spun Sugar", [
    T("Syn Sine", 12, 0, 56, cut=100, a=(0, 74, 0, 58), pan=-12),
    T("Syn Sine", 31, 0, 28, cut=100, a=(0, 64, 0, 56), pan=26),
    T("Digi Chime", 24, 0, 30, cut=96, a=(0, 42, 0, 44), pan=-26),
    T("Fine Wine", 0, 5, 30, cut=52, fenv=20, f=(0, 64, 0, 50), a=(4, 76, 0, 58), pan=10)],
  FX(cho=(22, 38, 14, 40), dly=(45, 42, 78, 24), rev=(PLATE, 82, 12, 42), eq=(-2, 0, 3.5), width=80))
P("Nylon Voices", [
    T("Nylon Str", 0, 0, 74, cut=76, a=(0, 46, 0, 40), pan=-10),
    T("Triangle", 0, 3, 50, cut=58, a=(0, 70, 0, 46), pan=-4),
    T("Doo", 0, 0, 44, cut=58, a=(50, 60, 82, 60), pan=20, vib=5, lfo=66),
    T("Male Vox", 12, -6, 24, cut=62, a=(58, 60, 78, 62), pan=-22, vib=5, lfo=62)],
  FX(cho=(16, 28, 6, 32), dly=(29, 22, 56, 10), rev=(HALL, 70, 26, 40), eq=(0, 0, 2), width=70))
P("Log Village", [
    T("Log Drum", 0, 0, 82, cut=78, a=(0, 52, 0, 40), pan=-14),
    T("Kalimba", 12, 0, 52, cut=84, a=(0, 48, 0, 40), pan=20),
    T("Syn Sine", 0, 0, 50, cut=100, a=(0, 58, 0, 40)),
    T("Pan Pipe", 12, 5, 22, cut=62, a=(40, 58, 40, 48), pan=-20)],
  FX(dly=(45, 34, 46, 20), rev=(HALL, 52, 36, 28), eq=(1, 0, 2), width=68))

# --- Modern: basses -------------------------------------------------------------------------------------------------
P("Slide 808", [
    T("Syn Sine", -12, 0, 96, cut=100, a=(0, 84, 0, 46)),
    T("Triangle", -12, 0, 58, cut=62, fenv=16, f=(0, 60, 0, 40), a=(0, 78, 0, 44)),
    T("Syn Saw 1", -12, 0, 18, cut=44, fenv=20, f=(0, 56, 0, 40), a=(0, 70, 0, 42)),
    T("Block", -12, 0, 32, cut=66, a=(0, 24, 0, 20))],
  FX(eq=(2, 1.5, 0), width=0), key=1, porta=14, bend=12)
P("Reese Weather", [
    T("Syn Saw 1", -12, -14, 70, cut=47, res=10, a=(4, 50, 92, 30), pan=-12),
    T("Syn Saw 1", -12, 14, 70, cut=47, res=10, a=(4, 50, 92, 30), pan=12),
    T("Syn Saw 2", -12, 3, 34, cut=42, res=24, fenv=18, f=(66, 78, 50, 40), a=(4, 50, 90, 30)),
    T("Syn Sine", -12, 0, 44, cut=100, a=(2, 50, 92, 28))],
  FX(cho=(8, 26, 10, 16), eq=(2.5, -1, 1), width=50), key=1, porta=10, bend=12)
P("Growl Bass", [
    T("Vocal Wave", -12, 0, 72, cut=36, res=60, fenv=34, f=(30, 48, 24, 28), a=(0, 50, 86, 22), chop=14),
    T("Nasty", -12, 8, 58, cut=46, res=40, mode=BP, fenv=26, f=(38, 50, 20, 28), a=(0, 50, 84, 22), gain=2),
    T("Cutters", 0, -6, 30, cut=44, res=50, fenv=30, f=(24, 46, 16, 28), a=(0, 50, 80, 22), chop=10),
    T("Syn Sine", -12, 0, 66, cut=100, a=(0, 50, 90, 22))],
  FX(cho=(24, 16, 20, 14), eq=(2, 3, 2), width=52), key=1, porta=6, bend=12)
P("Amapiano Log", [
    T("Syn Sine", -12, 0, 92, cut=100, a=(0, 64, 0, 34)),
    T("Log Drum", 0, 0, 54, cut=70, a=(0, 38, 0, 30)),
    T("Triangle", 0, 0, 56, cut=58, fenv=30, f=(0, 42, 0, 30), a=(0, 54, 0, 30)),
    T("Wood Crak", 0, 0, 18, cut=66, a=(0, 22, 0, 18))],
  FX(dly=(29, 14, 30, 6), rev=(ROOM, 20, 50, 8), eq=(2.5, 1, 0.5), width=40), key=1, porta=6, bend=12)
P("Neon Bass", [
    T("Syn Saw 1", -12, 0, 74, cut=44, res=22, fenv=28, f=(0, 50, 16, 24), a=(0, 56, 60, 20)),
    T("Syn Saw 1", 0, 8, 40, cut=46, res=18, fenv=28, f=(0, 42, 8, 24), a=(0, 54, 50, 20)),
    T("FAT Square", -12, -6, 50, cut=42, fenv=20, f=(0, 44, 10, 24), a=(0, 56, 64, 20))],
  FX(cho=(20, 20, 4, 18), rev=(ROOM, 22, 40, 6), eq=(2, 0, 1.5), width=50))

# --- Modern: chords, plucks, bells ----------------------------------------------------------------------------------
P("Future Stack", [
    T("FAT Saw", 0, -11, 64, cut=74, fenv=10, f=(0, 60, 40, 40), a=(6, 60, 86, 40), pan=-34),
    T("FAT Saw", 0, 11, 64, cut=74, fenv=10, f=(0, 60, 40, 40), a=(6, 60, 86, 40), pan=34),
    T("FAT Saw", 12, 4, 40, cut=82, a=(8, 60, 84, 40)),
    T("FAT Square", -12, 0, 44, cut=56, a=(4, 60, 88, 38))],
  FX(cho=(30, 34, 8, 38), rev=(PLATE, 52, 26, 24), eq=(0, -1.5, 3), width=78))
P("Hyper Pluck", [
    T("Syn Saw 2", 0, -8, 62, cut=54, res=18, fenv=38, f=(0, 48, 0, 36), a=(0, 59, 0, 38), pan=-24),
    T("Syn Saw 2", 0, 8, 62, cut=54, res=18, fenv=38, f=(0, 48, 0, 36), a=(0, 59, 0, 38), pan=24),
    T("Syn Pulse 2", 12, 0, 38, cut=50, res=14, fenv=36, f=(0, 38, 0, 34), a=(0, 48, 0, 34)),
    T("Syn Sine", 24, 0, 16, cut=100, a=(0, 40, 0, 32))],
  FX(cho=(30, 22, 6, 22), dly=(29, 36, 66, 24), rev=(PLATE, 50, 20, 26), eq=(-1, 0, 3.5), width=74))
P("Afterlight Pluck", [
    T("Syn Saw 1", 0, 0, 72, cut=34, res=34, fenv=32, f=(0, 50, 0, 44), a=(0, 66, 0, 46), pan=-10),
    T("Syn Pulse 4", 0, 9, 50, cut=36, res=28, fenv=30, f=(0, 46, 0, 44), a=(0, 62, 0, 46), pan=14),
    T("Triangle", -12, 0, 44, cut=58, a=(0, 64, 0, 42))],
  FX(cho=(20, 28, 8, 26), dly=(45, 56, 48, 38), rev=(HALL, 72, 32, 36), eq=(1, 0, 1), width=72))
P("Drill Bells", [
    T("Syn Sine", 12, 0, 66, cut=100, a=(0, 68, 0, 48), pan=-6),
    T("FingerBell", 12, 0, 44, cut=86, a=(0, 46, 0, 44), pan=12),
    T("Syn Sine", 27, 14, 22, cut=100, a=(0, 54, 0, 44), pan=-20),
    T("ZZZ Vox", 0, 6, 22, cut=54, a=(30, 70, 30, 52), pan=16)],
  FX(cho=(10, 26, 6, 22), dly=(45, 38, 40, 20), rev=(HALL, 74, 36, 38), eq=(0, 0, 0.5), width=66))
P("Phonk Cowbell", [
    T("Syn Pulse 5", 0, 0, 90, cut=56, res=14, mode=BP, fenv=10, f=(0, 40, 0, 30), a=(0, 58, 0, 32), gain=2),
    T("Syn Pulse 5", 7, -20, 66, cut=60, res=14, mode=BP, fenv=10, f=(0, 40, 0, 30), a=(0, 50, 0, 32), gain=2, pan=6),
    T("Cowbell", 0, 0, 30, cut=86, a=(0, 28, 0, 24), pan=-6)],
  FX(dly=(29, 20, 60, 10), rev=(ROOM, 34, 30, 16), eq=(0, 4, 2), width=50),
  bent=[0, 66, 0, 0, 0, 0, 1, 1])
P("Deep House Stab", [
    T("Syn Saw 1", 0, 0, 56, cut=44, res=20, fenv=32, f=(0, 48, 0, 38), a=(0, 58, 0, 38), pan=-20),
    T("Syn Pulse 4", 3, 4, 46, cut=44, res=20, fenv=32, f=(0, 48, 0, 38), a=(0, 58, 0, 38), pan=20),
    T("Syn Saw 1", 7, -4, 48, cut=44, res=20, fenv=32, f=(0, 46, 0, 38), a=(0, 58, 0, 38), pan=10),
    T("FAT Square", 10, 5, 40, cut=44, res=16, fenv=30, f=(0, 46, 0, 38), a=(0, 56, 0, 38), pan=-10)],
  FX(cho=(20, 26, 8, 28), dly=(45, 46, 40, 28), rev=(HALL, 56, 38, 26), eq=(0, 1, 1), width=70))

# --- Modern: leads --------------------------------------------------------------------------------------------------
P("Neon Lead", [
    T("FAT Saw", 0, 0, 74, cut=60, res=16, fenv=14, f=(0, 58, 40, 36), a=(0, 56, 86, 36), pan=-12, vib=6, lfo=90),
    T("FAT Saw", 0, 12, 58, cut=60, res=16, fenv=14, f=(0, 58, 40, 36), a=(0, 56, 86, 36), pan=14, vib=6, lfo=88),
    T("FAT Square", -12, 0, 40, cut=54, a=(0, 56, 86, 34))],
  FX(cho=(24, 30, 8, 34), dly=(45, 40, 56, 26), rev=(GATE, 60, 26, 24), eq=(0, 1, 2.5), width=68), key=1, porta=14)
P("Melt Lead", [
    T("Syn Sine", 12, 0, 80, cut=100, a=(4, 50, 92, 34), vib=10, lfo=92),
    T("Triangle", 12, 5, 34, cut=76, a=(6, 50, 88, 34), vib=10, lfo=92, pan=8),
    T("Syn Saw 1", 12, -5, 22, cut=50, a=(8, 50, 86, 34), vib=10, lfo=92, pan=-8)],
  FX(cho=(16, 16, 0, 16), dly=(45, 32, 50, 18), rev=(HALL, 48, 32, 22), eq=(0, 0, 1), width=56), key=1, porta=30,
  bend=12)
P("Rave Hoover", [
    T("Syn Pulse 4", 0, 0, 70, cut=66, res=12, a=(6, 50, 90, 40), pan=-24, vib=12, lfo=80),
    T("FAT Saw", 12, 16, 48, cut=70, res=10, a=(8, 50, 88, 40), pan=24, vib=-12, lfo=76),
    T("FAT Saw", 0, -14, 58, cut=64, res=12, a=(6, 50, 90, 40), pan=10, vib=10, lfo=84),
    T("Pulse Mod", -12, 0, 56, cut=58, a=(4, 50, 92, 38), pan=-8)],
  FX(cho=(40, 60, 24, 60), rev=(HALL, 48, 28, 26), eq=(1, 1.5, 3), width=76), key=1, porta=12, bend=12)

# --- Modern: keys and textures --------------------------------------------------------------------------------------
P("Lofi Keys", [
    T("Triangle", 0, 0, 84, cut=54, fenv=12, f=(0, 56, 0, 40), a=(0, 74, 0, 42), pan=-6, vib=9, lfo=66),
    T("Syn Sine", 12, 8, 30, cut=80, a=(0, 58, 0, 40), pan=12, vib=-10, lfo=62),
    T("EP Hard", 0, 0, 34, cut=58, a=(0, 35, 0, 32)),
    T("Pink Noise", 0, 0, 12, cut=52, a=(4, 66, 18, 42), pan=-4)],
  FX(cho=(20, 44, 4, 36), rev=(ROOM, 40, 56, 20), eq=(2, 1, -5), width=56),
  bent=[0, 60, 0, 0, 0, 0, 1, 1])
P("Felt Room", [
    T("Triangle", 0, 0, 82, cut=48, fenv=14, f=(0, 54, 0, 44), a=(2, 78, 0, 48), pan=-8),
    T("Soft Pad", 0, 3, 44, cut=44, fenv=12, f=(0, 50, 0, 44), a=(2, 72, 0, 48), pan=12),
    T("Piano Atk", 0, 0, 34, cut=54, a=(2, 36, 0, 34), pan=4),
    T("Plunk", -12, 0, 16, cut=52, a=(0, 28, 0, 24), pan=-14)],
  FX(dly=(61, 24, 34, 6), rev=(HALL, 62, 52, 34), eq=(2.5, 0, -2), width=62))
P("Cloud Choir", [
    T("Spark Vox 2", 0, 0, 46, cut=56, a=(26, 60, 80, 54), pan=-26, vib=7, lfo=70),
    T("Male Vox", 12, 8, 44, cut=66, a=(30, 60, 80, 54), pan=26, vib=-7, lfo=74),
    T("Doo", 0, -6, 54, cut=60, a=(22, 60, 82, 52), pan=0),
    T("Vox Noise 2", 12, 0, 12, cut=70, mode=BP, a=(30, 60, 60, 54), pan=8)],
  FX(cho=(28, 48, 16, 48), dly=(45, 44, 62, 26), rev=(HALL, 86, 22, 50), eq=(-1, 0, 3), width=82))
P("Night Drive", [
    T("FAT Saw", 0, 7, 60, cut=46, res=12, fenv=16, f=(44, 70, 40, 58), a=(30, 60, 84, 58), pan=-26),
    T("Syn Pulse 4", 0, -7, 52, cut=46, res=12, fenv=16, f=(50, 70, 40, 58), a=(32, 60, 84, 58), pan=26, vib=5,
      lfo=60),
    T("Triangle", -12, 0, 50, cut=60, a=(24, 60, 88, 54)),
    T("Syn Sine", 24, 5, 12, cut=100, a=(2, 70, 20, 56), pan=12)],
  FX(cho=(22, 54, 10, 58), dly=(45, 32, 50, 14), rev=(GATE, 84, 30, 32), eq=(1.5, -1, 1.5), width=76))
P("Cinema Horns", [
    T("French", -12, 0, 74, cut=58, fenv=20, f=(40, 66, 50, 52), a=(20, 60, 86, 56), pan=-10),
    T("FAT Saw", -24, 0, 70, cut=34, res=10, fenv=32, f=(48, 70, 46, 52), a=(16, 60, 88, 56), pan=12),
    T("Syn Saw 2", -12, 9, 44, cut=32, res=12, fenv=34, f=(52, 72, 40, 52), a=(20, 60, 86, 56), pan=-22),
    T("Crunch Wind", -12, 0, 14, cut=48, mode=BP, a=(30, 66, 40, 54), pan=20)],
  FX(cho=(10, 24, 6, 20), rev=(HALL, 94, 34, 48), eq=(3, 1, 1), width=72))
P("Broken Toy", [
    T("Can Wave 1", 12, 0, 64, cut=72, res=10, a=(0, 62, 0, 40), pan=-16, vib=12, lfo=72),
    T("Xylo", 12, 0, 60, cut=90, a=(0, 46, 0, 36), pan=18),
    T("Syn Sine", 24, 12, 24, cut=100, a=(0, 56, 0, 38), pan=-4, vib=-14, lfo=68)],
  FX(cho=(30, 40, 10, 26), dly=(29, 44, 60, 24), rev=(PLATE, 50, 24, 24), eq=(-1, 2, 1), width=68),
  bent=[0, 72, 0, 0, 0, 0, 1, 1])

assert len(BANK) == 50 and len({p["name"] for p in BANK}) == 50


def row(v):
    return "{ " + ", ".join(str(x) for x in v) + " }"


def write(trims):
    out = ["// pal_bank2.h - factory programs 21-70. Written by tools/make_bank.py: edit the programs there, not here.",
           "//", "// SPDX-License-Identifier: MIT", "//",
           "// Original programs. Pans and levels already carry the measured trims (centred, one loudness).",
           "", "#ifndef PAL_BANK2_H", "#define PAL_BANK2_H", "", "namespace pal {", "",
           "static const int kBank2 = %d;" % len(BANK), "",
           "struct Bank2Prog {", "    const char* name;",
           "    short common[8];       // level, key, octave, porta, porta on, bend up, bend down, tune",
           "    short tone[4][22];     // order of the o* enum in pal_patch.h",
           "    float fx[16];", "    short bend[8];", "};", "",
           "inline const Bank2Prog& bank2(int i)", "{", "    static const Bank2Prog b[kBank2] = {"]
    off = [0, 0, 0, 0, 1, 0, 70, 0, 2, 0, 8, 30, 40, 30, 4, 20, 0, 20, 0, 0, 0, 0]
    for p in BANK:
        tr = trims.get(p["name"], {"pan": 0, "gain": 1.0})
        common = [LEVEL, p["key"], 0, p["porta"] or 0, 1 if p["porta"] else 0, p["bend"], p["bend"], 0]
        tones = []
        for t in p["tones"]:
            t = list(t)
            t[18] = max(-50, min(50, t[18] + tr["pan"]))
            lvl = t[21] * tr["gain"]
            while lvl > 100 and t[4] < 2:      # wave gain +6 dB doubles the tone
                t[4] += 1
                lvl /= 2
            t[21] = max(1, min(100, round(lvl)))
            tones.append(t)
        while len(tones) < 4:
            tones.append(off)
        fx = "{ " + ", ".join(str(int(x)) if x == int(x) else "%gf" % x for x in p["fx"]) + " }"
        out.append('        { "%s", %s, {' % (p["name"], row(common)))
        out += ["            %s%s" % (row(t), "," if i < 3 else " },") for i, t in enumerate(tones)]
        out.append("          %s, %s }," % (fx, row(p["bent"])))
    out += ["    };", "    return b[i];", "}", "", "} // namespace pal", "", "#endif", ""]
    with open(os.path.join(SRC, "pal_bank2.h"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))


def main():
    trims = json.load(open(TRIMS)) if os.path.isfile(TRIMS) else {}
    if "--measure" in sys.argv:
        import run_tests
        exe = os.path.join(PROJ, "build", "bank_meter" + (".exe" if os.name == "nt" else ""))
        for p in BANK:
            trims.setdefault(p["name"], {"pan": 0, "gain": 1.0})
        best = None
        for rnd in range(8):
            write(trims)
            subprocess.check_call(run_tests.compiler() + [
                "-std=c++17", "-O2", "-I" + SRC, "-isystem", os.path.join(run_tests.SDK, "framework"),
                os.path.join(HERE, "bank_meter.cpp"), "-o", exe])
            rows = [line.split("\t") for line in subprocess.check_output([exe], text=True).splitlines()]
            target = sorted(float(r[3]) for r in rows[:20])[10]      # programs 1-20 set the loudness
            lean = {r[1]: float(r[2]) for r in rows[20:]}
            off = {r[1]: float(r[3]) - target for r in rows[20:]}
            for r in rows[20:]:                                      # a spiky pluck may sit lower: one note <= 0.42
                off[r[1]] = max(off[r[1]], 20 * math.log10(float(r[6]) / 0.42))
                if float(r[4]) > 0.95:                               # nor a hard four-note chord clip
                    off[r[1]] = max(off[r[1]], 1.0)
            print("round %d: target %.1f dB, worst lean %.2f dB, worst level error %.2f dB" % (
                rnd + 1, target, max(map(abs, lean.values())), max(map(abs, off.values()))))
            if rnd == 7:
                break
            for n, t in trims.items():
                if abs(lean[n]) > 0.2:                               # lean = left minus right
                    t["pan"] = max(-25, min(25, t["pan"] + round(lean[n] * 3)))
                if abs(off[n]) > 0.4:
                    t["gain"] = round(t["gain"] * 10 ** (-off[n] / 20), 3)
        json.dump(trims, open(TRIMS, "w"), indent=1)
    write(trims)
    print("wrote src/pal_bank2.h: %d programs" % len(BANK))


if __name__ == "__main__":
    sys.path.insert(0, HERE)
    main()
