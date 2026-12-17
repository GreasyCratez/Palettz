// pal_patch.h - Palettz patch, parameter map, factory programs and sysex loader.
//
// SPDX-License-Identifier: MIT
//
// A patch is four tones plus a common section and an effect block. The 120 host parameters are the
// playable surface (permanent order: do not insert, only append). Sysex-only fields (key range, pitch
// envelope, filter key-follow, bias, the second LFO) live in ToneEx so the Q-Link pages stay a column
// of four. ToneEx defaults are silent: bias 0 and pitch levels 0 do not touch the stock sound.
//
// Wave indices are 0..107, the published internal list (wave 1 "Syn Saw 1" .. wave 108 "Wind Chime").
// No factory patch bytes are stored here. The 70 programs are original. A user dump is appended after them.

#ifndef PAL_PATCH_H
#define PAL_PATCH_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "pal_bank2.h"

namespace pal {

static const int kWaves = 108;
static const int kTones = 4;
static const int kToneN = 22;
static const int kCommonN = 8;
static const int kFxN = 16;
static const int kBendN = 8;
static const int kParams = kCommonN + kTones * kToneN + kFxN + kBendN; // 120
static const int kBank1 = 20;                     // programs 1-20, at the end of this file
static const int kPrograms = kBank1 + kBank2;     // 21-70 are in pal_bank2.h (tools/make_bank.py)
static const int kUserMax = 48;

enum {
    oOn, oWave, oCoarse, oFine, oGain, oFxm, oCut, oReso, oMode, oFenv,
    oFAtk, oFDec, oFSus, oFRel, oAtk, oDec, oSus, oRel, oPan, oLfo, oVib, oLevel
};

inline int toneBase(int t) { return kCommonN + t * kToneN; }
inline int fxBase() { return kCommonN + kTones * kToneN; }          // 96
inline int bendBase() { return fxBase() + kFxN; }                    // 112

inline const char* waveName(int i)
{
    static const char* n[] = {
        "Syn Saw 1", "Syn Saw 2", "FAT Saw", "FAT Square", "Syn Pulse 1", "Syn Pulse 2", "Syn Pulse 3",
        "Syn Pulse 4", "Syn Pulse 5", "Pulse Mod", "Triangle", "Syn Sine", "Soft Pad", "Wire Str",
        "MIDI Clav", "Spark Vox 1", "Spark Vox 2", "Syn Sax", "Clav Wave", "Cello Wave", "BrightDigi",
        "Cutters", "Syn Bass", "Rad Hose", "Vocal Wave", "Wally Wave", "Brusky lp", "Digiwave",
        "Can Wave 1", "Can Wave 2", "EML 5th", "Wave Scan", "Nasty", "Wave Table", "Fine Wine",
        "Funk Bass 1", "Funk Bass 2", "Strat Sust", "Harp Harm", "Full Organ", "Full Draw", "Doo",
        "ZZZ Vox", "Org Vox", "Male Vox", "Kalimba", "Xylo", "Marim Wave", "Log Drum", "Agogo Bells",
        "Bottle Hit", "Gamelan 1", "Gamelan 2", "Gamelan 3", "Tabla", "Pole lp", "Pluck Harp",
        "Nylon Str", "Hooky", "Muters", "Klack Wave", "Crystal", "Digi Bell", "FingerBell", "Digi Chime",
        "Bell Wave", "Org Bell", "Scrape Gut", "Strat Atk", "Hellow Bs", "Piano Atk", "EP Hard",
        "Clear Keys", "EP Distone", "Flute Push", "Shami", "Wood Crak", "Kimba Atk", "Block",
        "Org Atk 1", "Org Atk 2", "Cowbell", "Sm Metal", "Strike Pole", "Pizz", "Switch", "Tuba Slap",
        "Plink", "Plunk", "EP Atk", "TVF Trig", "Flute Tone", "Pan Pipe", "Bottle Blow", "Shaku Atk",
        "FlugelWave", "French", "White Noise", "Pink Noise", "Pitch Wind", "Vox Noise 1", "Vox Noise 2",
        "Crunch Wind", "Throat Wind", "Metal Wind", "Windago", "Anklungs", "Wind Chime"
    };
    static_assert(sizeof(n) / sizeof(n[0]) == 108, "wave list");
    if (i < 0 || i >= kWaves) return "";
    return n[i];
}

// Sysex-only, per tone. Zeros (and bias 0) leave the stock voice alone.
struct ToneEx {
    int keyLo = 0;
    int keyHi = 127;
    int velCurve = 1;          // 0 soft .. 3 hard
    int lfoWave = 0;           // 0 sin, 1 saw, 2 square, 3 s&h, 4 rnd
    float pitchL0 = 0, pitchL1 = 0, pitchL2 = 0;   // cents, -50..50
    float pitchT1 = 0, pitchT2 = 0, pitchT3 = 0;
    float filtKF = 0;          // octaves of cutoff per octave of key, -1..1.5
    float filtLfo = 0;         // -50..50, cutoff cents-ish via the LFO
    float fVel = 0;            // -50..50
    float ampLfo = 0;          // -50..50
    float ampVel = 0;          // -50..50 extra
    int biasDir = 0;           // 0 up, 1 down, 2 both
    int biasPoint = 60;
    float biasLevel = 0;       // dB per octave, -10..10. Zero skips the multiply.
    bool hold = false;
};

struct Tone {
    bool on = false;
    int wave = 0;
    int coarse = 0;
    float fine = 0;
    int gainDb = 0;            // -6, 0, +6
    float fxm = 0, cut = 70, reso = 0;
    int mode = 2;              // 0 HPF, 1 BPF, 2 LPF
    float fenv = 0, fAtk = 10, fDec = 40, fSus = 50, fRel = 40;
    float atk = 10, dec = 30, sus = 80, rel = 40;
    float pan = 0, lfo = 0, vib = 0, level = 80;
};

struct Fx {
    float choRate = 0, choDepth = 0, choFeed = 0, choLevel = 0;
    float dlyTime = 0, dlyFeed = 0, dlyTone = 50, dlyLevel = 0;
    int revType = 1;           // 0 room, 1 hall, 2 plate, 3 gate
    float revTime = 40, revDamp = 40, revLevel = 0;
    float eqLow = 0, eqMid = 0, eqHigh = 0, width = 50;
};

struct Bend {
    float clock = 0, bits = 0, addr = 0, leak = 0, xmod = 0, starve = 0;
    int dac = 0;               // 0 = 24 bit (stock), 1 = 12 bit, 2 = 8 bit
    bool on = false;
};

struct Patch {
    float level = 74;
    int key = 0;               // 0 poly, 1 solo, 2 unison
    int octave = 0;
    float porta = 0;
    bool portaOn = false;
    int bendUp = 2, bendDn = 2;
    float tune = 0;
    Tone tone[kTones];
    ToneEx ex[kTones];
    Fx fx;
    Bend bend;
};

inline int clampi(int v, int a, int b) { return v < a ? a : (v > b ? b : v); }
inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

inline int gainFromIndex(int i)
{
    if (i <= 0) return -6;
    if (i >= 2) return 6;
    return 0;
}

inline float bendKnob(float plain) { return clampf(plain / 100.0f, 0.0f, 1.0f); }

inline Patch patchFrom(const float* v, const ToneEx* ex)
{
    Patch p;
    p.level = clampf(v[0], 0, 100);
    p.key = clampi((int)std::lround(v[1]), 0, 2);
    p.octave = clampi((int)std::lround(v[2]), -2, 2);
    p.porta = clampf(v[3], 0, 100);
    p.portaOn = v[4] >= 0.5f;
    p.bendUp = clampi((int)std::lround(v[5]), 0, 12);
    p.bendDn = clampi((int)std::lround(v[6]), 0, 48);
    p.tune = clampf(v[7], -50, 50);
    for (int t = 0; t < kTones; ++t) {
        const float* s = v + toneBase(t);
        Tone& d = p.tone[t];
        d.on = s[oOn] >= 0.5f;
        d.wave = clampi((int)std::lround(s[oWave]), 0, kWaves - 1);
        d.coarse = clampi((int)std::lround(s[oCoarse]), -48, 48);
        d.fine = clampf(s[oFine], -50, 50);
        d.gainDb = gainFromIndex((int)std::lround(s[oGain]));
        d.fxm = clampf(s[oFxm], 0, 100);
        d.cut = clampf(s[oCut], 0, 100);
        d.reso = clampf(s[oReso], 0, 100);
        d.mode = clampi((int)std::lround(s[oMode]), 0, 2);
        d.fenv = clampf(s[oFenv], -50, 50);
        d.fAtk = clampf(s[oFAtk], 0, 100);
        d.fDec = clampf(s[oFDec], 0, 100);
        d.fSus = clampf(s[oFSus], 0, 100);
        d.fRel = clampf(s[oFRel], 0, 100);
        d.atk = clampf(s[oAtk], 0, 100);
        d.dec = clampf(s[oDec], 0, 100);
        d.sus = clampf(s[oSus], 0, 100);
        d.rel = clampf(s[oRel], 0, 100);
        d.pan = clampf(s[oPan], -50, 50);
        d.lfo = clampf(s[oLfo], 0, 100);
        d.vib = clampf(s[oVib], -50, 50);
        d.level = clampf(s[oLevel], 0, 100);
        p.ex[t] = ex ? ex[t] : ToneEx();
    }
    const float* f = v + fxBase();
    p.fx.choRate = clampf(f[0], 0, 100);
    p.fx.choDepth = clampf(f[1], 0, 100);
    p.fx.choFeed = clampf(f[2], 0, 100);
    p.fx.choLevel = clampf(f[3], 0, 100);
    p.fx.dlyTime = clampf(f[4], 0, 100);
    p.fx.dlyFeed = clampf(f[5], 0, 100);
    p.fx.dlyTone = clampf(f[6], 0, 100);
    p.fx.dlyLevel = clampf(f[7], 0, 100);
    p.fx.revType = clampi((int)std::lround(f[8]), 0, 3);
    p.fx.revTime = clampf(f[9], 0, 100);
    p.fx.revDamp = clampf(f[10], 0, 100);
    p.fx.revLevel = clampf(f[11], 0, 100);
    p.fx.eqLow = clampf(f[12], -12, 12);
    p.fx.eqMid = clampf(f[13], -12, 12);
    p.fx.eqHigh = clampf(f[14], -12, 12);
    p.fx.width = clampf(f[15], 0, 100);
    const float* b = v + bendBase();
    p.bend.clock = bendKnob(b[0]);
    p.bend.bits = bendKnob(b[1]);
    p.bend.addr = bendKnob(b[2]);
    p.bend.leak = bendKnob(b[3]);
    p.bend.xmod = bendKnob(b[4]);
    p.bend.starve = bendKnob(b[5]);
    p.bend.dac = clampi((int)std::lround(b[6]), 0, 2);
    p.bend.on = b[7] >= 0.5f;
    return p;
}

// -------------------------------------------------------------------------------------------------
// Factory programs. Program 0 is also the parameter default. Names are ours.
// -------------------------------------------------------------------------------------------------

inline void zeroParams(float* v)
{
    for (int i = 0; i < kParams; ++i) v[i] = 0;
    v[0] = 74;                 // level
    v[1] = 0;                  // poly
    v[5] = 2;                  // bend up
    v[6] = 2;                  // bend down
    v[fxBase() + 6] = 50;      // delay tone noon
    v[fxBase() + 15] = 50;     // width noon
    for (int t = 0; t < kTones; ++t) {
        float* s = v + toneBase(t);
        s[oGain] = 1;          // 0 dB
        s[oMode] = 2;          // LPF
        s[oSus] = 80;
        s[oFSus] = 50;
        s[oRel] = 40;
        s[oFRel] = 40;
    }
}

inline void setTone(float* v, int t, int on, int wave, int coarse, int fine, int gain,
                    int fxm, int cut, int reso, int mode, int fenv,
                    int fatk, int fdec, int fsus, int frel,
                    int atk, int dec, int sus, int rel, int pan, int lfo, int vib, int level)
{
    float* s = v + toneBase(t);
    s[oOn] = (float)on; s[oWave] = (float)wave; s[oCoarse] = (float)coarse; s[oFine] = (float)fine;
    s[oGain] = (float)gain; s[oFxm] = (float)fxm; s[oCut] = (float)cut; s[oReso] = (float)reso;
    s[oMode] = (float)mode; s[oFenv] = (float)fenv;
    s[oFAtk] = (float)fatk; s[oFDec] = (float)fdec; s[oFSus] = (float)fsus; s[oFRel] = (float)frel;
    s[oAtk] = (float)atk; s[oDec] = (float)dec; s[oSus] = (float)sus; s[oRel] = (float)rel;
    s[oPan] = (float)pan; s[oLfo] = (float)lfo; s[oVib] = (float)vib; s[oLevel] = (float)level;
}

inline void setFx(float* v, int cr, int cd, int cf, int cl, int dt, int df, int dton, int dl,
                  int rt, int rtm, int rd, int rl, float elo, float emi, float ehi, int width)
{
    float* f = v + fxBase();
    f[0] = (float)cr; f[1] = (float)cd; f[2] = (float)cf; f[3] = (float)cl;
    f[4] = (float)dt; f[5] = (float)df; f[6] = (float)dton; f[7] = (float)dl;
    f[8] = (float)rt; f[9] = (float)rtm; f[10] = (float)rd; f[11] = (float)rl;
    f[12] = elo; f[13] = emi; f[14] = ehi; f[15] = (float)width;
}

inline void setBend(float* v, int clock, int bits, int addr, int leak, int xmod, int starve, int dac, int on)
{
    float* b = v + bendBase();
    b[0] = (float)clock; b[1] = (float)bits; b[2] = (float)addr; b[3] = (float)leak;
    b[4] = (float)xmod; b[5] = (float)starve; b[6] = (float)dac; b[7] = (float)on;
}

inline void offTone(float* v, int t) { setTone(v, t, 0, 0, 0, 0, 1, 0, 70, 0, 2, 0, 8, 30, 40, 30, 4, 20, 0, 20, 0, 0, 0, 0); }

inline const char* factoryName(int i)
{
    static const char* n[kBank1] = {
        "Opening Stack", "Ivory Hall", "Suitcase", "Drawbar", "Finger Funk", "Night Brass",
        "Film Choir", "Glass House", "Slow String", "Digi Lead", "Wind Glass", "Soundtrack",
        "Mute Pluck", "Bell Pad", "Soft Keys", "Unison Saw",
        "Bent: Crystal", "Bent: Address", "Bent: Starved", "Bent: Crossed"
    };
    if (i < 0 || i >= kPrograms) return "";
    if (i >= kBank1) return bank2(i - kBank1).name;
    return n[i];
}

inline void factoryParamsRaw(int prog, float* v)
{
    zeroParams(v);
    v[0] = 76;
    // Opening Stack is the default. Other programs start from it and overwrite.
    setTone(v, 0, 1, 2, 0, 0, 1, 0, 62, 18, 2, 28, 8, 40, 55, 42, 6, 35, 75, 44, -8, 28, 12, 80);
    setTone(v, 1, 1, 12, 0, 8, 1, 0, 48, 8, 2, 18, 28, 48, 62, 55, 38, 44, 80, 62, 12, 18, 8, 62);
    setTone(v, 2, 1, 0, 12, 0, 0, 0, 70, 12, 2, 10, 4, 28, 40, 32, 2, 26, 60, 36, -18, 22, 6, 40);
    setTone(v, 3, 1, 11, 7, 0, 1, 0, 80, 0, 2, 0, 20, 40, 50, 40, 48, 36, 70, 55, 20, 12, 4, 18);
    setFx(v, 28, 45, 18, 55, 36, 22, 48, 16, 1, 55, 42, 32, 2.0f, 0.0f, 1.5f, 66);
    if (prog == 0) return;

    if (prog == 1) { // Ivory Hall
        offTone(v, 2); offTone(v, 3);
        setTone(v, 0, 1, 70, 0, 0, 1, 0, 58, 6, 2, 12, 2, 36, 20, 40, 2, 48, 55, 46, -6, 8, 0, 88);
        setTone(v, 1, 1, 72, 0, 2, 1, 0, 72, 0, 2, 0, 10, 40, 40, 36, 8, 40, 70, 50, 10, 0, 0, 54);
        setFx(v, 12, 20, 8, 22, 0, 0, 50, 0, 1, 62, 30, 40, 1.0f, 0, 2.0f, 58);
        v[0] = 74;
    } else if (prog == 2) { // Suitcase
        offTone(v, 2); offTone(v, 3);
        setTone(v, 0, 1, 71, 0, 0, 1, 8, 64, 22, 2, 22, 4, 32, 30, 36, 2, 34, 48, 40, -10, 18, 6, 86);
        setTone(v, 1, 1, 73, 0, -4, 1, 0, 48, 10, 2, 8, 6, 40, 20, 34, 4, 28, 40, 38, 14, 10, 0, 48);
        setFx(v, 22, 30, 12, 36, 28, 18, 40, 14, 0, 40, 35, 18, 3.0f, 1.0f, 0, 54);
        v[0] = 74;
    } else if (prog == 3) { // Drawbar
        offTone(v, 2); offTone(v, 3);
        setTone(v, 0, 1, 39, 0, 0, 1, 0, 78, 8, 2, 6, 6, 20, 70, 24, 4, 18, 85, 28, -12, 32, 10, 84);
        setTone(v, 1, 1, 40, 0, 3, 1, 0, 66, 4, 2, 0, 8, 24, 60, 26, 6, 20, 80, 30, 12, 24, 6, 62);
        setFx(v, 18, 28, 20, 40, 0, 0, 50, 0, 0, 28, 20, 12, 0, 0, 1.0f, 62);
        v[0] = 72;
    } else if (prog == 4) { // Finger Funk
        offTone(v, 2); offTone(v, 3);
        setTone(v, 0, 1, 35, -12, 0, 1, 28, 46, 32, 2, 36, 2, 36, 45, 22, 1, 32, 58, 20, -8, 20, 0, 90);
        setTone(v, 1, 1, 36, -12, 6, 1, 12, 38, 18, 1, 10, 2, 16, 0, 14, 1, 12, 0, 12, 16, 0, 0, 48);
        setFx(v, 8, 12, 6, 14, 22, 16, 30, 10, 0, 20, 20, 8, 2.0f, 0, 0, 40);
        v[0] = 78;
    } else if (prog == 5) { // Night Brass
        offTone(v, 3);
        setTone(v, 0, 1, 0, 0, 0, 1, 0, 52, 28, 2, 34, 18, 36, 55, 40, 16, 32, 72, 42, -14, 16, 8, 78);
        setTone(v, 1, 1, 4, 0, -6, 1, 0, 44, 16, 1, 18, 22, 40, 48, 44, 20, 36, 68, 48, 16, 12, 4, 52);
        setTone(v, 2, 1, 12, 12, 0, 0, 0, 60, 6, 2, 8, 28, 44, 60, 50, 30, 40, 80, 55, 0, 10, 6, 36);
        setFx(v, 16, 24, 10, 28, 0, 0, 50, 0, 1, 58, 36, 34, 1.0f, 0, 1.5f, 64);
        v[0] = 74;
    } else if (prog == 6) { // Film Choir
        setTone(v, 0, 1, 41, 0, 0, 1, 0, 58, 8, 2, 12, 30, 46, 70, 55, 42, 40, 82, 64, -16, 14, 6, 70);
        setTone(v, 1, 1, 43, 0, 4, 1, 0, 50, 4, 2, 6, 36, 50, 74, 60, 50, 44, 86, 70, 18, 12, 4, 58);
        setTone(v, 2, 1, 44, 12, 0, 0, 0, 64, 0, 2, 0, 40, 48, 60, 58, 36, 42, 78, 66, -4, 8, 0, 34);
        setTone(v, 3, 1, 42, -12, 0, 1, 0, 42, 0, 2, 0, 44, 50, 50, 62, 55, 48, 70, 72, 8, 6, 0, 28);
        setFx(v, 20, 36, 14, 40, 0, 0, 50, 0, 1, 70, 28, 46, 1.5f, 0, 1.0f, 70);
        v[0] = 72;
    } else if (prog == 7) { // Glass House
        setTone(v, 0, 1, 61, 0, 0, 1, 0, 74, 14, 2, 20, 2, 48, 20, 62, 2, 55, 40, 78, -12, 18, 8, 72);
        setTone(v, 1, 1, 63, 12, 0, 0, 0, 80, 8, 2, 10, 4, 50, 16, 64, 3, 58, 36, 80, 14, 14, 4, 46);
        setTone(v, 2, 1, 65, 0, 6, 1, 0, 68, 4, 2, 6, 8, 52, 24, 66, 6, 50, 48, 76, -6, 10, 0, 40);
        setTone(v, 3, 1, 12, -12, 0, 1, 0, 46, 0, 2, 0, 30, 46, 60, 58, 40, 42, 80, 68, 10, 8, 0, 30);
        setFx(v, 14, 22, 8, 24, 40, 26, 62, 18, 2, 64, 24, 36, 0, 0, 2.0f, 68);
        v[0] = 72;
    } else if (prog == 8) { // Slow String
        offTone(v, 2); offTone(v, 3);
        setTone(v, 0, 1, 13, 0, 0, 1, 0, 56, 10, 2, 16, 20, 44, 70, 55, 52, 40, 84, 68, -10, 16, 10, 82);
        setTone(v, 1, 1, 13, 0, 7, 1, 0, 48, 4, 2, 8, 28, 48, 68, 60, 58, 46, 80, 72, 12, 12, 6, 58);
        setFx(v, 24, 42, 16, 48, 0, 0, 50, 0, 1, 60, 34, 30, 2.0f, 0, 1.0f, 72);
        v[0] = 74;
    } else if (prog == 9) { // Digi Lead
        v[1] = 1; v[3] = 36; v[4] = 1;
        offTone(v, 1); offTone(v, 2); offTone(v, 3);
        setTone(v, 0, 1, 0, 0, 0, 1, 0, 40, 58, 2, 42, 2, 24, 30, 22, 1, 22, 48, 28, 0, 36, 18, 92);
        setFx(v, 12, 16, 8, 18, 32, 28, 55, 22, 0, 24, 20, 10, 0, 1.0f, 2.0f, 40);
        v[0] = 78;
    } else if (prog == 10) { // Wind Glass
        offTone(v, 3);
        setTone(v, 0, 1, 11, 0, 0, 1, 0, 70, 0, 2, 0, 16, 40, 60, 50, 28, 36, 78, 60, -8, 10, 4, 64);
        setTone(v, 1, 1, 61, 12, 0, 0, 0, 82, 10, 2, 14, 4, 46, 18, 60, 4, 40, 30, 70, 16, 12, 0, 48);
        setTone(v, 2, 1, 99, 0, 0, 1, 0, 54, 0, 1, 0, 10, 30, 40, 40, 20, 30, 60, 50, 0, 8, 0, 22);
        setFx(v, 18, 30, 10, 28, 48, 20, 70, 12, 1, 66, 22, 38, 0, 0, 2.0f, 74);
        v[0] = 72;
    } else if (prog == 11) { // Soundtrack
        setTone(v, 0, 1, 2, -12, 0, 1, 0, 40, 10, 2, 8, 10, 36, 50, 44, 8, 30, 70, 50, -16, 12, 4, 70);
        setTone(v, 1, 1, 12, 0, 5, 1, 0, 52, 6, 2, 12, 36, 48, 66, 58, 46, 42, 82, 66, 14, 14, 6, 56);
        setTone(v, 2, 1, 13, 12, 0, 0, 0, 60, 4, 2, 6, 24, 44, 60, 52, 34, 38, 76, 60, -6, 10, 0, 40);
        setTone(v, 3, 1, 65, 24, 0, 0, 0, 78, 8, 2, 16, 2, 50, 16, 64, 2, 48, 28, 74, 8, 8, 0, 28);
        setFx(v, 22, 36, 12, 36, 44, 24, 40, 14, 1, 72, 26, 42, 2.5f, 0, 1.5f, 70);
        v[0] = 70;
    } else if (prog == 12) { // Mute Pluck
        offTone(v, 2); offTone(v, 3);
        setTone(v, 0, 1, 59, 0, 0, 1, 6, 62, 20, 2, 28, 1, 28, 8, 22, 1, 24, 12, 18, -8, 0, 0, 88);
        setTone(v, 1, 1, 56, 12, 0, 0, 0, 74, 8, 2, 12, 1, 36, 6, 26, 1, 30, 8, 22, 12, 0, 0, 46);
        setFx(v, 8, 10, 4, 10, 18, 12, 60, 16, 0, 22, 30, 12, 0, 0, 1.0f, 48);
        v[0] = 78;
    } else if (prog == 13) { // Bell Pad
        offTone(v, 3);
        setTone(v, 0, 1, 12, 0, 0, 1, 0, 50, 6, 2, 10, 24, 46, 64, 56, 36, 40, 82, 64, -8, 14, 6, 68);
        setTone(v, 1, 1, 62, 12, 0, 0, 0, 76, 12, 2, 18, 3, 44, 20, 58, 4, 42, 36, 70, 12, 16, 4, 52);
        setTone(v, 2, 1, 66, 0, 4, 1, 0, 68, 4, 2, 6, 8, 40, 24, 50, 10, 36, 50, 62, -14, 8, 0, 34);
        setFx(v, 20, 32, 12, 34, 30, 16, 55, 10, 1, 58, 28, 32, 0, 0, 2.0f, 66);
        v[0] = 74;
    } else if (prog == 14) { // Soft Keys
        offTone(v, 2); offTone(v, 3);
        setTone(v, 0, 1, 72, 0, 0, 1, 0, 66, 4, 2, 8, 6, 36, 40, 36, 6, 34, 62, 42, -6, 8, 0, 84);
        setTone(v, 1, 1, 71, 0, -3, 1, 0, 54, 12, 2, 10, 4, 30, 28, 32, 4, 28, 50, 38, 10, 12, 4, 50);
        setFx(v, 14, 18, 8, 20, 0, 0, 50, 0, 0, 36, 24, 16, 1.0f, 0, 1.5f, 52);
        v[0] = 76;
    } else if (prog == 15) { // Unison Saw
        v[1] = 2;
        offTone(v, 2); offTone(v, 3);
        setTone(v, 0, 1, 2, 0, 0, 1, 0, 54, 22, 2, 24, 4, 32, 48, 36, 2, 28, 70, 32, -10, 26, 14, 86);
        setTone(v, 1, 1, 2, 0, 5, 1, 0, 48, 14, 2, 16, 6, 34, 44, 38, 3, 30, 66, 36, 12, 20, 8, 64);
        setFx(v, 16, 22, 10, 24, 0, 0, 50, 0, 0, 30, 24, 14, 1.0f, 0, 1.0f, 58);
        v[0] = 74;
    } else if (prog == 16) { // Bent: Crystal
        offTone(v, 1); offTone(v, 2); offTone(v, 3);
        setTone(v, 0, 1, 61, 0, 0, 1, 0, 78, 16, 2, 22, 2, 46, 18, 60, 2, 40, 30, 72, 0, 12, 6, 84);
        setFx(v, 18, 28, 10, 26, 24, 14, 70, 12, 2, 50, 20, 28, 0, 0, 2.0f, 60);
        setBend(v, 60, 0, 0, 0, 0, 0, 0, 1);
        v[0] = 76;
    } else if (prog == 17) { // Bent: Address
        offTone(v, 1); offTone(v, 2); offTone(v, 3);
        setTone(v, 0, 1, 35, -12, 0, 1, 0, 64, 24, 2, 22, 2, 30, 48, 28, 2, 26, 72, 28, 0, 0, 0, 92);
        setFx(v, 0, 0, 0, 0, 20, 18, 28, 12, 0, 18, 20, 8, 0, 0, 0, 40);
        setBend(v, 0, 0, 70, 0, 0, 0, 0, 1);
        v[0] = 78;
    } else if (prog == 18) { // Bent: Starved
        offTone(v, 2); offTone(v, 3);
        setTone(v, 0, 1, 2, 0, 0, 1, 0, 72, 48, 2, 30, 4, 28, 40, 30, 3, 24, 60, 28, -8, 18, 6, 80);
        setTone(v, 1, 1, 0, 12, 0, 0, 0, 66, 36, 2, 16, 4, 26, 30, 28, 2, 22, 50, 26, 10, 14, 4, 48);
        setFx(v, 10, 14, 6, 12, 0, 0, 50, 0, 0, 16, 30, 8, 0, 0, 1.0f, 48);
        setBend(v, 0, 0, 0, 0, 0, 80, 0, 1);
        v[0] = 74;
    } else if (prog == 19) { // Bent: Crossed
        offTone(v, 2); offTone(v, 3);
        setTone(v, 0, 1, 3, 0, 0, 1, 0, 58, 20, 2, 12, 6, 30, 40, 32, 4, 26, 64, 30, -12, 22, 8, 82);
        setTone(v, 1, 1, 9, 0, 4, 1, 0, 50, 10, 2, 8, 8, 32, 36, 34, 6, 28, 58, 34, 14, 16, 4, 56);
        setFx(v, 26, 40, 16, 32, 18, 12, 40, 8, 0, 24, 28, 12, 0, 0, 1.0f, 64);
        setBend(v, 0, 0, 0, 0, 75, 0, 0, 1);
        v[0] = 74;
    }
}

// Factory programs, re-centred (0.1.5). The voicings above put the loudest tone left and a quieter one
// right, so most programs leaned 1-4 dB left (Night Brass 4.4 dB). Each program's pans move by a
// measured trim (summed RMS of notes 48/60/72 at velocity 110, solved offline to within 0.2 dB),
// which keeps its spread and puts its centre in the middle. Negative trim moves the image right.
static const float kPanTrim[kBank1] = { 2, -3, -6, -3, -8, -13, -12, -6, -7, 0, -8, 1, -7, -8, -3, -3, 0, 0, -8, -9 };

inline void factoryParams(int prog, float* v)
{
    if (prog >= kBank1 && prog < kPrograms) {
        const Bank2Prog& b = bank2(prog - kBank1);
        zeroParams(v);
        for (int i = 0; i < kCommonN; ++i) v[i] = (float)b.common[i];
        for (int t = 0; t < kTones; ++t)
            for (int i = 0; i < kToneN; ++i) v[toneBase(t) + i] = (float)b.tone[t][i];
        for (int i = 0; i < kFxN; ++i) v[fxBase() + i] = b.fx[i];
        for (int i = 0; i < kBendN; ++i) v[bendBase() + i] = (float)b.bend[i];
        return;
    }
    factoryParamsRaw(prog, v);
    if (prog < 0 || prog >= kBank1) return;
    for (int t = 0; t < kTones; ++t) {
        float* s = v + toneBase(t);
        s[oPan] = clampf(s[oPan] - kPanTrim[prog], -50.0f, 50.0f);
    }
}

// -------------------------------------------------------------------------------------------------
// Sysex. Roland DT1, model 0x3A or 0x3D. One 384-byte patch image per slice.
// The map is the published 384-byte exclusive layout (common, effect, four 72-byte tones).
// JD-800 model 3A is accepted with the same layout. FXM, wave gain and pan are not in it.
// -------------------------------------------------------------------------------------------------

struct UserPatch {
    char name[25];
    float v[kParams];
    ToneEx ex[kTones];
};

inline int sySigned50(uint8_t b) { return (int)b - 50; }
inline int sySigned48(uint8_t b) { return (int)b - 48; }

inline bool rolandChecksum(const uint8_t* addr, const uint8_t* data, int n, uint8_t cs)
{
    int sum = (int)addr[0] + (int)addr[1] + (int)addr[2];
    for (int i = 0; i < n; ++i) sum += (int)data[i];
    const uint8_t expect = (uint8_t)((128 - (sum & 127)) & 127);
    return cs == expect;
}

inline void parseToneBytes(const uint8_t* t, float* s, ToneEx& ex)
{
    const int src = t[0x0E] & 127;
    const int wave = ((t[0x0F] & 1) << 7) | (t[0x10] & 127);
    const bool on = src == 0 && wave >= 0 && wave < kWaves;
    s[oOn] = on ? 1.0f : 0.0f;
    s[oWave] = (float)(on ? wave : 0);
    s[oCoarse] = (float)clampi(sySigned48(t[0x11]), -48, 48);
    s[oFine] = (float)clampi(sySigned50(t[0x12]), -50, 50);
    s[oGain] = 1; // 0 dB, not in this map
    s[oFxm] = 0;
    s[oMode] = (float)clampi(t[0x24] & 127, 0, 2);
    s[oCut] = (float)clampi(t[0x25] & 127, 0, 100);
    s[oReso] = (float)clampi(t[0x26] & 127, 0, 100);
    s[oFenv] = (float)clampi(sySigned50(t[0x2B]), -50, 50);
    s[oFAtk] = (float)clampi(t[0x2F] & 127, 0, 100);
    s[oFDec] = (float)clampi(t[0x31] & 127, 0, 100);
    s[oFSus] = (float)clampi(t[0x34] & 127, 0, 100);
    s[oFRel] = (float)clampi(t[0x35] & 127, 0, 100);
    s[oAtk] = (float)clampi(t[0x41] & 127, 0, 100);
    s[oDec] = (float)clampi(t[0x43] & 127, 0, 100);
    s[oSus] = (float)clampi(t[0x46] & 127, 0, 100);
    s[oRel] = (float)clampi(t[0x47] & 127, 0, 100);
    s[oPan] = 0;
    s[oLfo] = (float)clampi(t[0x02] & 127, 0, 100);
    s[oVib] = (float)clampi(sySigned50(t[0x17]), -50, 50);
    s[oLevel] = (float)clampi(t[0x3A] & 127, 0, 100);

    ex = ToneEx();
    ex.velCurve = clampi(t[0x00] & 127, 0, 3);
    ex.lfoWave = clampi(t[0x05] & 127, 0, 4);
    ex.hold = (t[0x01] & 127) != 0;
    ex.pitchL0 = (float)clampi(sySigned50(t[0x1E]), -50, 50);
    ex.pitchT1 = (float)clampi(t[0x1F] & 127, 0, 100);
    ex.pitchL1 = (float)clampi(sySigned50(t[0x20]), -50, 50);
    ex.pitchT2 = (float)clampi(t[0x21] & 127, 0, 100);
    ex.pitchT3 = (float)clampi(t[0x22] & 127, 0, 100);
    ex.pitchL2 = (float)clampi(sySigned50(t[0x23]), -50, 50);
    // Key follow is 0..28 for about -100%..+150%. 10 reads as none. Our reading.
    ex.filtKF = clampf(((int)(t[0x27] & 127) - 10) * 0.1f, -1.0f, 1.5f);
    ex.filtLfo = (float)clampi(sySigned50(t[0x2A]), -50, 50);
    ex.fVel = (float)clampi(sySigned50(t[0x2C]), -50, 50);
    ex.biasDir = clampi(t[0x37] & 127, 0, 2);
    ex.biasPoint = clampi(t[0x38] & 127, 0, 127);
    ex.biasLevel = clampf((float)((int)(t[0x39] & 127) - 10), -10.0f, 10.0f);
    ex.ampLfo = (float)clampi(sySigned50(t[0x3D]), -50, 50);
    ex.ampVel = (float)clampi(sySigned50(t[0x3E]), -50, 50);
}

inline void parsePatchImage(const uint8_t* c, UserPatch& u)
{
    std::memset(u.name, 0, sizeof u.name);
    int w = 0;
    for (int i = 0; i < 16 && w < 24; ++i) {
        const unsigned char ch = c[i];
        if (ch == 0) break;
        if (ch >= 32 && ch < 127) u.name[w++] = (char)ch;
    }
    while (w > 0 && u.name[w - 1] == ' ') u.name[--w] = 0;
    if (w == 0) std::memcpy(u.name, "User Patch", 11);

    zeroParams(u.v);
    for (int t = 0; t < kTones; ++t) parseToneBytes(c + 96 + t * 72, u.v + toneBase(t), u.ex[t]);

    u.v[0] = (float)clampi(c[0x10] & 127, 0, 100);
    u.v[5] = (float)clampi(c[0x1A] & 127, 0, 12);
    u.v[6] = (float)clampi(c[0x19] & 127, 0, 48);
    const int solo = c[0x1C] & 127;
    u.v[1] = (float)(solo >= 2 ? 2 : (solo == 1 ? 1 : 0));
    u.v[4] = (c[0x1E] & 127) ? 1.0f : 0.0f;
    u.v[3] = (float)clampi(c[0x20] & 127, 0, 100);
    auto eqDb = [](uint8_t b) { return clampf(((int)(b & 127) - 15) * (12.0f / 15.0f), -12.0f, 12.0f); };
    u.v[fxBase() + 12] = eqDb(c[0x24]);
    u.v[fxBase() + 13] = eqDb(c[0x27]);
    u.v[fxBase() + 14] = eqDb(c[0x29]);

    const uint8_t* e = c + 0x32;
    u.v[fxBase() + 0] = (float)clampi(e[0x22] & 127, 0, 100);
    u.v[fxBase() + 1] = (float)clampi(e[0x23] & 127, 0, 100);
    u.v[fxBase() + 2] = (float)clampi(e[0x25] & 127, 0, 100);
    u.v[fxBase() + 3] = (float)clampi(e[0x26] & 127, 0, 100);
    u.v[fxBase() + 4] = (float)clampi(e[0x1B] & 127, 0, 100);
    u.v[fxBase() + 5] = (float)clampi(e[0x21] & 127, 0, 100);
    u.v[fxBase() + 7] = (float)clampi(e[0x1C] & 127, 0, 100);
    u.v[fxBase() + 8] = (float)clampi(e[0x27] & 127, 0, 3);
    u.v[fxBase() + 9] = (float)clampi(e[0x2B] & 127, 0, 100);
    u.v[fxBase() + 10] = (float)clampi(e[0x2A] & 127, 0, 100);
    u.v[fxBase() + 11] = (float)clampi(e[0x2C] & 127, 0, 100);

    static const int lo[4] = { 0x11, 0x13, 0x15, 0x17 };
    static const int hi[4] = { 0x12, 0x14, 0x16, 0x18 };
    for (int t = 0; t < kTones; ++t) {
        int a = c[lo[t]] & 127;
        int b = c[hi[t]] & 127;
        if (a == 0 && b == 0) { a = 0; b = 127; }
        if (b < a) { const int s = a; a = b; b = s; }
        u.ex[t].keyLo = a;
        u.ex[t].keyHi = b;
    }
}

// Walk a byte blob. Each valid DT1 of model 3A/3D with a 384-byte (or multiple) body becomes a patch.
inline void parseSysex(const uint8_t* b, int n, std::vector<UserPatch>& out, int limit)
{
    if (!b || n < 12 || (int)out.size() >= limit) return;
    for (int i = 0; i < n && (int)out.size() < limit; ++i) {
        if (b[i] != 0xF0) continue;
        int end = i + 1;
        while (end < n && b[end] != 0xF7) ++end;
        if (end >= n) break;
        const int L = end - i + 1;
        const uint8_t* m = b + i;
        i = end;
        if (L < 10 || m[1] != 0x41 || m[4] != 0x12) continue;
        if (m[3] != 0x3A && m[3] != 0x3D) continue;
        const int dataN = L - 10;
        if (dataN < 384) continue;
        const uint8_t* addr = m + 5;
        const uint8_t* data = m + 8;
        bool seven = true;
        for (int k = 0; k < dataN; ++k) if (data[k] > 127) seven = false;
        if (!seven || !rolandChecksum(addr, data, dataN, m[L - 2])) continue;
        int count = dataN / 384;
        if (dataN % 384 != 0) count = 1;
        for (int p = 0; p < count && (int)out.size() < limit; ++p) {
            UserPatch u;
            parsePatchImage(data + p * 384, u);
            out.push_back(u);
        }
    }
}

} // namespace pal

#endif
