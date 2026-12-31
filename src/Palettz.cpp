// Palettz.cpp - four-tone palette instrument for standalone MPCs.
//
// SPDX-License-Identifier: MIT
//
// The sound is in src/pal_engine.h (signal flow at the top of that file). The 120 parameters, the 70
// factory programs (21-70 in src/pal_bank2.h) and the sysex reader are in src/pal_patch.h. This file is the host: parameters,
// programs, MIDI, and loading any waves or dumps the player dropped in next to the plugin.
//
// Pages, four groups of four sliders each: PALETTE, OSC, FILTER, FILTER ENV, AMP, AMP ENV, FX, SETUP; then BENT.
// Parameter 0 is Level. The host nudges it on every load, so it is only a volume.
//
// Threads: no worker, no host calls from process() (the preset report in gc_preset_report.h is the
// house exception). prepare() and reset() only raise a flag. The engine resets at the start of the
// next block, after the current patch is applied, so the level smoother starts on the right value.
// Sysex and wave files are read in the constructor only.

#include "mpc_plugin.h"
#include "gc_levels.h"
#include "gc_preset_report.h"   // the MPC's knobs follow a preset pick
#include "mpc_cc_map.h"
#include "mpc_resources.h"
#include "pal_engine.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

const char* kToneId[4] = { "ta_", "tb_", "tc_", "td_" };
const char* kToneName[4] = { "A ", "B ", "C ", "D " };
const char* kFieldId[22] = {
    "on", "wave", "coarse", "fine", "gain", "fxm", "cut", "reso", "mode", "fenv",
    "fatk", "fdec", "fsus", "frel", "atk", "dec", "sus", "rel", "pan", "lfo", "vib", "level"
};
const char* kFieldName[22] = {
    "On", "Wave", "Coarse", "Fine", "Gain", "Chop", "Cut", "Reso", "Mode", "F.Env",
    "F.Atk", "F.Dec", "F.Sus", "F.Rel", "Atk", "Dec", "Sus", "Rel", "Pan", "LFO", "Vib", "Level"
};

bool endsNoCase(const std::string& s, const char* ext)
{
    const size_t n = std::strlen(ext);
    if (s.size() < n) return false;
    for (size_t i = 0; i < n; ++i) {
        char a = s[s.size() - n + i], b = ext[i];
        if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
        if (a != b) return false;
    }
    return true;
}

std::string clipName(const char* s)
{
    std::string o;
    for (int i = 0; s && s[i] && o.size() < 24; ++i) {
        const unsigned char c = (unsigned char)s[i];
        if (c >= 32 && c < 127) o.push_back((char)c);
    }
    while (!o.empty() && o.back() == ' ') o.pop_back();
    if (o.empty()) o = "User Patch";
    if (o.size() > 24) o.resize(24);
    return o;
}

void timeText(float t, char* buf, int n)
{
    const float sec = pal::envSec(t);
    if (sec < 0.001f) std::snprintf(buf, (size_t)n, "0 ms");
    else if (sec < 1.0f) std::snprintf(buf, (size_t)n, "%.0f ms", (double)sec * 1000.0);
    else std::snprintf(buf, (size_t)n, "%.2f s", (double)sec);
}

} // namespace

class Palettz : public mpc::Plugin
{
public:
    Palettz() : mpc::Plugin(makeInfo())
    {
        const std::string folder = mpc::detail::computePluginFolder();
        bank_.build(folder);

        float def[pal::kParams];
        pal::factoryParams(0, def);
        addAll(def);
        if (numParams() != pal::kParams) mpc::log("Palettz: parameter count mismatch");

        for (int p = 0; p < pal::kPrograms; ++p) {
            std::vector<float> v((size_t)pal::kParams);
            pal::factoryParams(p, v.data());
            addProgram(pal::factoryName(p), gclev::level(pal::factoryName(p), std::move(v)));
        }
        loadDumps(folder);

        engine_.setBank(&bank_);
        engine_.prepare(48000.0);
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        pendingFs_.store(sampleRate > 1000.0 ? sampleRate : 48000.0, std::memory_order_release);
        resetPending_.store(true, std::memory_order_release);
    }

    void reset() override { resetPending_.store(true, std::memory_order_release); }

    void process(mpc::ProcessContext& ctx) override
    {
        if (!ctx.outputs || ctx.numOutputs < 1 || ctx.numFrames <= 0) return;
        const double newFs = pendingFs_.exchange(0.0, std::memory_order_acq_rel);
        if (newFs > 0.0) {
            sr_ = newFs;
            engine_.prepare(sr_);
            resetPending_.store(true, std::memory_order_release);
        }
        const bool doReset = resetPending_.exchange(false, std::memory_order_acq_rel);

        const int prog = currentProgram();
        if (prog != lastProg_) {
            lastProg_ = prog;
            const int ui = prog - pal::kPrograms;
            if (ui >= 0 && ui < (int)userEx_.size())
                std::memcpy(curEx_, userEx_[(size_t)ui].ex, sizeof curEx_);
            else
                for (int t = 0; t < 4; ++t) curEx_[t] = pal::ToneEx();
        }

        float v[pal::kParams];
        for (int i = 0; i < pal::kParams; ++i) v[i] = get(i);
        engine_.setPatch(pal::patchFrom(v, curEx_));
        if (doReset) engine_.reset();

        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        const int n = ctx.numFrames;
        int ev = 0;
        for (int done = 0; done < n; ) {
            while (ev < ctx.numMidiEvents && ctx.midi[ev].sampleOffset <= done)
                handleMidi(ctx.midi[ev++]);
            int next = n;
            if (ev < ctx.numMidiEvents && ctx.midi[ev].sampleOffset < n)
                next = ctx.midi[ev].sampleOffset;
            if (next <= done) next = done + 1;
            if (next > n) next = n;
            engine_.process(outL + done, outR + done, next - done);
            done = next;
        }
        ccMap_.flush(*this);
    }

    bool formatValue(int index, float plain, std::string& out) override
    {
        char buf[40];
        const int iv = (int)std::lround(plain);
        if (index == 2) {
            std::snprintf(buf, sizeof buf, "%+d", iv);
            out = buf;
            return true;
        }
        if (index == 3) {
            const float sec = 0.008f * std::exp2((plain / 100.0f) * 8.0f);
            if (sec < 1.0f) std::snprintf(buf, sizeof buf, "%.0f ms", (double)sec * 1000.0);
            else std::snprintf(buf, sizeof buf, "%.2f s", (double)sec);
            out = buf;
            return true;
        }
        if (index == 7) {
            if (iv == 0) out = "0 ct";
            else { std::snprintf(buf, sizeof buf, "%+d ct", iv); out = buf; }
            return true;
        }
        if (index >= 8 && index < pal::fxBase()) {
            const int field = (index - 8) % 22;
            if (field == pal::oWave) {
                // The name alone (the OSC page's wave window also shows the number and a drawing).
                out = pal::waveName(std::max(0, std::min(pal::kWaves - 1, iv)));
                return true;
            }
            if (field == pal::oCoarse) {
                std::snprintf(buf, sizeof buf, "%+d st", iv);
                out = buf;
                return true;
            }
            if (field == pal::oFine || field == pal::oVib) {
                if (iv == 0) out = "0 ct";
                else { std::snprintf(buf, sizeof buf, "%+d ct", iv); out = buf; }
                return true;
            }
            if (field == pal::oFenv) {
                std::snprintf(buf, sizeof buf, "%+d", iv);
                out = buf;
                return true;
            }
            if (field == pal::oPan) {
                if (iv == 0) std::snprintf(buf, sizeof buf, "Center");
                else if (iv < 0) std::snprintf(buf, sizeof buf, "L %d", -iv);
                else std::snprintf(buf, sizeof buf, "R %d", iv);
                out = buf;
                return true;
            }
            if (field == pal::oFAtk || field == pal::oFDec || field == pal::oFRel
                || field == pal::oAtk || field == pal::oDec || field == pal::oRel) {
                timeText(plain, buf, (int)sizeof buf);
                out = buf;
                return true;
            }
        }
        if (index >= pal::fxBase() && index < pal::bendBase()) {
            const int f = index - pal::fxBase();
            if (f == 0) {
                const float hz = 0.08f * std::exp2((plain / 100.0f) * 6.0f);
                std::snprintf(buf, sizeof buf, "%.2f Hz", (double)hz);
                out = buf;
                return true;
            }
            if (f == 4) {
                const float sec = 0.02f + (plain / 100.0f) * 0.78f;
                if (sec < 1.0f) std::snprintf(buf, sizeof buf, "%.0f ms", (double)sec * 1000.0);
                else std::snprintf(buf, sizeof buf, "%.2f s", (double)sec);
                out = buf;
                return true;
            }
            if (f == 12 || f == 13 || f == 14) {
                std::snprintf(buf, sizeof buf, "%+.1f dB", (double)plain);
                out = buf;
                return true;
            }
            if (f == 15) {
                if (iv == 50) out = "Center";
                else { std::snprintf(buf, sizeof buf, "%d", iv); out = buf; }
                return true;
            }
        }
        if (index >= pal::bendBase() && index < pal::bendBase() + 6) {
            if (iv <= 0) out = "Off";
            else { std::snprintf(buf, sizeof buf, "%d %%", iv); out = buf; }
            return true;
        }
        return false;
    }

private:
    struct ExPack { pal::ToneEx ex[4]; };

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Palettz";
        i.vendor = "GreasyCratez";
        i.uniqueId = MPC_FOURCC('P', 'l', 't', 'z');
        i.version = 2040;          // 0.2.4 = X*10000 + Y*1000 + Z*10
        i.isInstrument = true;
        i.numInputs = 0;
        i.numOutputs = 2;
        i.sendsMidi = false;
        i.tailSamples = 192000;    // chorus, delay and hall keep ringing after the note
        return i;
    }

    void addAll(const float* def)
    {
        using namespace mpc;
        addParam(intParam("level", "Level", 0, 100, (int)std::lround(def[0])));
        addParam(choiceParam("key", "Key", { "Poly", "Solo", "Unison" }, (int)std::lround(def[1])));
        addParam(intParam("octave", "Octave", -2, 2, (int)std::lround(def[2])));
        addParam(intParam("porta", "Porta", 0, 100, (int)std::lround(def[3])));
        addParam(boolParam("porta_on", "Porta On", def[4] >= 0.5f));
        addParam(intParam("bend_up", "Bend Up", 0, 12, (int)std::lround(def[5])));
        addParam(intParam("bend_dn", "Bend Dn", 0, 48, (int)std::lround(def[6])));
        addParam(intParam("tune", "Tune", -50, 50, (int)std::lround(def[7])));

        for (int t = 0; t < 4; ++t) {
            const int b = pal::toneBase(t);
            auto id = [&](int f) { return std::string(kToneId[t]) + kFieldId[f]; };
            auto nm = [&](int f) { return std::string(kToneName[t]) + kFieldName[f]; };
            addParam(boolParam(id(0).c_str(), nm(0).c_str(), def[b + 0] >= 0.5f));
            addParam(intParam(id(1).c_str(), nm(1).c_str(), 0, 107, (int)std::lround(def[b + 1])));
            addParam(intParam(id(2).c_str(), nm(2).c_str(), -48, 48, (int)std::lround(def[b + 2])));
            addParam(intParam(id(3).c_str(), nm(3).c_str(), -50, 50, (int)std::lround(def[b + 3])));
            addParam(choiceParam(id(4).c_str(), nm(4).c_str(), { "-6 dB", "0 dB", "+6 dB" }, (int)std::lround(def[b + 4])));
            for (int f = 5; f <= 7; ++f)
                addParam(intParam(id(f).c_str(), nm(f).c_str(), 0, 100, (int)std::lround(def[b + f])));
            addParam(choiceParam(id(8).c_str(), nm(8).c_str(), { "HPF", "BPF", "LPF" }, (int)std::lround(def[b + 8])));
            addParam(intParam(id(9).c_str(), nm(9).c_str(), -50, 50, (int)std::lround(def[b + 9])));
            for (int f = 10; f <= 17; ++f)
                addParam(intParam(id(f).c_str(), nm(f).c_str(), 0, 100, (int)std::lround(def[b + f])));
            addParam(intParam(id(18).c_str(), nm(18).c_str(), -50, 50, (int)std::lround(def[b + 18])));
            addParam(intParam(id(19).c_str(), nm(19).c_str(), 0, 100, (int)std::lround(def[b + 19])));
            addParam(intParam(id(20).c_str(), nm(20).c_str(), -50, 50, (int)std::lround(def[b + 20])));
            addParam(intParam(id(21).c_str(), nm(21).c_str(), 0, 100, (int)std::lround(def[b + 21])));
        }

        const int x = pal::fxBase();
        const char* fxId[16] = {
            "cho_rate", "cho_depth", "cho_feed", "cho_level", "dly_time", "dly_feed", "dly_tone", "dly_level",
            "rev_type", "rev_time", "rev_damp", "rev_level", "eq_low", "eq_mid", "eq_high", "width"
        };
        const char* fxNm[16] = {
            "Cho Rate", "Cho Depth", "Cho Feed", "Cho Level", "Dly Time", "Dly Feed", "Dly Tone", "Dly Level",
            "Rev Type", "Rev Time", "Rev Damp", "Rev Level", "EQ Low", "EQ Mid", "EQ High", "Width"
        };
        for (int f = 0; f < 16; ++f) {
            if (f == 8) addParam(choiceParam(fxId[f], fxNm[f], { "Room", "Hall", "Plate", "Gate" }, (int)std::lround(def[x + f])));
            else if (f >= 12 && f <= 14) addParam(floatParam(fxId[f], fxNm[f], -12.0f, 12.0f, def[x + f], "dB", 1));
            else addParam(intParam(fxId[f], fxNm[f], 0, 100, (int)std::lround(def[x + f])));
        }

        const int bn = pal::bendBase();
        addParam(intParam("b_clock", "Clock", 0, 100, (int)std::lround(def[bn + 0])));
        addParam(intParam("b_bits", "Bits", 0, 100, (int)std::lround(def[bn + 1])));
        addParam(intParam("b_addr", "Addr", 0, 100, (int)std::lround(def[bn + 2])));
        addParam(intParam("b_leak", "Leak", 0, 100, (int)std::lround(def[bn + 3])));
        addParam(intParam("b_xmod", "Xmod", 0, 100, (int)std::lround(def[bn + 4])));
        addParam(intParam("b_starve", "Starve", 0, 100, (int)std::lround(def[bn + 5])));
        addParam(choiceParam("b_dac", "DAC", { "24 bit", "12 bit", "8 bit" }, (int)std::lround(def[bn + 6])));
        addParam(boolParam("b_bend", "Bend", def[bn + 7] >= 0.5f));
    }

    void loadDumps(const std::string& folder)
    {
        std::vector<std::string> dirs;
        pal::candidateDirs(folder, dirs);
        if (!folder.empty()) { dirs.push_back(folder + "/Content/Banks"); dirs.push_back(folder + "/Banks"); }
#ifndef _WIN32
        std::vector<std::string> topFiles, topSubs;
        pal::WaveBank::listDir("/media", topFiles, &topSubs);
        for (const std::string& s : topSubs) {
            dirs.push_back(s + "/Palettz Samples");
            dirs.push_back(s + "/Palettz Samples/Presets");
            std::vector<std::string> f2, s2;
            pal::WaveBank::listDir(s, f2, &s2);
            int n = 0;
            for (const std::string& t : s2) {
                if (++n > 24) break;
                dirs.push_back(t + "/Palettz Samples");
                dirs.push_back(t + "/Palettz Samples/Presets");
            }
        }
#endif
        std::vector<std::string> files;
        for (const std::string& d : dirs) {
            std::vector<std::string> got;
            pal::WaveBank::listDir(d, got, nullptr);
            for (const std::string& f : got)
                if (endsNoCase(f, ".syx") || endsNoCase(f, ".sysex")) files.push_back(f);
        }
        std::sort(files.begin(), files.end());
        files.erase(std::unique(files.begin(), files.end()), files.end());

        std::vector<pal::UserPatch> users;
        for (const std::string& f : files) {
            if ((int)users.size() >= pal::kUserMax) break;
            std::vector<uint8_t> bytes;
            if (!mpc::readFile(f, bytes) || bytes.size() < 12 || bytes.size() > 2u * 1024u * 1024u) continue;
            pal::parseSysex(bytes.data(), (int)bytes.size(), users, pal::kUserMax);
        }
        std::vector<std::string> used;
        for (int i = 0; i < numPrograms(); ++i) used.push_back(programName(i));
        for (const pal::UserPatch& u : users) {
            std::string name = clipName(u.name);
            std::string pick = name;
            int n = 2;
            while (std::find(used.begin(), used.end(), pick) != used.end() && n < 50) {
                const std::string tag = " " + std::to_string(n++);
                pick = name.size() + tag.size() <= 24 ? name + tag : name.substr(0, 24 - tag.size()) + tag;
            }
            used.push_back(pick);
            std::vector<float> v(u.v, u.v + pal::kParams);
            addProgram(pick.c_str(), std::move(v));
            ExPack pack;
            for (int t = 0; t < 4; ++t) pack.ex[t] = u.ex[t];
            userEx_.push_back(pack);
        }
    }

    void handleMidi(const mpc::MidiEvent& e)
    {
        if (ccMap_.handle(*this, e)) return;
        if (e.isNoteOn()) engine_.noteOn(e.note(), e.velocity());
        else if (e.isNoteOff()) engine_.noteOff(e.note());
        else if (e.isPitchBend()) engine_.setBend((float)e.pitchBend() / 8192.0f);
        else if (e.isController()) {
            const int cc = e.controller();
            const int val = e.controllerValue();
            if (cc == 1) engine_.setMod((float)val / 127.0f);
            else if (cc == 64) engine_.setSustain(val >= 64);
            else if (cc == 7) engine_.setMidiVol((float)val / 127.0f);
            else if (e.isAllNotesOff()) engine_.allOff();
        } else if (e.isProgramChange()) {
            setProgram((int)e.data[1]);
        }
    }

    pal::WaveBank bank_;
    pal::Engine engine_;
    mpc::CcMap ccMap_;
    std::vector<ExPack> userEx_;
    pal::ToneEx curEx_[4];
    int lastProg_ = -1;
    double sr_ = 48000.0;
    std::atomic<double> pendingFs_{ 0.0 };
    std::atomic<bool> resetPending_{ true };
};

GC_PLUGIN_ENTRY(Palettz)
