// The factory presets. Each lists only what it changes; everything else is
// the default. Between them they use every feature: all three modes, SIDES,
// the playlist and MORPH, every ROOM fader, the listener, all three views,
// all five LFO waves free and synced, and the LFO wired to every target.
#pragma once

#include "Params.hpp"
#include <vector>

namespace hr {

struct PresetValue {
    int param;
    float value;
};
struct Preset {
    const char* name;
    std::vector<PresetValue> values;
};

// shape numbers (Geometry.hpp's list) and SIDES positions in each mode's list
enum : int { TRI = 0, SQR, PENT, HEX, HEPT, OCT, DEC, DODG, CIRC, TET, PYR, CUBE, OCTA, DODE, ICOS, SPHR, CELL5, TESS, CELL16, CELL24 };
inline float sides(int shape)
{
    const int m = Library::modeOf(shape), n = kModeFirst[m + 1] - kModeFirst[m];
    return (float)(shape - kModeFirst[m]) / (n - 1);
}
// how much the LFO moves a target (-1..1)
inline PresetValue lfo(int target, float amount) { return {linkParam(destIndex(target)), amount}; }

inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list = {
        {"INIT ROOM", {}},
        {"STEEL PLATE", {{kMode, kPlate}, {kSides, sides(SQR)}, {kSize, 6}, {kDecay, 3.5f}, {kDamp, 0.15f}, {kWalls, 0.3f},
                         {kSpin, 0.15f}, {kMix, 0.3f}, {kWidth, 1}, {kLfoWave, 1}, {kLfoRate, 0.2f}, lfo(kSpin, 0.4f)}},
        {"BRASS DRUM", {{kMode, kPlate}, {kSides, sides(CIRC)}, {kSize, 8}, {kDecay, 1.8f}, {kDamp, 0.3f}, {kWalls, 0.8f},
                        {kSpin, 0.02f}, {kListenX, 0.4f}, {kListenZ, 0.3f}, {kLfoRate, 0.08f}, lfo(kSize, 0.12f)}},
        {"TRIANGLE WASH", {{kMode, kPlate}, {kSides, sides(TRI)}, {kSize, 12}, {kDecay, 6}, {kPredelay, 40}, {kDamp, 0.5f},
                           {kMix, 0.4f}, {kViewMode, 2}, {kLfoRate, 0.05f}, lfo(kMix, 0.15f)}},
        {"STONE CHAMBER", {{kMode, kRoom}, {kSides, sides(TET)}, {kSize, 18}, {kDecay, 3}, {kPredelay, 20}, {kDamp, 0.55f},
                           {kWalls, 0.7f}, {kListenX, -0.5f}, {kListenZ, -0.3f}, {kViewMode, 1}}},
        {"HALLWAY CLAP", {{kMode, kRoom}, {kSides, sides(CUBE)}, {kSize, 10}, {kDecay, 1.2f}, {kDamp, 0.25f}, {kWalls, 1},
                          {kSpin, 0.03f}, {kListenX, 0.6f}, {kViewMode, 1}}},
        {"ICO CATHEDRAL", {{kMode, kRoom}, {kSides, sides(ICOS)}, {kSize, 55}, {kDecay, 9}, {kPredelay, 60}, {kDamp, 0.45f},
                           {kWidth, 1}, {kWalls, 0.4f}, {kSpin, 0.03f}, {kMix, 0.4f}, {kLfoRate, 0.03f}, lfo(kDecay, 0.15f)}},
        {"HYPERCUBE DRIFT", {{kMode, kHyper}, {kSides, sides(TESS)}, {kSize, 30}, {kDecay, 7}, {kDamp, 0.35f}, {kSpin, 0.35f},
                             {kMix, 0.45f}, {kLfoWave, 4}, {kLfoRate, 0.05f}, lfo(kSides, 0.35f), lfo(kLfoRate, 0.3f)}},
        {"24-CELL CLOUD", {{kMode, kHyper}, {kSides, sides(CELL24)}, {kSize, 40}, {kDecay, 20}, {kPredelay, 30}, {kDamp, 0.6f},
                           {kWalls, 0.25f}, {kSpin, 0.8f}, {kMix, 0.5f}, {kViewMode, 2}, {kLfoWave, 1}, {kLfoRate, 0.1f},
                           lfo(kDamp, 0.25f), lfo(kWidth, -0.3f)}},
        {"DIMENSION SHIFT", {{kPlaylist, 1}, {kSlots, 4}, {kSlot0, TRI}, {kSlot0 + 1, CUBE}, {kSlot0 + 2, TESS}, {kSlot0 + 3, CELL24},
                             {kMorph, 0.5f}, {kSize, 20}, {kDecay, 4}, {kMix, 0.4f}, {kLfoWave, 1}, {kLfoSync, 1}, {kLfoDiv, 2},
                             lfo(kMorph, 0.5f)}},
        {"GATED DIMENSIONS", {{kPlaylist, 1}, {kSlots, 3}, {kSlot0, SPHR}, {kSlot0 + 1, CELL5}, {kSlot0 + 2, CIRC}, {kMorph, 0.25f},
                              {kSize, 16}, {kDecay, 2.2f}, {kWalls, 0.6f}, {kMix, 0.35f}, {kViewMode, 1}, {kLfoWave, 3},
                              {kLfoSync, 1}, {kLfoDiv, 5}, lfo(kMorph, 0.25f), lfo(kPredelay, 0.2f), lfo(kWalls, 0.3f)}},
        {"POLYGON SWEEP", {{kPlaylist, 1}, {kSlots, 6}, {kSlot0, PENT}, {kSlot0 + 1, HEX}, {kSlot0 + 2, HEPT}, {kSlot0 + 3, OCT},
                           {kSlot0 + 4, DEC}, {kSlot0 + 5, DODG}, {kMorph, 0.5f}, {kSize, 9}, {kDecay, 2.8f}, {kDamp, 0.2f},
                           {kMix, 0.35f}, {kLfoWave, 2}, {kLfoSync, 1}, {kLfoDiv, 1}, lfo(kMorph, 0.5f)}},
    };
    return list;
}

// every parameter's value in preset i (the ones it doesn't list stay at their defaults)
inline void presetValues(int i, float* out)
{
    for (int p = 0; p < kParamCount; ++p) out[p] = paramDefault(p);
    const auto& list = presets();
    if (i < 0 || i >= (int)list.size()) return;
    for (const PresetValue& v : list[i].values) out[v.param] = v.value;
}

} // namespace hr
