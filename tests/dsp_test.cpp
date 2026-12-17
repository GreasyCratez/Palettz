// dsp_test.cpp - Palettz: bend identity, every factory program, filter, sysex, a short fuzz.
// SPDX-License-Identifier: MIT

#include "pal_engine.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

static int gFail = 0;

static void check(bool ok, const char* what)
{
    if (ok) std::printf("  ok  %s\n", what);
    else { std::printf("  FAIL %s\n", what); ++gFail; }
}

static pal::WaveBank& bank()
{
    static pal::WaveBank b;
    static bool once = false;
    if (!once) { b.build(""); once = true; }
    return b;
}

static void render(pal::Engine& e, const pal::Patch& p, std::vector<float>& L, std::vector<float>& R, int note, int onFrames, int offFrames)
{
    L.assign((size_t)(onFrames + offFrames), 0.0f);
    R.assign((size_t)(onFrames + offFrames), 0.0f);
    e.setPatch(p);
    e.reset();
    e.setBend(0);
    e.setMod(0);
    e.setMidiVol(1);
    e.noteOn(note, 108);
    int done = 0;
    while (done < onFrames) {
        const int n = std::min(64, onFrames - done);
        e.process(L.data() + done, R.data() + done, n);
        done += n;
    }
    e.noteOff(note);
    while (done < onFrames + offFrames) {
        const int n = std::min(64, onFrames + offFrames - done);
        e.process(L.data() + done, R.data() + done, n);
        done += n;
    }
}

static bool finiteBuf(const std::vector<float>& a)
{
    for (float s : a) if (!std::isfinite(s)) return false;
    return true;
}

static float peak(const std::vector<float>& a)
{
    float m = 0;
    for (float s : a) m = std::max(m, std::fabs(s));
    return m;
}

static float rms(const std::vector<float>& a)
{
    double s = 0;
    for (float x : a) s += (double)x * (double)x;
    return (float)std::sqrt(s / (double)a.size());
}

static float bright(const std::vector<float>& a)
{
    double s = 0;
    for (size_t i = 1; i < a.size(); ++i) {
        const double d = (double)a[i] - (double)a[i - 1];
        s += d * d;
    }
    return (float)std::sqrt(s / (double)a.size());
}

static bool same(const std::vector<float>& a, const std::vector<float>& b)
{
    if (a.size() != b.size()) return false;
    return std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}

static pal::Patch prog(int i)
{
    float v[pal::kParams];
    pal::factoryParams(i, v);
    return pal::patchFrom(v, nullptr);
}

static void fullBend(pal::Patch& p, bool on, float knob, int dac)
{
    p.bend.on = on;
    p.bend.clock = p.bend.bits = p.bend.addr = p.bend.leak = p.bend.xmod = p.bend.starve = knob;
    p.bend.dac = dac;
}

int main()
{
    const int sr = 44100;
    const int hold = (int)(0.70 * sr);
    const int tail = (int)(0.25 * sr);
    auto eng = std::unique_ptr<pal::Engine>(new pal::Engine());
    eng->setBank(&bank());
    eng->prepare(sr);

    std::vector<float> A, B, C, D, E, F;
    pal::Patch stock = prog(0);
    pal::Patch knobs = stock;
    fullBend(knobs, false, 1.0f, 2);
    pal::Patch zero = stock;
    fullBend(zero, true, 0.0f, 0);
    render(*eng, stock, A, B, 60, hold, tail);
    render(*eng, knobs, C, D, 60, hold, tail);
    render(*eng, zero, E, F, 60, hold, tail);
    check(same(A, C) && same(B, D), "Bend off, knobs at full, matches Bend off at zero");
    check(same(A, E) && same(B, F), "Bend on, every knob at zero, matches stock");
    check(!eng->bad() && finiteBuf(A) && finiteBuf(B), "stock render is finite");

    pal::Patch hot = stock;
    fullBend(hot, true, 1.0f, 2);
    render(*eng, hot, C, D, 60, hold, tail);
    check(finiteBuf(C) && finiteBuf(D) && !eng->bad(), "full bend is finite");
    check(peak(C) < 1.05f && peak(D) < 1.05f, "full bend stays inside the soft clip");
    check(!same(A, C), "full bend changes the sound");

    char msg[96];
    for (int i = 0; i < pal::kPrograms; ++i) {
        render(*eng, prog(i), A, B, 60, hold, tail);
        const float pL = peak(A), pR = peak(B), rL = rms(A), rR = rms(B);
        std::snprintf(msg, sizeof msg, "program %02d %-16s  peak %.3f/%.3f  rms %.3f/%.3f",
                      i, pal::factoryName(i), (double)pL, (double)pR, (double)rL, (double)rR);
        check(finiteBuf(A) && finiteBuf(B) && !eng->bad() && rL > 0.008f && rR > 0.008f && pL < 0.95f && pR < 0.95f, msg);
    }

    pal::Patch dull = prog(0);
    pal::Patch open = dull;
    for (int t = 0; t < 4; ++t) {
        dull.tone[t].on = (t == 0);
        open.tone[t].on = (t == 0);
        dull.tone[t].cut = 8;
        open.tone[t].cut = 92;
        dull.tone[t].fenv = open.tone[t].fenv = 0;
        dull.tone[t].wave = open.tone[t].wave = 0;
        dull.tone[t].atk = open.tone[t].atk = 0;
        dull.tone[t].level = open.tone[t].level = 90;
    }
    dull.fx.choLevel = open.fx.choLevel = 0;
    dull.fx.dlyLevel = open.fx.dlyLevel = 0;
    dull.fx.revLevel = open.fx.revLevel = 0;
    dull.fx.eqLow = dull.fx.eqMid = dull.fx.eqHigh = 0;
    open.fx.eqLow = open.fx.eqMid = open.fx.eqHigh = 0;
    dull.fx.width = open.fx.width = 50;
    render(*eng, dull, A, B, 60, hold, 0);
    render(*eng, open, C, D, 60, hold, 0);
    check(bright(C) > bright(A) * 1.4f, "open filter is brighter than a closed one");

    pal::Patch plain = dull;
    pal::Patch chopped = dull;
    plain.tone[0].fxm = 0;
    chopped.tone[0].fxm = 85;
    render(*eng, plain, A, B, 60, (int)(0.4 * sr), 0);
    render(*eng, chopped, C, D, 60, (int)(0.4 * sr), 0);
    check(!same(A, C), "FXM changes the tone");

    pal::Patch saw = plain;
    pal::Patch sine = plain;
    saw.tone[0].wave = 2;
    sine.tone[0].wave = 11;
    render(*eng, saw, A, B, 60, (int)(0.3 * sr), 0);
    render(*eng, sine, C, D, 60, (int)(0.3 * sr), 0);
    check(!same(A, C), "wave index changes the tone");

    std::vector<uint8_t> img(384, 0);
    const char* nm = "Crystal Pad";
    std::memcpy(img.data(), nm, std::strlen(nm));
    img[0x10] = 90;
    img[0x1A] = 2;
    img[0x19] = 2;
    img[0x24] = 15; // EQ flat. 0 would read as -12 dB.
    img[0x27] = 15;
    img[0x29] = 15;
    uint8_t* tone = img.data() + 96;
    tone[0x02] = 20;
    tone[0x10] = 5;
    tone[0x11] = 48;
    tone[0x12] = 50;
    tone[0x17] = 50;
    tone[0x1E] = 50;
    tone[0x20] = 50;
    tone[0x23] = 50;
    tone[0x24] = 2;
    tone[0x25] = 80;
    tone[0x26] = 15;
    tone[0x27] = 10; // key follow center
    tone[0x2A] = 50;
    tone[0x2B] = 50;
    tone[0x38] = 60;
    tone[0x39] = 10; // bias center. 0 would read as -10 dB per octave.
    tone[0x3A] = 77;
    tone[0x3D] = 50;
    tone[0x3E] = 50;
    tone[0x41] = 10;
    tone[0x46] = 60;
    tone[0x47] = 40;
    std::vector<uint8_t> dump;
    dump.push_back(0xF0);
    dump.push_back(0x41);
    dump.push_back(0x10);
    dump.push_back(0x3D);
    dump.push_back(0x12);
    dump.push_back(0);
    dump.push_back(0);
    dump.push_back(0);
    dump.insert(dump.end(), img.begin(), img.end());
    int sum = 0;
    for (size_t i = 5; i < dump.size(); ++i) sum += dump[i];
    dump.push_back((uint8_t)((128 - (sum & 127)) & 127));
    dump.push_back(0xF7);
    std::vector<pal::UserPatch> users;
    pal::parseSysex(dump.data(), (int)dump.size(), users, 4);
    check(users.size() == 1, "one sysex patch");
    if (!users.empty()) {
        check(std::strcmp(users[0].name, "Crystal Pad") == 0, "sysex name");
        check(std::fabs(users[0].v[pal::toneBase(0) + pal::oCut] - 80.0f) < 0.1f, "sysex cutoff");
        check(std::fabs(users[0].v[pal::toneBase(0) + pal::oLevel] - 77.0f) < 0.1f, "sysex level");
        check(std::fabs(users[0].v[pal::toneBase(0) + pal::oFxm]) < 0.1f, "sysex leaves FXM at zero");
        pal::Patch sp = pal::patchFrom(users[0].v, users[0].ex);
        render(*eng, sp, A, B, 60, (int)(0.4 * sr), 0);
        check(rms(A) > 0.005f && finiteBuf(A) && !eng->bad(), "sysex patch makes a sound");
    }
    dump[20] ^= 0x01;
    users.clear();
    pal::parseSysex(dump.data(), (int)dump.size(), users, 4);
    check(users.empty(), "bad checksum is ignored");

    pal::Patch fuzz = stock;
    uint32_t rng = 0xC0FFEEu;
    bool fuzzOk = true;
    float fuzzPeak = 0;
    for (int block = 0; block < 180; ++block) {
        rng = rng * 1664525u + 1013904223u;
        auto uni = [&](float a, float b) { rng = rng * 1664525u + 1013904223u; return a + (b - a) * ((rng >> 8) & 255) / 255.0f; };
        fuzz.level = uni(40, 90);
        for (int t = 0; t < 4; ++t) {
            fuzz.tone[t].on = ((rng >> (t + 4)) & 3) != 0;
            fuzz.tone[t].wave = (int)uni(0, 107);
            fuzz.tone[t].cut = uni(0, 100);
            fuzz.tone[t].reso = uni(0, 100);
            fuzz.tone[t].fenv = uni(-50, 50);
            fuzz.tone[t].level = uni(0, 100);
            fuzz.tone[t].fxm = uni(0, 100);
            fuzz.tone[t].pan = uni(-40, 40);
            fuzz.tone[t].mode = (int)uni(0, 2.9f);
        }
        fuzz.fx.choLevel = uni(0, 80);
        fuzz.fx.dlyLevel = uni(0, 60);
        fuzz.fx.revLevel = uni(0, 70);
        fuzz.fx.revType = (int)uni(0, 3.9f);
        fuzz.bend.on = (rng & 4) != 0;
        fuzz.bend.clock = uni(0, 1);
        fuzz.bend.bits = uni(0, 1);
        fuzz.bend.addr = uni(0, 1);
        fuzz.bend.leak = uni(0, 1);
        fuzz.bend.xmod = uni(0, 1);
        fuzz.bend.starve = uni(0, 1);
        fuzz.bend.dac = (int)uni(0, 2.9f);
        eng->setPatch(fuzz);
        if ((block % 30) == 0) eng->noteOn(48 + (int)(rng % 24), 90 + (int)(rng % 30));
        if ((block % 30) == 20) eng->noteOff(48);
        float l[128], r[128];
        eng->process(l, r, 128);
        for (int i = 0; i < 128; ++i) {
            if (!std::isfinite(l[i]) || !std::isfinite(r[i])) fuzzOk = false;
            fuzzPeak = std::max(fuzzPeak, std::max(std::fabs(l[i]), std::fabs(r[i])));
        }
    }
    std::snprintf(msg, sizeof msg, "fuzz peak %.3f", (double)fuzzPeak);
    check(fuzzOk && !eng->bad() && fuzzPeak < 1.05f, msg);

    if (gFail) { std::printf("%d FAILED\n", gFail); return 1; }
    std::printf("ALL PASS\n");
    return 0;
}
