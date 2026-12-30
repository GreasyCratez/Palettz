// pal_engine.h - Palettz voice engine.
//
// Signal flow, per active partial (one tone of one note):
//   wave (wavetable mip, or PCM) -> FXM chop -> bit bend -> TVF (24 dB LPF is two SVFs)
//   -> amp envelope -> pan -> mix
// Then, on the mix: chorus -> delay -> reverb -> 3-band EQ -> width -> clock hold -> DAC word
// -> level -> soft clip.
//
// Pitch, filter coefficients and the FXM rate are refreshed every 8 samples (one exp2 / one tan),
// never per sample. A bend runs only when Bend is on AND that knob is up, so Bend off is the
// stock path with the knob values unread.

#ifndef PAL_ENGINE_H
#define PAL_ENGINE_H

#include "pal_waves.h"
#include "dsp/biquad.h"
#include "dsp/svf.h"
#include "dsp/math.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace pal {

static const int kVoices = 24;
static const float kBus = 0.72f;

inline float envSec(float t)
{
    t = clampf(t, 0.0f, 100.0f);
    return 0.004f * std::exp2((t / 100.0f) * 11.0f);
}

struct Voice {
    bool active = false;
    bool held = false;
    int note = 60;
    int tone = 0;
    int vel = 100;
    int stage = 0, fstage = 0, pstage = 0;
    int mip = 0;
    int tick = 0;
    float env = 0, fenv = 0, pitchEnv = 0, glide = 60, age = 0;
    float hz = 440, hz2 = 440, lfo = 0, lfoPh = 0, lfoInc = 0, fxmPh = 0, fxmInc = 0;
    float sh = 0, ampVel = 1, cutHz = 1000;
    double pos = 0, pos2 = 0;
    uint32_t rng = 1;
    mpc::dsp::SVF svf1, svf2;
    // What the last pitch, filter and bias results were computed from (NaN = nothing yet), so an
    // unchanged input skips the exp2 / tan / pow. Same input, same bits.
    float semiKey = NAN, fcKey = NAN, resKey = NAN, biasKey = NAN, biasGain = 1;
    int modeKey = -1;
};

class Engine {
public:
    Engine()
    {
        choL_.assign(8192, 0.0f);
        choR_.assign(8192, 0.0f);
        dlyL_.assign(131072, 0.0f);
        dlyR_.assign(131072, 0.0f);
        prepare(44100.0);
        reset();
    }

    void setBank(const WaveBank* b) { bank_ = b; }
    bool bad() const { return bad_; }

    void prepare(double sr)
    {
        if (sr < 8000.0) sr = 8000.0;
        if (sr > 96000.0) sr = 96000.0;
        sr_ = sr;
        for (auto& v : voice_) { v.svf1.setSampleRate(sr); v.svf2.setSampleRate(sr); v.fcKey = NAN; }
        for (auto& c : tc_) c = ToneCache();
        eqKey_[0] = NAN;
        const float sc = (float)(sr / 44100.0);
        static const int baseL[4] = { 1557, 1617, 1491, 1422 };
        static const int baseR[4] = { 1613, 1681, 1543, 1463 };
        for (int i = 0; i < 4; ++i) {
            combNL_[i] = clampi((int)(baseL[i] * sc), 32, 3990);
            combNR_[i] = clampi((int)(baseR[i] * sc), 32, 3990);
        }
        apNL_[0] = clampi((int)(225 * sc), 16, 1000);
        apNL_[1] = clampi((int)(341 * sc), 16, 1000);
        apNR_[0] = clampi((int)(241 * sc), 16, 1000);
        apNR_[1] = clampi((int)(367 * sc), 16, 1000);
    }

    void reset()
    {
        for (auto& v : voice_) v = Voice();
        std::memset(combL_, 0, sizeof combL_);
        std::memset(combR_, 0, sizeof combR_);
        std::memset(apL_, 0, sizeof apL_);
        std::memset(apR_, 0, sizeof apR_);
        std::fill(choL_.begin(), choL_.end(), 0.0f);
        std::fill(choR_.begin(), choR_.end(), 0.0f);
        std::fill(dlyL_.begin(), dlyL_.end(), 0.0f);
        std::fill(dlyR_.begin(), dlyR_.end(), 0.0f);
        for (int i = 0; i < 4; ++i) { combIL_[i] = combIR_[i] = 0; combLowL_[i] = combLowR_[i] = 0; }
        apIL_[0] = apIL_[1] = apIR_[0] = apIR_[1] = 0;
        choW_ = dlyW_ = 0;
        choPh_ = 0;
        fbL_ = fbR_ = 0;
        gate_ = 0;
        holdL_ = holdR_ = 0;
        holdCount_ = 0;
        for (auto& q : eqL_) q.reset();
        for (auto& q : eqR_) q.reset();
        sustain_ = false;
        bend_ = 0;
        mod_ = 0;
        midiVol_ = 1;
        lastNote_ = 60;
        levelInit_ = true;
        bad_ = false;
    }

    void setPatch(const Patch& p) { patch_ = p; }
    void setBend(float n) { bend_ = clampf(n, -1.0f, 1.0f); }
    void setMod(float m) { mod_ = clampf(m, 0.0f, 1.0f); }
    void setMidiVol(float m) { midiVol_ = clampf(m, 0.0f, 1.0f); }

    void setSustain(bool on)
    {
        if (sustain_ && !on) {
            for (auto& v : voice_) if (v.active && !v.held) release(v);
        }
        sustain_ = on;
    }

    void allOff()
    {
        sustain_ = false;
        for (auto& v : voice_) if (v.active) { v.held = false; release(v); }
    }

    void noteOn(int note, int vel)
    {
        if (vel <= 0) { noteOff(note); return; }
        note = clampi(note, 0, 127);
        if (patch_.key == 0) {
            for (int t = 0; t < kTones; ++t) {
                if (!patch_.tone[t].on) continue;
                if (note < patch_.ex[t].keyLo || note > patch_.ex[t].keyHi) continue;
                Voice* v = nullptr;
                for (auto& c : voice_) if (c.active && c.note == note && c.tone == t) { v = &c; break; }
                if (!v) v = alloc();
                start(*v, note, t, vel, false);
            }
        } else {
            for (int t = 0; t < kTones; ++t) {
                if (!patch_.tone[t].on) continue;
                if (note < patch_.ex[t].keyLo || note > patch_.ex[t].keyHi) continue;
                Voice* v = nullptr;
                for (auto& c : voice_) if (c.active && c.tone == t && c.stage < 3) { v = &c; break; }
                if (!v) v = alloc();
                start(*v, note, t, vel, true);
            }
            for (auto& v : voice_) if (v.active && v.held && v.note != note) {
                v.held = false;
                if (!sustain_) release(v);
            }
        }
    }

    void noteOff(int note)
    {
        for (auto& v : voice_) if (v.active && v.held && v.note == note) {
            if (patch_.ex[v.tone].hold) continue;
            v.held = false;
            if (!sustain_) release(v);
        }
    }

    void process(float* left, float* right, int frames)
    {
        if (!left || !right || frames <= 0) return;
        const Patch& p = patch_;
        const float dt = 1.0f / (float)sr_;
        const bool bend = p.bend.on;
        const float clock = (bend && p.bend.clock > 0.0f) ? p.bend.clock : 0.0f;
        const float bits = (bend && p.bend.bits > 0.0f) ? p.bend.bits : 0.0f;
        const float addr = (bend && p.bend.addr > 0.0f) ? p.bend.addr : 0.0f;
        const float leak = (bend && p.bend.leak > 0.0f) ? p.bend.leak : 0.0f;
        const float xmod = (bend && p.bend.xmod > 0.0f) ? p.bend.xmod : 0.0f;
        const float starve = (bend && p.bend.starve > 0.0f) ? p.bend.starve : 0.0f;
        const int dac = (bend && p.bend.dac > 0) ? p.bend.dac : 0;
        const float bitSteps = (bits > 0.0f) ? std::exp2(16.0f - bits * 12.0f) : 0.0f;
        const float clockScale = (clock > 0.0f) ? (1.0f - clock * 0.72f) : 1.0f;
        const float floor = (leak > 0.0f) ? leak * 0.16f : 0.0f;
        const float bendSemi = (bend_ >= 0.0f) ? bend_ * (float)p.bendUp : bend_ * (float)p.bendDn;
        const bool glide = p.portaOn && p.porta > 0.5f;
        float portaStep = 0.0f;
        if (glide) {
            const float sec = 0.008f * std::exp2((p.porta / 100.0f) * 8.0f);
            portaStep = 1.0f / (sec * (float)sr_);
        }
        const float levelT = (p.level / 100.0f) * midiVol_;
        if (levelInit_) { levelSm_ = levelT; levelInit_ = false; }

        const bool choOn = p.fx.choLevel > 0.5f;
        const bool dlyOn = p.fx.dlyLevel > 0.5f;
        const bool revOn = p.fx.revLevel > 0.5f;
        const bool eqOn = std::fabs(p.fx.eqLow) > 0.05f || std::fabs(p.fx.eqMid) > 0.05f || std::fabs(p.fx.eqHigh) > 0.05f;
        if (eqOn) updateEq(p);
        const float choSend = p.fx.choLevel / 100.0f;
        const float dlySend = p.fx.dlyLevel / 100.0f;
        const float revSend = p.fx.revLevel / 100.0f;
        const float sideGain = 1.0f + (p.fx.width - 50.0f) / 50.0f;
        const int choMask = 8191;
        const int dlyMask = 131071;
        float revFb = 0.30f + 0.58f * (p.fx.revTime / 100.0f);
        if (p.fx.revType == 1) revFb += 0.06f;
        if (p.fx.revType == 2) revFb -= 0.05f;
        if (revFb > 0.92f) revFb = 0.92f;
        const float revDamp = 0.15f + 0.78f * (p.fx.revDamp / 100.0f);
        const float dlySec = 0.02f + (p.fx.dlyTime / 100.0f) * 0.78f;
        const float dlySamp = dlySec * (float)sr_;
        const float dlyFb = (p.fx.dlyFeed / 100.0f) * 0.72f;
        const float dlyTone = 0.08f + 0.90f * (p.fx.dlyTone / 100.0f);
        const float choHz = 0.08f * std::exp2((p.fx.choRate / 100.0f) * 6.0f);
        const float gateK = std::exp(-dt / (0.10f + p.fx.revTime / 100.0f * 0.22f));
        for (int t = 0; t < kTones; ++t) if (p.tone[t].on || toneInUse(t)) updateTone(t, dt, xmod);
        const float choBase = 0.0075f * (float)sr_;
        const float choDepth = (0.0015f + (p.fx.choDepth / 100.0f) * 0.0085f) * (float)sr_;

        // Voices run one after the other over a short chunk (each stays in registers), then the effects
        // run over their sum. The order of the additions per sample is the same as voice by voice.
        for (int from = 0; from < frames; from += kChunk) {
        const int len = std::min(kChunk, frames - from);
        float mixL[kChunk] = {}, mixR[kChunk] = {};
        for (int vi = 0; vi < kVoices; ++vi) {
            if (!voice_[vi].active) continue;
            Voice v = voice_[vi];
            const Tone& t = p.tone[v.tone];
            const ToneEx& ex = p.ex[v.tone];
            const ToneCache tc = tc_[v.tone];
            const float amt = tc.amt;
            const Wave* w = bank_ ? &bank_->wave[t.wave] : nullptr;
            const bool wide = w && w->wideRatio != 1.0f;
            const bool slow = clock > 0.0f;
            const float* tab = nullptr;
            double inc = 0.0, inc2 = 0.0;
            for (int s = 0; s < len; ++s) {
                stepEnvK(v.stage, v.env, tc.sus, tc.atkI, tc.decK, tc.relK, floor);
                stepEnvK(v.fstage, v.fenv, tc.fSus, tc.fatkI, tc.fdecK, tc.frelK, 0.0f);
                if (v.pitchEnv != 0.0f || ex.pitchL0 != 0.0f || ex.pitchL1 != 0.0f || ex.pitchL2 != 0.0f)
                    stepPitch(v, ex, tc.pK0, tc.pK1, tc.pK2);
                if (glide) {
                    const float target = (float)v.note;
                    if (v.glide < target) v.glide = std::min(target, v.glide + portaStep);
                    else if (v.glide > target) v.glide = std::max(target, v.glide - portaStep);
                } else v.glide = (float)v.note;

                const bool needLfo = (t.vib != 0.0f) || (mod_ > 0.0f) || (ex.filtLfo != 0.0f) || (ex.ampLfo != 0.0f);
                if (needLfo) {
                    if ((v.tick & 7) == 0) v.lfoInc = tc.lfoInc;
                    const float prev = v.lfoPh;
                    v.lfoPh += v.lfoInc;
                    if (v.lfoPh >= 1.0f) v.lfoPh -= 1.0f;
                    if ((ex.lfoWave == 3 || ex.lfoWave == 4) && v.lfoPh < prev) {
                        v.rng = v.rng * 1664525u + 1013904223u;
                        v.sh = ((v.rng >> 8) & 255) * (1.0f / 127.5f) - 1.0f;
                    }
                    v.lfo = lfoShape(v, ex.lfoWave);
                } else v.lfo = 0.0f;

                bool retune = s == 0;
                if ((v.tick & 7) == 0) {
                    float semi = v.glide + (float)p.octave * 12.0f + (float)t.coarse + t.fine * 0.01f + p.tune * 0.01f + bendSemi;
                    if (p.key == 2) {
                        static const float det[4] = { 0.0f, 8.0f, -8.0f, 14.0f };
                        semi += det[v.tone] * 0.01f;
                    }
                    if (t.vib != 0.0f || mod_ > 0.0f) semi += (t.vib + mod_ * 30.0f) * v.lfo * 0.01f;
                    if (v.pitchEnv != 0.0f) semi += v.pitchEnv * 0.01f;
                    if (semi != v.semiKey) {
                        v.semiKey = semi;
                        v.hz = 440.0f * std::exp2((semi - 69.0f) / 12.0f);
                        retune = true;
                    }
                    float depth = t.fenv / 50.0f;
                    if (ex.fVel != 0.0f) depth *= 1.0f + (ex.fVel / 50.0f) * (v.ampVel - 0.75f);
                    float fc = (t.cut / 100.0f) * 9.0f + depth * v.fenv * 4.0f;
                    if (ex.filtKF != 0.0f) fc += ex.filtKF * ((v.glide + (float)p.octave * 12.0f) - 60.0f) / 12.0f;
                    if (ex.filtLfo != 0.0f) fc += (ex.filtLfo / 50.0f) * v.lfo * 1.6f;
                    if (starve > 0.0f) fc -= starve * 3.0f;
                    if (fc > 12.0f) fc = 12.0f;
                    if (fc < -2.0f) fc = -2.0f;
                    float r = t.reso / 100.0f;
                    if (starve > 0.0f) r = std::min(1.0f, r + starve * 0.45f);
                    if (fc != v.fcKey || r != v.resKey || t.mode != v.modeKey) {
                        v.fcKey = fc; v.resKey = r; v.modeKey = t.mode;
                        v.cutHz = 30.0f * std::exp2(fc);
                        v.svf1.set(v.cutHz, r * 0.90f);
                        if (t.mode == 2) v.svf2.set(v.cutHz, 0.15f);
                    }
                    v.fxmInc = tc.fxmInc;
                }

                float y = 0.0f;
                if (retune && w) {
                    if (w->table) {
                        tab = w->mip[pickMip(*w, v.hz)];
                        inc = tableInc(*w, v.hz, slow, clockScale);
                        if (wide) inc2 = tableInc(*w, v.hz * w->wideRatio, slow, clockScale);
                    } else inc = pcmInc(*w, v.hz, slow, clockScale);
                }
                if (w) {
                    if (w->table) {
                        y = readTable(tab, w->mipN, v.pos, inc, addr);
                        if (wide) y = 0.5f * (y + readTable(tab, w->mipN, v.pos2, inc2, addr));
                    } else y = readPcm(*w, v.pos, inc, addr);
                }
                if (amt > 0.001f) {
                    v.fxmPh += v.fxmInc;
                    if (v.fxmPh >= 1.0f) v.fxmPh -= 1.0f;
                    if (v.fxmPh >= 0.5f) y *= (1.0f - amt);
                }
                if (bitSteps > 0.0f) y = std::round(y * bitSteps) / bitSteps;

                if (t.mode == 2) y = v.svf2.process(v.svf1.process(y, mpc::dsp::SVF::Mode::Lowpass), mpc::dsp::SVF::Mode::Lowpass);
                else if (t.mode == 1) y = v.svf1.process(y, mpc::dsp::SVF::Mode::Bandpass);
                else y = v.svf1.process(y, mpc::dsp::SVF::Mode::Highpass);

                float amp = v.env * tc.level * v.ampVel * kBus;
                if (t.gainDb < 0) amp *= 0.5f;
                else if (t.gainDb > 0) amp *= 2.0f;
                if (ex.ampLfo != 0.0f) amp *= 1.0f + (ex.ampLfo / 50.0f) * 0.4f * v.lfo;
                if (ex.biasLevel != 0.0f) {
                    const float notes = (v.glide - (float)ex.biasPoint) / 12.0f;
                    float dist = 0.0f;
                    if (ex.biasDir == 0) dist = notes > 0.0f ? notes : 0.0f;
                    else if (ex.biasDir == 1) dist = notes < 0.0f ? -notes : 0.0f;
                    else dist = std::fabs(notes);
                    const float db = ex.biasLevel * dist;
                    if (db != v.biasKey) { v.biasKey = db; v.biasGain = mpc::dsp::dbToGain(db); }
                    amp *= v.biasGain;
                }
                mixL[s] += y * amp * tc.gL;
                mixR[s] += y * amp * tc.gR;
                v.age += dt;
                v.tick++;
                if (v.stage == 3 && v.env <= floor + 0.0005f && floor < 0.001f) { v.active = false; break; }
            }
            voice_[vi] = v;
        }
        for (int s = 0; s < len; ++s) {
            const float dryL = mixL[s], dryR = mixR[s];

            float oL = dryL, oR = dryR;
            if (choOn) {
                choL_[(size_t)choW_] = dryL;
                choR_[(size_t)choW_] = dryR;
                const float sL = sin01(choPh_);
                const float sR = sin01(choPh_ + 0.25f);
                const float dL = choBase + choDepth * (0.5f + 0.5f * sL);
                const float dR = choBase + choDepth * (0.5f + 0.5f * sR);
                float wL = hermite(choL_.data(), choMask, choW_, dL);
                float wR = hermite(choR_.data(), choMask, choW_, dR);
                if (p.fx.choFeed > 0.5f) {
                    const float fb = (p.fx.choFeed / 100.0f) * 0.45f;
                    wL += fb * hermite(choL_.data(), choMask, choW_, dL + 180.0f);
                    wR += fb * hermite(choR_.data(), choMask, choW_, dR + 220.0f);
                }
                oL += wL * choSend * 0.55f;
                oR += wR * choSend * 0.55f;
                choPh_ += choHz * dt;
                if (choPh_ >= 1.0f) choPh_ -= 1.0f;
                choW_ = (choW_ + 1) & choMask;
            }
            if (dlyOn) {
                const float readL = hermite(dlyL_.data(), dlyMask, dlyW_, dlySamp * 0.73f);
                const float readC = hermite(dlyL_.data(), dlyMask, dlyW_, dlySamp);
                const float readR = hermite(dlyR_.data(), dlyMask, dlyW_, dlySamp);
                fbL_ = mpc::dsp::flushDenormal(fbL_ + dlyTone * (readC - fbL_));
                fbR_ = mpc::dsp::flushDenormal(fbR_ + dlyTone * (readR - fbR_));
                dlyL_[(size_t)dlyW_] = mpc::dsp::flushDenormal(dryL + fbL_ * dlyFb);
                dlyR_[(size_t)dlyW_] = mpc::dsp::flushDenormal(dryR + fbR_ * dlyFb);
                oL += (readL * 0.6f + readC * 0.5f) * dlySend * 0.45f;
                oR += (readR * 0.7f + readC * 0.4f) * dlySend * 0.45f;
                dlyW_ = (dlyW_ + 1) & dlyMask;
            }
            if (revOn) {
                const float inL = (dryL * 0.72f + dryR * 0.28f) * 0.35f;
                const float inR = (dryR * 0.72f + dryL * 0.28f) * 0.35f;
                float wL = 0, wR = 0;
                for (int c = 0; c < 4; ++c) {
                    wL += comb(combL_[c], combNL_[c], combIL_[c], combLowL_[c], inL, revFb, revDamp);
                    wR += comb(combR_[c], combNR_[c], combIR_[c], combLowR_[c], inR, revFb, revDamp);
                }
                wL = allpass(apL_[0], apNL_[0], apIL_[0], wL * 0.25f, 0.5f);
                wL = allpass(apL_[1], apNL_[1], apIL_[1], wL, 0.5f);
                wR = allpass(apR_[0], apNR_[0], apIR_[0], wR * 0.25f, 0.5f);
                wR = allpass(apR_[1], apNR_[1], apIR_[1], wR, 0.5f);
                if (p.fx.revType == 3) {
                    const float follow = std::fabs(inL) + std::fabs(inR);
                    if (follow > gate_) gate_ = follow;
                    else gate_ *= gateK;
                    gate_ = mpc::dsp::flushDenormal(gate_);
                    const float g = std::min(1.0f, gate_ * 4.0f);
                    wL *= g; wR *= g;
                }
                oL += wL * revSend * 0.85f;
                oR += wR * revSend * 0.85f;
            }
            if (eqOn) {
                oL = eqL_[2].process(eqL_[1].process(eqL_[0].process(oL)));
                oR = eqR_[2].process(eqR_[1].process(eqR_[0].process(oR)));
            }
            {
                const float mid = 0.5f * (oL + oR);
                const float side = 0.5f * (oL - oR) * sideGain;
                oL = mid + side;
                oR = mid - side;
            }
            if (clock > 0.0f) {
                const int hold = 1 + (int)(clock * 28.0f);
                if ((holdCount_ % hold) == 0) { holdL_ = oL; holdR_ = oR; }
                oL = holdL_; oR = holdR_;
                ++holdCount_;
            }
            if (dac == 1) { oL = std::round(oL * 2048.0f) / 2048.0f; oR = std::round(oR * 2048.0f) / 2048.0f; }
            else if (dac == 2) { oL = std::round(oL * 128.0f) / 128.0f; oR = std::round(oR * 128.0f) / 128.0f; }

            levelSm_ += (levelT - levelSm_) * 0.0015f;
            oL = mpc::dsp::softClip(oL * levelSm_);
            oR = mpc::dsp::softClip(oR * levelSm_);
            if (!std::isfinite(oL) || !std::isfinite(oR)) { bad_ = true; oL = 0; oR = 0; }
            left[from + s] = oL;
            right[from + s] = oR;
        }
        }
    }

private:
    const WaveBank* bank_ = nullptr;
    Patch patch_;
    Voice voice_[kVoices];
    double sr_ = 44100.0;
    bool sustain_ = false;
    bool levelInit_ = true;
    bool bad_ = false;
    float bend_ = 0, mod_ = 0, midiVol_ = 1, levelSm_ = 0.74f;
    int lastNote_ = 60;

    std::vector<float> choL_, choR_, dlyL_, dlyR_;
    int choW_ = 0, dlyW_ = 0;
    float choPh_ = 0, fbL_ = 0, fbR_ = 0;
    float combL_[4][4000] = {};
    float combR_[4][4000] = {};
    float combLowL_[4] = {}, combLowR_[4] = {};
    int combNL_[4] = {}, combNR_[4] = {}, combIL_[4] = {}, combIR_[4] = {};
    float apL_[2][1024] = {};
    float apR_[2][1024] = {};
    int apNL_[2] = {}, apNR_[2] = {}, apIL_[2] = {}, apIR_[2] = {};
    float gate_ = 0, holdL_ = 0, holdR_ = 0;
    int holdCount_ = 0;
    mpc::dsp::Biquad eqL_[3], eqR_[3];

    static constexpr int kChunk = 64;

    // Per-tone values that only change with a knob.
    struct ToneCache {
        float key[13] = { NAN };
        float atkI = 0, decK = 0, relK = 0, fatkI = 0, fdecK = 0, frelK = 0, pK0 = 0, pK1 = 0, pK2 = 0;
        float lfoInc = 0, gL = 0, gR = 0, amt = 0, fxmInc = 0;
        float sus = 0, fSus = 0, level = 0;
    };
    ToneCache tc_[kTones];
    float eqKey_[3] = { NAN, NAN, NAN };

    bool toneInUse(int t) const
    {
        for (const auto& v : voice_) if (v.active && v.tone == t) return true;
        return false;
    }

    void updateTone(int t, float dt, float xmod)
    {
        const Tone& tn = patch_.tone[t];
        const ToneEx& ex = patch_.ex[t];
        ToneCache& c = tc_[t];
        c.sus = tn.sus / 100.0f; c.fSus = tn.fSus / 100.0f; c.level = tn.level / 100.0f;
        float amt = tn.fxm / 100.0f;
        if (xmod > 0.0f) amt += xmod;
        if (amt > 1.0f) amt = 1.0f;
        const float key[13] = { tn.atk, tn.dec, tn.rel, tn.fAtk, tn.fDec, tn.fRel, ex.pitchT1, ex.pitchT2, ex.pitchT3,
                                tn.lfo, tn.pan, amt, dt };
        bool same = true;
        for (int i = 0; i < 13; ++i) if (key[i] != c.key[i]) same = false;
        if (same) return;
        for (int i = 0; i < 13; ++i) c.key[i] = key[i];
        const float a = envSec(tn.atk), d = envSec(tn.dec), r = envSec(tn.rel);
        const float fa = envSec(tn.fAtk), fd = envSec(tn.fDec), fr = envSec(tn.fRel);
        c.atkI = dt / a; c.decK = 1.0f - std::exp(-dt / d); c.relK = 1.0f - std::exp(-dt / r);
        c.fatkI = dt / fa; c.fdecK = 1.0f - std::exp(-dt / fd); c.frelK = 1.0f - std::exp(-dt / fr);
        c.pK0 = 1.0f - std::exp(-dt / std::max(0.001f, envSec(ex.pitchT1)));
        c.pK1 = 1.0f - std::exp(-dt / std::max(0.001f, envSec(ex.pitchT2)));
        c.pK2 = 1.0f - std::exp(-dt / std::max(0.001f, envSec(ex.pitchT3)));
        c.lfoInc = (0.05f * std::exp2((tn.lfo / 100.0f) * 7.2f)) * dt;
        mpc::dsp::equalPowerPan(tn.pan / 50.0f, c.gL, c.gR);
        c.amt = amt;
        c.fxmInc = (amt > 0.001f) ? (30.0f * std::exp2(amt * 7.0f)) * dt : 0.0f;
    }

    // fastSin01 for a phase already in [0, 2), without the floor() library call.
    static float sin01(float ph)
    {
        if (!(ph >= 0.0f && ph < 2.0f)) return mpc::dsp::fastSin01(ph);
        if (ph >= 1.0f) ph -= 1.0f;
        const float x = 1.0f - 2.0f * ph;
        return 4.0f * x * (1.0f - std::fabs(x));
    }

    static void release(Voice& v) { v.stage = 3; v.fstage = 3; v.pstage = 3; }

    static void stepEnvK(int& stage, float& env, float sus, float atkI, float decK, float relK, float floor)
    {
        if (stage == 0) {
            env += atkI;
            if (env >= 1.0f) { env = 1.0f; stage = 1; }
        } else if (stage == 1) {
            env += (sus - env) * decK;
            if (std::fabs(env - sus) < 0.004f) { env = sus; stage = 2; }
        } else if (stage == 2) env = sus;
        else {
            env += (floor - env) * relK;
            if (env < floor + 0.0004f) env = floor;
        }
    }

    static void stepPitch(Voice& v, const ToneEx& ex, float k0, float k1, float k2)
    {
        const float target = (v.pstage == 0) ? ex.pitchL1 : (v.pstage == 1) ? ex.pitchL2 : (v.pstage == 2) ? ex.pitchL2 : 0.0f;
        const float k = (v.pstage == 0) ? k0 : (v.pstage == 1) ? k1 : k2;
        v.pitchEnv += (target - v.pitchEnv) * k;
        if (v.pstage < 2 && std::fabs(v.pitchEnv - target) < 0.4f) v.pstage++;
    }

    static float lfoShape(const Voice& v, int shape)
    {
        if (shape == 1) return v.lfoPh * 2.0f - 1.0f;
        if (shape == 2) return v.lfoPh < 0.5f ? 1.0f : -1.0f;
        if (shape == 3 || shape == 4) return v.sh;
        return sin01(v.lfoPh);
    }

    static float velGain(int vel, int curve)
    {
        float x = (float)vel / 127.0f;
        if (x < 0.0f) x = 0.0f;
        float e = 0.85f;
        if (curve <= 0) e = 0.45f;
        else if (curve == 2) e = 1.25f;
        else if (curve >= 3) e = 1.7f;
        return std::pow(std::max(x, 0.001f), e);
    }

    Voice* alloc()
    {
        for (auto& v : voice_) if (!v.active) return &v;
        Voice* best = nullptr;
        float quiet = 1.0e9f;
        for (auto& v : voice_) if (v.stage == 3 && v.env < quiet) { quiet = v.env; best = &v; }
        if (best) return best;
        best = &voice_[0];
        for (auto& v : voice_) if (v.age > best->age) best = &v;
        return best;
    }

    void start(Voice& v, int note, int tone, int vel, bool keepGlide)
    {
        const bool was = v.active;
        const float old = v.glide;
        // A voice that is still sounding (same note hit again, or a steal) keeps its level, wave
        // phase and filter state and attacks from where it is. Zeroing them mid-cycle was a
        // one-sample step: the pop on hard repeated hits (0.1.5).
        const Voice prev = v;
        v = Voice();
        if (was) {
            v.env = prev.env;
            v.fenv = prev.fenv;
            v.pos = prev.pos;
            v.pos2 = prev.pos2;
            v.svf1 = prev.svf1;
            v.svf2 = prev.svf2;
            v.lfoPh = prev.lfoPh;
        }
        v.active = true;
        v.held = true;
        v.note = note;
        v.tone = tone;
        v.vel = vel;
        v.rng = 0x1234567u ^ (uint32_t)(note * 131 + tone * 17 + vel);
        if (!was) {
            v.svf1.setSampleRate(sr_);
            v.svf2.setSampleRate(sr_);
        }
        const ToneEx& ex = patch_.ex[tone];
        v.ampVel = velGain(vel, ex.velCurve);
        if (ex.ampVel != 0.0f) v.ampVel = clampf(v.ampVel * (1.0f + (ex.ampVel / 50.0f) * ((float)vel / 127.0f - 0.5f)), 0.0f, 1.6f);
        if (std::fabs(ex.pitchL0) + std::fabs(ex.pitchL1) + std::fabs(ex.pitchL2) > 0.01f) v.pitchEnv = ex.pitchL0;
        if (patch_.portaOn && was && keepGlide) v.glide = old;
        else if (patch_.portaOn) v.glide = (float)lastNote_;
        else v.glide = (float)note;
        lastNote_ = note;
    }

    int pickMip(const Wave& w, float hz) const
    {
        const float maxH = (float)(sr_ * 0.45 / (double)std::max(hz, 20.0f));
        for (int m = 0; m < 5; ++m) if ((float)w.mipH[m] <= maxH) return m;
        return 4;
    }

    double tableInc(const Wave& w, float hz, bool slow, float clockScale) const
    {
        double inc = (double)w.mipN * (double)hz / sr_;
        if (slow) inc *= (double)clockScale;
        return inc;
    }

    double pcmInc(const Wave& w, float hz, bool slow, float clockScale) const
    {
        double inc = ((double)w.rate / sr_) * ((double)hz / (double)w.rootHz);
        if (slow) inc *= (double)clockScale;
        return inc;
    }

    // pos is never negative, so its whole part is a plain conversion (no floor() call).
    static float readTable(const float* tab, int n, double& pos, double inc, float addr)
    {
        if (!tab || n < 2) return 0.0f;
        const int whole = (int)pos;
        int i0 = whole;
        if (addr > 0.0f) i0 ^= (int)(addr * 251.0f + 3.0f);
        if (i0 < 0) i0 = -i0;
        i0 &= (n - 1);
        const int i1 = (i0 + 1) & (n - 1);
        const float frac = (float)(pos - (double)whole);
        const float y = tab[i0] + (tab[i1] - tab[i0]) * frac;
        pos += inc;
        if (pos >= (double)n) {
            pos -= (double)n;                                   // exact below 2n, as fmod is
            if (pos >= (double)n) pos = std::fmod(pos, (double)n);
        }
        return y;
    }

    static float readPcm(const Wave& w, double& pos, double inc, float addr)
    {
        if (!w.pcm || w.n < 2) return 0.0f;
        if (pos >= (double)w.n && !(w.loopB > w.loopA + 8)) return 0.0f;
        const int whole = (int)pos;
        int i0 = whole;
        if (addr > 0.0f) {
            i0 ^= (int)(addr * 251.0f + 3.0f);
            if (i0 < 0) i0 = -i0;
            i0 %= w.n;
        } else {
            if (i0 < 0) i0 = 0;
            if (i0 >= w.n) i0 = w.n - 1;
        }
        int i1 = i0 + 1;
        if (i1 >= w.n) i1 = (w.loopB > w.loopA + 8) ? w.loopA : i0;
        const float frac = (float)(pos - (double)whole);
        const float y = w.pcm[i0] + (w.pcm[i1] - w.pcm[i0]) * frac;
        pos += inc;
        if (w.loopB > w.loopA + 8 && pos >= (double)w.loopB) {
            const double span = (double)(w.loopB - w.loopA);
            if (span > 1.0) {
                pos = (double)w.loopA + std::fmod(pos - (double)w.loopA, span);
                if (pos < (double)w.loopA) pos += span;
            }
        }
        return y;
    }

    static float hermite(const float* d, int mask, int w, float delay)
    {
        float r = (float)w - delay;
        const float n = (float)(mask + 1);
        if (r >= n || r <= -n) r = std::fmod(r, n);
        if (r < 0.0f) r += n;
        const int i = (int)r;
        const float f = r - (float)i;
        const float xm1 = d[(i - 1) & mask];
        const float x0 = d[i & mask];
        const float x1 = d[(i + 1) & mask];
        const float x2 = d[(i + 2) & mask];
        const float c0 = x0;
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + c0;
    }

    static float comb(float* buf, int n, int& i, float& low, float x, float fb, float damp)
    {
        const float y = buf[i];
        low = mpc::dsp::flushDenormal(y + damp * (low - y));
        buf[i] = mpc::dsp::flushDenormal(x + low * fb);
        if (++i >= n) i = 0;
        return y;
    }

    static float allpass(float* buf, int n, int& i, float x, float g)
    {
        const float bufout = buf[i];
        const float y = bufout - g * x;
        buf[i] = mpc::dsp::flushDenormal(x + g * bufout);
        if (++i >= n) i = 0;
        return y;
    }

    void updateEq(const Patch& p)
    {
        if (p.fx.eqLow == eqKey_[0] && p.fx.eqMid == eqKey_[1] && p.fx.eqHigh == eqKey_[2]) return;
        eqKey_[0] = p.fx.eqLow; eqKey_[1] = p.fx.eqMid; eqKey_[2] = p.fx.eqHigh;
        using mpc::dsp::BiquadCoeffs;
        const float hi = std::min(6500.0f, (float)sr_ * 0.42f);
        const auto low = std::fabs(p.fx.eqLow) < 0.05f ? BiquadCoeffs::identity()
                                                       : BiquadCoeffs::lowShelf(sr_, 110.0f, 0.707f, p.fx.eqLow);
        const auto mid = std::fabs(p.fx.eqMid) < 0.05f ? BiquadCoeffs::identity()
                                                       : BiquadCoeffs::peak(sr_, 900.0f, 0.75f, p.fx.eqMid);
        const auto high = std::fabs(p.fx.eqHigh) < 0.05f ? BiquadCoeffs::identity()
                                                         : BiquadCoeffs::highShelf(sr_, hi, 0.707f, p.fx.eqHigh);
        eqL_[0].setCoeffs(low);  eqR_[0].setCoeffs(low);
        eqL_[1].setCoeffs(mid);  eqR_[1].setCoeffs(mid);
        eqL_[2].setCoeffs(high); eqR_[2].setCoeffs(high);
    }
};

} // namespace pal

#endif
