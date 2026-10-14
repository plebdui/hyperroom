// Checks the sound engine on its own (no host):
//   g++ -std=c++17 -O2 -Wall -I. tests/engine_test.cpp -o engine_test && ./engine_test
#include "Engine.hpp"
#include "Presets.hpp"
#include <cstdio>

using namespace hr;

static int fails = 0;
#define CHECK(c, ...) do { std::printf((c) ? "ok:   " : "FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); if (!(c)) ++fails; } while (0)

struct Rig {
    float params[kParamCount];
    Engine e{params};
    float sr = 48000;
    bool clean = true;
    Rig()
    {
        for (int i = 0; i < kParamCount; ++i) params[i] = paramDefault(i);
        params[kMix] = 1;  // wet only
        e.setSampleRate(sr);
    }
    // a click, then `seconds`; returns the output (left)
    std::vector<float> impulse(float seconds, std::vector<float>* right = nullptr)
    {
        e.reset();
        const int n = (int)(seconds * sr);
        std::vector<float> out(n), outR(n);
        std::vector<float> in(n, 0.0f);
        in[0] = 1;
        for (int i = 0; i < n; i += 256) {
            const int k = std::min(256, n - i);
            e.process(&in[i], &in[i], &out[i], &outR[i], k);
        }
        for (float v : out) clean &= std::isfinite(v);
        if (right) *right = outR;
        return out;
    }
    // energy (dB) between two times
    static float energy(const std::vector<float>& x, float sr, float t0, float t1)
    {
        double e = 0;
        for (int i = (int)(t0 * sr); i < (int)(t1 * sr) && i < (int)x.size(); ++i) e += x[i] * x[i];
        return 10 * std::log10(e / ((t1 - t0) * sr) + 1e-20);
    }
};

int main()
{
    // the shapes come out right
    const Library& L = library();
    CHECK(L[11].walls() == 6 && L[11].faces.size() == 6, "cube: 6 walls");
    CHECK(L[17].walls() == 8 && L[17].faces.size() == 24 && L[17].edges.size() == 32, "tesseract: 8 cells, 24 squares, 32 edges");
    CHECK(L[19].faces.size() == 96, "24-cell: 96 faces");

    // decay: drops about 60 dB over DECAY seconds
    {
        Rig r;
        r.params[kDecay] = 2;
        r.params[kWalls] = 0;
        r.params[kSpin] = 0;
        auto y = r.impulse(4);
        const float e1 = Rig::energy(y, r.sr, 0.2f, 0.4f), e2 = Rig::energy(y, r.sr, 1.2f, 1.4f);
        const float rt = 60 / ((e1 - e2) / 1.0f);
        CHECK(r.clean, "impulse: no NaN");
        CHECK(rt > 1.4f && rt < 2.8f, "DECAY 2 s: measured %.2f s", rt);
        float peak = 0;
        for (float v : y) peak = std::max(peak, std::fabs(v));
        CHECK(peak > 0.02f && peak < 1.0f, "impulse peak %.3f", peak);
    }
    // a long decay stays stable
    {
        Rig r;
        r.params[kDecay] = 30;
        r.params[kSpin] = 2;
        r.params[kMode] = 2;
        auto y = r.impulse(10);
        float late = 0;
        for (int i = (int)(9 * r.sr); i < (int)y.size(); ++i) late = std::max(late, std::fabs(y[i]));
        CHECK(r.clean && late < 0.5f, "30 s decay, fast 4D spin: stable (late peak %.4f)", late);
    }
    // the shape changes the sound: line lengths and echo pattern
    {
        auto lens = [](int mode, float sides) {
            Rig r;
            r.params[kMode] = (float)mode;
            r.params[kSides] = sides;
            r.params[kSpin] = 0;
            r.impulse(0.05f);
            std::vector<float> l;
            for (int i = 0; i < kLines; ++i) l.push_back(r.e.lineLength(i));
            return l;
        };
        auto spread = [](const std::vector<float>& l) {
            float lo = 1e9f, hi = 0;
            for (int i = 0; i < kLines; ++i) {  // undo the fixed spread: just the shape's widths
                lo = std::min(lo, l[i]);
                hi = std::max(hi, l[i]);
            }
            return hi / lo;
        };
        const auto tri = lens(0, 0), circ = lens(0, 1), cube = lens(1, 2.0f / 6), pyr = lens(1, 1.0f / 6), tess = lens(2, 1.0f / 3);
        CHECK(tri != circ && cube != pyr && cube != tess, "triangle/circle, cube/pyramid, cube/tesseract give different tails");
        std::printf("      line spread: tri %.2f circle %.2f pyramid %.2f cube %.2f tesseract %.2f\n", spread(tri), spread(circ), spread(pyr), spread(cube), spread(tess));
        // early echoes: the cube's first 80 ms differ from the pyramid's
        Rig a, b;
        a.params[kSides] = 2.0f / 6;
        b.params[kSides] = 1.0f / 6;
        a.params[kSpin] = b.params[kSpin] = 0;
        a.params[kWalls] = b.params[kWalls] = 1;
        auto ya = a.impulse(0.08f), yb = b.impulse(0.08f);
        double diff = 0, tot = 0;
        for (size_t i = 0; i < ya.size(); ++i) { diff += (ya[i] - yb[i]) * (ya[i] - yb[i]); tot += ya[i] * ya[i]; }
        CHECK(diff > 0.2 * tot, "cube and pyramid echoes differ (%.0f%%)", 100 * diff / tot);
    }
    // sweeping MORPH through a mixed playlist with a tone in: no clicks, no blow-up
    {
        Rig r;
        r.params[kPlaylist] = 1;
        r.params[kSlots] = 4;
        r.params[kSlot0 + 3] = 8;  // + circle
        r.params[kMix] = 0.5f;
        const int n = (int)(6 * r.sr);
        float ph = 0, worst = 0, prev = 0, peak = 0;
        bool clean = true;
        float in[64], ol[64], orr[64];
        for (int i = 0; i < n; i += 64) {
            r.params[kMorph] = 0.5f - 0.5f * std::cos(6.2831853f * i / n * 2);  // there and back twice
            for (int k = 0; k < 64; ++k) { in[k] = 0.3f * std::sin(ph); ph += 6.2831853f * 220 / r.sr; }
            r.e.process(in, in, ol, orr, 64);
            for (int k = 0; k < 64; ++k) {
                clean &= std::isfinite(ol[k]);
                if (i > r.sr) worst = std::max(worst, std::fabs(ol[k] - prev));
                peak = std::max(peak, std::fabs(ol[k]));
                prev = ol[k];
            }
        }
        CHECK(clean && peak < 1.5f, "morph sweep square>cube>tesseract>circle: stable (peak %.2f)", peak);
        CHECK(worst < 0.15f, "morph sweep: no clicks (largest step %.3f)", worst);
    }
    // LFO wired to SIDES moves the shape
    {
        Rig r;
        r.params[linkParam(destIndex(kSides))] = 0.5f;
        r.params[kLfoRate] = 2;
        Live l1, l2;
        r.impulse(0.1f);
        r.e.live(l1);
        r.impulse(0.3f);
        r.e.live(l2);
        CHECK(l1.value[0] != l2.value[0], "LFO > SIDES moves it (%.2f -> %.2f)", l1.value[0], l2.value[0]);
    }
    // every preset: plays a few seconds of drum-like hits, stays clean and sensible
    for (int i = 0; i < (int)presets().size(); ++i) {
        Rig r;
        presetValues(i, r.params);
        float in[256], ol[256], orr[256], peak = 0;
        bool clean = true;
        uint32_t seed = 7;
        for (int b = 0; b < (int)(4 * r.sr / 256); ++b) {
            for (int k = 0; k < 256; ++k) {
                const int n = b * 256 + k;
                seed = seed * 1664525u + 1013904223u;
                in[k] = (n % 24000 < 2400) ? 0.4f * ((seed >> 8) / 8388608.0f - 1) * std::exp(-(n % 24000) / 300.0f) : 0;
            }
            r.e.setTransport(true, b * 256 / r.sr * 2, 120);
            r.e.process(in, in, ol, orr, 256);
            for (int k = 0; k < 256; ++k) {
                clean &= std::isfinite(ol[k]) && std::isfinite(orr[k]);
                peak = std::max(peak, std::max(std::fabs(ol[k]), std::fabs(orr[k])));
            }
        }
        CHECK(clean && peak > 0.05f && peak < 1.2f, "preset %-17s clean (peak %.2f)", presets()[i].name, peak);
    }
    std::printf(fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails ? 1 : 0;
}
