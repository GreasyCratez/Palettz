// dump_waves.cpp - writes the shape of each built-in wave as JSON, for the skin's wave windows.
//
// SPDX-License-Identifier: MIT
//
// Build tool only (tools/build_all.py compiles and runs it on the PC). Not part of the plugin.
// Table waves: one cycle, 64 points. PCM waves: 64 columns of min / max over the whole sample.

#include "pal_waves.h"

#include <algorithm>
#include <cstdio>

int main(int argc, char** argv)
{
    if (argc < 2) { std::fprintf(stderr, "usage: dump_waves out.json\n"); return 2; }
    static pal::WaveBank bank;
    bank.build("");
    FILE* f = std::fopen(argv[1], "w");
    if (!f) return 1;
    const int cols = 64;
    std::fprintf(f, "{\"waves\": [\n");
    for (int i = 0; i < pal::kWaves; ++i) {
        const pal::Wave& w = bank.wave[i];
        const float* src = w.table ? w.mip[0] : w.pcm;
        const int n = w.table ? w.mipN : w.n;
        float peak = 1e-6f;
        for (int k = 0; src && k < n; ++k) peak = std::max(peak, std::fabs(src[k]));
        std::fprintf(f, " {\"name\": \"%s\", \"table\": %s, \"loop\": %s, \"lo\": [", pal::waveName(i),
                     w.table ? "true" : "false", (w.table || w.loopB > 0) ? "true" : "false");
        std::vector<float> lo((size_t)cols, 0.0f), hi((size_t)cols, 0.0f);
        for (int c = 0; src && n > 0 && c < cols; ++c) {
            int a = (int)((long long)c * n / cols), b = (int)((long long)(c + 1) * n / cols);
            if (b <= a) b = a + 1;
            float mn = 1.0f, mx = -1.0f;
            for (int k = a; k < b && k < n; ++k) { mn = std::min(mn, src[k] / peak); mx = std::max(mx, src[k] / peak); }
            if (mn > mx) mn = mx = 0.0f;
            lo[(size_t)c] = mn; hi[(size_t)c] = mx;
        }
        for (int c = 0; c < cols; ++c) std::fprintf(f, "%s%.3f", c ? "," : "", (double)lo[(size_t)c]);
        std::fprintf(f, "], \"hi\": [");
        for (int c = 0; c < cols; ++c) std::fprintf(f, "%s%.3f", c ? "," : "", (double)hi[(size_t)c]);
        std::fprintf(f, "]}%s\n", i + 1 < pal::kWaves ? "," : "");
    }
    std::fprintf(f, "]}\n");
    std::fclose(f);
    return 0;
}
