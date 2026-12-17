// bank_meter.cpp - loudness, lean and peaks of every factory program (used by make_bank.py --measure).
//
//   bank_meter             one tab-separated line per program: number, name, lean dB (left minus right),
//                          loudness (K-weighted, loudest 400 ms per note, averaged), peak of a loud four-note
//                          chord, level 7 s after release, peak of one note
//   bank_meter <folder>    also writes each phrase (3 notes, then the chord) as <folder>/NN.f32, stereo, 44.1 kHz
// SPDX-License-Identifier: MIT
#include "pal_engine.h"

#include <cstdio>
#include <memory>
#include <string>

static const int SR = 44100;
static std::unique_ptr<pal::Engine> eng;

struct Buf { std::vector<float> l, r; };

static void run(Buf& b, double sec)
{
    int n = (int)(sec * SR);
    while (n > 0) {
        const int k = std::min(n, 128);
        float l[128], r[128];
        eng->process(l, r, k);
        b.l.insert(b.l.end(), l, l + k);
        b.r.insert(b.r.end(), r, r + k);
        n -= k;
    }
}

static std::vector<float> kWeight(const std::vector<float>& x)
{
    mpc::dsp::Biquad shelf, low;
    shelf.setCoeffs(mpc::dsp::BiquadCoeffs::highShelf(SR, 1682.0f, 0.707f, 4.0f));
    // the low cut as two one-pole stages near 38 Hz
    const float a = std::exp(-6.2831853f * 38.0f / (float)SR);
    float x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    std::vector<float> y(x.size());
    for (size_t i = 0; i < x.size(); ++i) {
        const float s = shelf.process(x[i]);
        y1 = a * (y1 + s - x1); x1 = s;
        y2 = a * (y2 + y1 - x2); x2 = y1;
        y[i] = y2;
    }
    return y;
}

static double rms(const std::vector<float>& x)
{
    double s = 0;
    for (float v : x) s += (double)v * v;
    return std::sqrt(s / (double)std::max<size_t>(1, x.size()));
}

static float peak(const Buf& b)
{
    float p = 0;
    for (float v : b.l) p = std::max(p, std::fabs(v));
    for (float v : b.r) p = std::max(p, std::fabs(v));
    return p;
}

static void dump(FILE* o, const Buf& b)
{
    for (size_t i = 0; i < b.l.size(); ++i) { std::fwrite(&b.l[i], 4, 1, o); std::fwrite(&b.r[i], 4, 1, o); }
}

int main(int argc, char** argv)
{
    static pal::WaveBank bank;
    bank.build("");
    eng.reset(new pal::Engine());
    eng->setBank(&bank);
    eng->prepare(SR);
    for (int p = 0; p < pal::kPrograms; ++p) {
        float v[pal::kParams];
        pal::factoryParams(p, v);
        const pal::Patch patch = pal::patchFrom(v, nullptr);
        const std::string name = pal::factoryName(p);
        bool bass = false;                                  // basses are judged where they are played
        for (const char* k : { "Bass", "Low", "808", "Reese", "Amapiano", "Acid", "Funk", "Address" })
            if (name.find(k) != std::string::npos) bass = true;
        static const int hi[3] = { 48, 60, 72 }, lo[3] = { 36, 43, 48 };
        const int* nt = bass ? lo : hi;
        Buf ph;
        float one = 0;
        for (int k = 0; k < 3; ++k) {
            eng->setPatch(patch);
            eng->reset();
            Buf b;
            eng->noteOn(nt[k], 110);
            run(b, 1.6);
            eng->noteOff(nt[k]);
            run(b, 0.8);
            one = std::max(one, peak(b));
            ph.l.insert(ph.l.end(), b.l.begin(), b.l.end());
            ph.r.insert(ph.r.end(), b.r.begin(), b.r.end());
        }
        const double lean = 20 * std::log10(rms(ph.l) / std::max(1e-9, rms(ph.r)));
        const auto kl = kWeight(ph.l), kr = kWeight(ph.r);
        const size_t nl = kl.size() / 3, w = (size_t)(0.4 * SR);
        double sum = 0;
        for (size_t k = 0; k < 3; ++k) {
            double best = 0;
            for (size_t at = k * nl; at + w <= (k + 1) * nl; at += w / 4) {
                double s = 0;
                for (size_t i = at; i < at + w; ++i) s += (double)kl[i] * kl[i] + (double)kr[i] * kr[i];
                best = std::max(best, s / (double)w);
            }
            sum += best / 3;
        }
        eng->setPatch(patch);
        eng->reset();
        Buf c;
        static const int ch[4] = { 0, 4, 7, 12 };
        const int root = bass ? 36 : 60;
        for (int k : ch) eng->noteOn(root + k, 127);
        run(c, 1.5);
        const float cp = peak(c);
        for (int k : ch) eng->noteOff(root + k);
        run(c, 7.0);
        Buf t;
        run(t, 0.5);
        const double tail = std::max(rms(t.l), rms(t.r));
        std::printf("%d\t%s\t%.2f\t%.2f\t%.3f\t%.1f\t%.3f\n", p + 1, name.c_str(), lean,
                    10 * std::log10(sum + 1e-12), (double)cp, 20 * std::log10(tail + 1e-9), (double)one);
        if (argc > 1) {
            char f[16];
            std::snprintf(f, sizeof f, "/%02d.f32", p + 1);
            if (FILE* o = std::fopen((std::string(argv[1]) + f).c_str(), "wb")) {
                dump(o, ph);
                dump(o, c);
                std::fclose(o);
            }
        }
    }
    return eng->bad() ? 1 : 0;
}
