// pal_waves.h - the 108-wave palette. Original stand-ins at the published indices, plus anything
// the user drops in later. A WAV named 001..108 replaces that index. waves.pcm + waves.idx is the
// packed form (int16 mono). Nothing copyrighted is compiled in.
//
// Generated once in the constructor, then only read. Wavetables are one cycle, five mips, so a high
// note does not alias. PCM is the attacks, basses, bells, keys and noise.

#ifndef PAL_WAVES_H
#define PAL_WAVES_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "pal_patch.h"
#include "dsp/wav.h"
#include "mpc_resources.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dirent.h>
#endif

namespace pal {

struct Wave {
    bool table = false;
    const float* mip[5] = {};
    int mipH[5] = { 256, 128, 64, 32, 16 };
    int mipN = 512;
    float wideRatio = 1.0f;
    const float* pcm = nullptr;
    int n = 0;
    int loopA = 0;
    int loopB = 0;             // exclusive; 0 means one-shot
    float rate = 44100.0f;
    int root = 60;
    float rootHz = 261.6256f;
};

inline bool isTableWave(int i)
{
    if (i < 0 || i >= kWaves) return false;
    if (i <= 34) return true;
    if (i >= 39 && i <= 44) return true;
    if (i >= 91 && i <= 96) return true;
    return false;
}

inline void candidateDirs(const std::string& folder, std::vector<std::string>& dirs)
{
    dirs.clear();
    if (!folder.empty()) {
        dirs.push_back(folder + "/Content/Waves");
        dirs.push_back(folder + "/Content/Presets");
        dirs.push_back(folder + "/Content");
        std::string d = folder;
        for (int up = 0; up < 2; ++up) {
            const auto k = d.find_last_of('/');
            if (k == std::string::npos || k == 0) break;
            d.resize(k);
        }
        if (!d.empty()) {
            dirs.push_back(d + "/Palettz Samples");
            dirs.push_back(d + "/Palettz Samples/Waves");
            dirs.push_back(d + "/Palettz Samples/Presets");
        }
        if (folder.size() >= 2 && folder[1] == ':') {
            const std::string drive = folder.substr(0, 2);
            dirs.push_back(drive + "/Palettz Samples");
            dirs.push_back(drive + "/Palettz Samples/Waves");
            dirs.push_back(drive + "/Palettz Samples/Presets");
        }
    }
#ifndef _WIN32
    std::vector<std::string> topFiles, topSubs;
    // filled by the caller via listDir; kept here so both platforms share the path list shape
    (void)topFiles; (void)topSubs;
#endif
}

class WaveBank {
public:
    Wave wave[kWaves];

    void build(const std::string& folder)
    {
        for (int i = 0; i < kWaves; ++i) slot_[i] = Slot();
        generate();
        if (!folder.empty()) loadUser(folder);
        commit();
    }

    static void listDir(const std::string& dir, std::vector<std::string>& files, std::vector<std::string>* subs)
    {
#if defined(_WIN32)
        WIN32_FIND_DATAA fd;
        const std::string pat = dir + "/*";
        HANDLE h = FindFirstFileA(pat.c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) return;
        do {
            if (fd.cFileName[0] == '.') continue;
            const std::string path = dir + "/" + fd.cFileName;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (subs) subs->push_back(path); }
            else files.push_back(path);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
#else
        DIR* d = opendir(dir.c_str());
        if (!d) return;
        while (dirent* e = readdir(d)) {
            if (e->d_name[0] == '.') continue;
            const std::string path = dir + "/" + e->d_name;
            if (e->d_type == DT_DIR) { if (subs) subs->push_back(path); }
            else files.push_back(path);
        }
        closedir(d);
#endif
        std::sort(files.begin(), files.end());
        if (subs) std::sort(subs->begin(), subs->end());
    }

private:
    struct Slot {
        bool table = false;
        std::vector<float> mip[5];
        std::vector<float> pcm;
        float wide = 1.0f;
        int loopA = 0, loopB = 0;
        float rate = 44100.0f;
        int root = 60;
    };
    Slot slot_[kWaves];
    std::vector<float> mem_;

    static void removeDcNorm(std::vector<float>& d, float target)
    {
        if (d.empty()) return;
        double dc = 0;
        for (float s : d) dc += (double)s;
        dc /= (double)d.size();
        float peak = 0;
        for (float& s : d) { s -= (float)dc; const float a = std::fabs(s); if (a > peak) peak = a; }
        if (peak < 1.0e-8f) return;
        const float g = target / peak;
        for (float& s : d) s *= g;
    }

    static void fadeEnds(std::vector<float>& d, int inN, int outN)
    {
        const int n = (int)d.size();
        if (inN > 1) for (int i = 0; i < inN && i < n; ++i) d[(size_t)i] *= (float)i / (float)inN;
        if (outN > 1) for (int i = 0; i < outN && i < n; ++i) d[(size_t)(n - 1 - i)] *= (float)i / (float)outN;
    }

    static float harmAmp(int wave, int h)
    {
        if (h < 1) return 0;
        const float hf = (float)h;
        if (wave <= 12) {
            switch (wave) {
                case 0: return 1.0f / hf;
                case 1: return 1.0f / std::sqrt(hf);
                case 2: return 1.0f / hf;
                case 3: return (h & 1) ? 1.0f / hf : 0;
                case 10: return (h & 1) ? (((h / 2) & 1) ? -1.0f : 1.0f) / (hf * hf) : 0;
                case 11: return h == 1 ? 1.0f : 0;
                case 12: return 1.0f / std::pow(hf, 1.65f);
                default: {
                    const float duty = (wave == 9) ? 0.28f : (0.08f + 0.08f * (float)(wave - 4));
                    return std::sin(3.14159265f * hf * duty) / hf;
                }
            }
        }
        if (wave <= 34) {
            const int k = wave - 13;
            float a = 1.0f / hf;
            const int mode = k % 6;
            if (mode == 0) { if ((h & 1) == 0) a *= 0.22f; }
            else if (mode == 1) a *= (h % 3 == 0) ? 1.5f : 0.28f;
            else if (mode == 2) a *= std::exp(-hf / (float)(8 + (k % 5) * 3));
            else if (mode == 3) { if (h == (k % 7) + 2 || h == (k % 5) + 7) a *= 3.2f; }
            else if (mode == 4) a = ((h & 1) ? 1.0f : 1.6f) / (hf * hf);
            else a *= ((h * (k + 3)) % 5 == 0) ? 1.7f : 0.35f;
            const int center = 3 + (k * 3) % 16;
            const float dist = std::fabs(hf - (float)center);
            if (dist < 2.5f) a *= 1.9f;
            return a;
        }
        if (wave == 39 || wave == 40) {
            // drawbars, as harmonic numbers of an 8' fundamental: 1=16', 2=8', 4=4', 6=2 2/3', 8=2'
            const float full[9] = { 0, 0.55f, 1.0f, 0.35f, 0.75f, 0.15f, 0.45f, 0.08f, 0.55f };
            const float draw[9] = { 0, 0.9f, 0.85f, 0.7f, 0.6f, 0.4f, 0.55f, 0.25f, 0.4f };
            if (h >= 9) return h > 16 ? 0 : 0.15f / hf;
            return (wave == 39 ? full[h] : draw[h]);
        }
        if (wave >= 41 && wave <= 44) {
            const int form[4][2] = { { 1, 2 }, { 6, 11 }, { 3, 5 }, { 2, 4 } };
            const int a = form[wave - 41][0], b = form[wave - 41][1];
            float s = 0.15f / hf;
            if (h == 1) s += 0.8f;
            if (std::abs(h - a) <= 1) s += 0.9f;
            if (std::abs(h - b) <= 1) s += 0.7f;
            return s;
        }
        if (wave >= 91 && wave <= 96) {
            float s = std::exp(-hf / (3.0f + (float)((wave - 91) % 3)));
            if (wave == 92 && (h & 1) == 0) s *= 0.15f;          // pan pipe, hollow
            if (wave == 96 && (h & 1) == 0) s *= 0.35f;          // horn, odd-leaning
            if (wave == 91 && h > 4) s *= 0.2f;                  // flute
            return s;
        }
        return 0;
    }

    void makeTable(int index)
    {
        Slot& s = slot_[index];
        s.table = true;
        static const int harms[5] = { 256, 128, 64, 32, 16 };
        static const int N = 512;
        for (int m = 0; m < 5; ++m) {
            s.mip[m].assign((size_t)N, 0.0f);
            const int H = harms[m];
            for (int h = 1; h <= H; ++h) {
                const float a = harmAmp(index, h);
                if (a == 0.0f) continue;
                const float d = 6.2831853f * (float)h / (float)N;
                const float sd = std::sin(d), cd = std::cos(d);
                float sn = 0.0f, cs = 1.0f;
                for (int i = 0; i < N; ++i) {
                    s.mip[m][(size_t)i] += a * sn;
                    const float ns = sn * cd + cs * sd;
                    const float nc = cs * cd - sn * sd;
                    sn = ns; cs = nc;
                }
            }
            removeDcNorm(s.mip[m], 0.9f);
        }
        if (index == 2) s.wide = std::exp2(8.0f / 1200.0f);
        else if (index == 3) s.wide = std::exp2(6.0f / 1200.0f);
        else if (index == 12) s.wide = std::exp2(12.0f / 1200.0f);
    }

    static float urand(uint32_t& state)
    {
        state = state * 1664525u + 1013904223u;
        return ((state >> 8) & 0xFFFFFF) * (1.0f / 16777216.0f) * 2.0f - 1.0f;
    }

    void synthPcm(int index)
    {
        Slot& s = slot_[index];
        s.table = false;
        s.rate = 44100.0f;
        s.root = 60;
        const float sr = 44100.0f;
        uint32_t rng = 0xA341316Cu ^ (uint32_t)(index * 997);
        auto noise = [&]() { return urand(rng); };

        if (index >= 97) {
            s.pcm.assign(8192, 0.0f);
            float lp = 0, bp = 0;
            const float cut = 0.02f + 0.12f * (float)((index - 97) % 6);
            for (int i = 0; i < 8192; ++i) {
                const float x = noise();
                lp += cut * (x - lp);
                bp = x - lp;
                float y = (index == 98 || index == 103) ? lp : ((index == 104 || index == 105) ? bp : x * 0.7f + lp * 0.3f);
                if (index == 99 || index == 105) y *= 0.6f + 0.4f * std::sin(6.2831853f * (float)i / (180.0f + (float)(index * 17)));
                s.pcm[(size_t)i] = y;
            }
            const int fad = 400;
            for (int i = 0; i < fad; ++i) {
                const float a = (float)i / (float)fad;
                s.pcm[(size_t)i] = s.pcm[(size_t)i] * a + s.pcm[(size_t)(8192 - fad + i)] * (1.0f - a);
            }
            s.pcm.resize(8192 - (size_t)fad);
            removeDcNorm(s.pcm, 0.7f);
            s.loopA = 0;
            s.loopB = (int)s.pcm.size();
            return;
        }

        int n = 18000;
        float freq = 220.0f;
        bool loop = false;
        bool bell = false;
        bool key = false;
        bool attack = false;
        if (index == 35 || index == 36 || index == 69) { n = 22000; freq = (index == 36) ? 73.4f : 55.0f; s.root = 36; loop = true; }
        else if (index == 37 || index == 57 || index == 59 || index == 68) { n = 24000; freq = 164.8f; s.root = 52; loop = true; }
        else if (index == 38 || index == 56) { n = 26000; freq = 246.9f; s.root = 59; loop = true; }
        else if (index >= 61 && index <= 66) { n = 32000; freq = 440.0f * std::exp2(((index - 63) * 2) / 12.0f); bell = true; }
        else if (index == 70 || index == 71 || index == 72 || index == 73 || index == 89) { n = 28000; freq = 261.6f; key = true; loop = true; }
        else if (index >= 74) { n = 9000; freq = 300.0f + (float)((index * 37) % 400); attack = true; }
        else { n = 18000; freq = 180.0f * std::exp2(((index - 45) % 12) / 12.0f); }

        s.pcm.assign((size_t)n, 0.0f);
        if (bell) {
            const float ratio = 1.4f + 0.45f * (float)(index - 61);
            const float ix = 2.2f + 0.35f * (float)(index - 61);
            for (int i = 0; i < n; ++i) {
                const float t = (float)i / sr;
                const float env = std::exp(-t * (3.2f + 0.4f * (float)(index - 61)));
                const float m = std::sin(6.2831853f * freq * ratio * t) * ix * env;
                s.pcm[(size_t)i] = std::sin(6.2831853f * freq * t + m) * env;
            }
        } else if (key) {
            for (int i = 0; i < n; ++i) {
                const float t = (float)i / sr;
                float y = 0;
                for (int h = 1; h <= 12; ++h) {
                    const float dec = std::exp(-t * (2.0f + (float)h * 1.3f));
                    y += std::sin(6.2831853f * freq * (float)h * t) * dec / (float)h;
                }
                y += noise() * std::exp(-t * 80.0f) * 0.35f;
                s.pcm[(size_t)i] = y;
            }
        } else if (attack) {
            const float tone = 180.0f + (float)((index * 53) % 900);
            for (int i = 0; i < n; ++i) {
                const float t = (float)i / sr;
                const float env = std::exp(-t * (18.0f + (float)(index % 7)));
                float y = noise() * env;
                y += std::sin(6.2831853f * tone * t) * env * 0.55f;
                if (index % 4 == 0) y += std::sin(6.2831853f * tone * 2.3f * t) * env * 0.25f;
                s.pcm[(size_t)i] = y;
            }
        } else if (loop && (index == 35 || index == 36 || index == 37 || index == 38 || index == 56 || index == 57 || index == 59 || index == 68 || index == 69)) {
            const int period = std::max(8, (int)(sr / freq));
            for (int i = 0; i < period && i < n; ++i) s.pcm[(size_t)i] = noise();
            const float bright = (index == 37 || index == 57) ? 0.35f : 0.15f;
            // Loss per sample, not per period. 0.996 killed a bass in one cycle and the loop was silence.
            const bool bass = (index == 35 || index == 36 || index == 69);
            const float decay = bass ? 0.99992f : 0.99986f;
            for (int i = period; i < n; ++i) {
                const float a = s.pcm[(size_t)(i - period)];
                const float b = s.pcm[(size_t)(i - period + 1 < n ? i - period + 1 : i - period)];
                s.pcm[(size_t)i] = decay * ((1.0f - bright) * 0.5f * (a + b) + bright * a);
            }
            // The noise burst is louder than the string it excites. Scale to the body, then
            // limit the click, so a bass still has a note after the thump.
            double dc = 0;
            for (float x : s.pcm) dc += (double)x;
            dc /= (double)n;
            const int body0 = std::min(n - 2, period * 8);
            float body = 0;
            for (int i = 0; i < n; ++i) {
                s.pcm[(size_t)i] -= (float)dc;
                if (i >= body0) body = std::max(body, std::fabs(s.pcm[(size_t)i]));
            }
            if (body > 1.0e-6f) {
                const float g = 0.82f / body;
                for (float& x : s.pcm) {
                    x *= g;
                    if (x > 0.95f) x = 0.95f;
                    else if (x < -0.95f) x = -0.95f;
                }
            }
        } else {
            const float inh = 1.0f + 0.01f * (float)((index * 3) % 7);
            for (int i = 0; i < n; ++i) {
                const float t = (float)i / sr;
                float y = 0;
                const float parts[5] = { 1.0f, 2.71f, 5.15f, 8.4f, 11.2f };
                for (int h = 0; h < 5; ++h) {
                    const float dec = std::exp(-t * (4.0f + (float)h * 2.4f));
                    y += std::sin(6.2831853f * freq * parts[h] * inh * t) * dec / (1.0f + (float)h);
                }
                y += noise() * std::exp(-t * 60.0f) * 0.2f;
                s.pcm[(size_t)i] = y;
            }
        }
        fadeEnds(s.pcm, 16, loop ? 8 : 64);
        removeDcNorm(s.pcm, 0.9f);
        if (loop && (int)s.pcm.size() > 2000) {
            s.loopA = (int)s.pcm.size() / 4;
            s.loopB = (int)s.pcm.size() - 8;
        }
    }

    void generate()
    {
        for (int i = 0; i < kWaves; ++i) {
            if (isTableWave(i)) makeTable(i);
            else synthPcm(i);
        }
    }

    static int indexFromName(const std::string& path)
    {
        const auto sl = path.find_last_of('/');
        const std::string base = (sl == std::string::npos) ? path : path.substr(sl + 1);
        int v = 0, digits = 0;
        for (size_t i = 0; i < base.size(); ++i) {
            if (base[i] < '0' || base[i] > '9') break;
            v = v * 10 + (base[i] - '0');
            ++digits;
            if (digits > 4) return -1;
        }
        if (digits == 0 || v < 1 || v > kWaves) return -1;
        return v - 1;
    }

    static bool endsNoCase(const std::string& s, const char* ext)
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

    void takeWav(const std::string& path)
    {
        const int idx = indexFromName(path);
        if (idx < 0) return;
        std::vector<uint8_t> bytes;
        if (!mpc::readFile(path, bytes) || bytes.size() < 44 || bytes.size() > 16u * 1024u * 1024u) return;
        dsp::WavData w;
        if (!dsp::parseWav(bytes, w) || w.numFrames() < 8) return;
        size_t frames = w.numFrames();
        if (frames > 44100u * 6u) frames = 44100u * 6u;
        Slot s;
        s.table = false;
        s.rate = (float)w.sampleRate;
        s.root = 60;
        s.pcm.resize(frames);
        const int ch = w.numChannels();
        for (size_t i = 0; i < frames; ++i) {
            float y = w.channels[0][i];
            if (ch > 1) y = 0.5f * (y + w.channels[1][i]);
            s.pcm[i] = y;
        }
        int loopA = 0, loopB = 0, root = 60;
        for (size_t p = 12; p + 8 <= bytes.size();) {
            if (std::memcmp(bytes.data() + p, "smpl", 4) == 0) {
                const size_t body = p + 8;
                if (body + 36 <= bytes.size()) {
                    auto u32 = [&](size_t q) {
                        return (uint32_t)bytes[q] | ((uint32_t)bytes[q + 1] << 8) | ((uint32_t)bytes[q + 2] << 16) | ((uint32_t)bytes[q + 3] << 24);
                    };
                    root = (int)u32(body + 12);
                    const uint32_t nloops = u32(body + 28);
                    if (nloops >= 1 && body + 52 <= bytes.size()) {
                        loopA = (int)u32(body + 44);
                        loopB = (int)u32(body + 48);
                    }
                }
                break;
            }
            const uint32_t len = (uint32_t)bytes[p + 4] | ((uint32_t)bytes[p + 5] << 8) | ((uint32_t)bytes[p + 6] << 16) | ((uint32_t)bytes[p + 7] << 24);
            p = p + 8 + len + (len & 1u);
        }
        if (root >= 0 && root <= 127) s.root = root;
        if (loopB > loopA + 8 && loopA >= 0 && loopB <= (int)frames) { s.loopA = loopA; s.loopB = loopB; }
        else if ((int)frames > 8000) { s.loopA = (int)frames * 3 / 4; s.loopB = (int)frames; }
        removeDcNorm(s.pcm, 0.9f);
        slot_[idx] = std::move(s);
    }

    void takePcm(const std::string& dir)
    {
        std::vector<uint8_t> pcm, idxb;
        if (!mpc::readFile(dir + "/waves.pcm", pcm) || pcm.size() < 4) return;
        if (!mpc::readFile(dir + "/waves.idx", idxb)) return;
        std::string text(reinterpret_cast<const char*>(idxb.data()), idxb.size());
        const int16_t* src = reinterpret_cast<const int16_t*>(pcm.data());
        const int samples = (int)(pcm.size() / 2);
        size_t i = 0;
        while (i < text.size()) {
            while (i < text.size() && (text[i] == '\n' || text[i] == '\r')) ++i;
            if (i >= text.size() || text[i] == '#') {
                while (i < text.size() && text[i] != '\n') ++i;
                continue;
            }
            int index = 0, offset = 0, count = 0, rate = 44100, root = 60, loopA = 0, loopB = 0;
            int got = 0;
            auto eat = [&](int& dst) {
                while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) ++i;
                if (i >= text.size() || text[i] == '\n' || text[i] == '\r') return false;
                int sign = 1;
                if (text[i] == '-') { sign = -1; ++i; }
                if (i >= text.size() || text[i] < '0' || text[i] > '9') return false;
                int v = 0;
                while (i < text.size() && text[i] >= '0' && text[i] <= '9') { v = v * 10 + (text[i] - '0'); ++i; }
                dst = v * sign;
                ++got;
                return true;
            };
            if (eat(index) && eat(offset) && eat(count) && eat(rate) && eat(root) && eat(loopA) && eat(loopB) && got == 7) {
                if (index >= 0 && index < kWaves && offset >= 0 && count > 8 && offset + count <= samples) {
                    Slot s;
                    s.table = false;
                    s.pcm.resize((size_t)count);
                    for (int k = 0; k < count; ++k) s.pcm[(size_t)k] = src[offset + k] / 32768.0f;
                    s.rate = (float)(rate > 1000 ? rate : 44100);
                    s.root = clampi(root, 0, 127);
                    if (loopB > loopA + 8 && loopB <= count) { s.loopA = loopA; s.loopB = loopB; }
                    removeDcNorm(s.pcm, 0.9f);
                    slot_[index] = std::move(s);
                }
            }
            while (i < text.size() && text[i] != '\n') ++i;
        }
    }

    void loadUser(const std::string& folder)
    {
        std::vector<std::string> dirs;
        candidateDirs(folder, dirs);
#ifndef _WIN32
        std::vector<std::string> files, subs;
        listDir("/media", files, &subs);
        for (const std::string& s : subs) {
            dirs.push_back(s + "/Palettz Samples");
            dirs.push_back(s + "/Palettz Samples/Waves");
            std::vector<std::string> f2, s2;
            listDir(s, f2, &s2);
            int n = 0;
            for (const std::string& t : s2) {
                if (++n > 24) break;
                dirs.push_back(t + "/Palettz Samples");
                dirs.push_back(t + "/Palettz Samples/Waves");
            }
        }
#endif
        for (const std::string& d : dirs) takePcm(d);
        for (const std::string& d : dirs) {
            std::vector<std::string> dirFiles;
            listDir(d, dirFiles, nullptr);
            for (const std::string& f : dirFiles) if (endsNoCase(f, ".wav")) takeWav(f);
        }
    }

    void commit()
    {
        size_t total = 0;
        for (int i = 0; i < kWaves; ++i) {
            if (slot_[i].table) total += 5u * 512u;
            else total += slot_[i].pcm.size();
        }
        mem_.assign(total, 0.0f);
        size_t at = 0;
        for (int i = 0; i < kWaves; ++i) {
            Wave& w = wave[i];
            w = Wave();
            const Slot& s = slot_[i];
            w.wideRatio = s.wide;
            w.rate = s.rate > 1000.0f ? s.rate : 44100.0f;
            w.root = s.root;
            w.rootHz = 440.0f * std::exp2(((float)s.root - 69.0f) / 12.0f);
            if (s.table) {
                w.table = true;
                w.mipN = 512;
                static const int harms[5] = { 256, 128, 64, 32, 16 };
                for (int m = 0; m < 5; ++m) {
                    w.mipH[m] = harms[m];
                    if (s.mip[m].size() == 512) std::memcpy(mem_.data() + at, s.mip[m].data(), 512 * sizeof(float));
                    w.mip[m] = mem_.data() + at;
                    at += 512;
                }
            } else if (!s.pcm.empty()) {
                std::memcpy(mem_.data() + at, s.pcm.data(), s.pcm.size() * sizeof(float));
                w.pcm = mem_.data() + at;
                w.n = (int)s.pcm.size();
                w.loopA = s.loopA;
                w.loopB = s.loopB;
                at += s.pcm.size();
            }
        }
        for (int i = 0; i < kWaves; ++i) slot_[i] = Slot();
    }
};

} // namespace pal

#endif
