// Every parameter: its range, default and how a knob turns through it. Shared
// by the sound engine, the plugin (what the host sees) and the window.
// The order is fixed: hosts save parameters by number (add new ones at the end).
#pragma once

#include "Geometry.hpp"
#include <algorithm>
#include <cmath>
#include <string>

namespace hr {

static constexpr int kMaxSlots = 8;

enum Param {
    kMode = 0, kSides,                       // 2D / 3D / 4D, and SIDES: through that mode's shapes (between two = a morph)
    kPlaylist, kMorph, kSlots, kSlot0,       // PLAYLIST on: MORPH goes through the slots in order instead
    kSize = kSlot0 + kMaxSlots, kDecay, kPredelay, kDamp, kWidth, kWalls, kSpin, kMix,
    kListenX, kListenZ,                      // where you stand: the ring on the floor (left/right, back/front)
    kViewMode,                               // what the window shows: ROOM, STARS, FIELD (saved, not automated)
    kLfoRate, kLfoWave, kLfoSync, kLfoDiv,
    kLinkBase,                               // then how much the LFO moves each of kDests
};

// knobs the LFO can be wired to
static const int kDests[] = {kSides, kMorph, kSize, kDecay, kPredelay, kDamp, kWidth, kWalls, kSpin, kMix, kLfoRate};
static constexpr int kNumDests = sizeof(kDests) / sizeof(kDests[0]);
static constexpr int kParamCount = kLinkBase + kNumDests;

inline int linkParam(int d) { return kLinkBase + d; }
inline bool isLink(int p) { return p >= kLinkBase && p < kParamCount; }
inline int destIndex(int p)
{
    for (int d = 0; d < kNumDests; ++d)
        if (kDests[d] == p) return d;
    return -1;
}

enum Curve { kLin, kLog, kSquare };
enum Kind { kKnob, kInt, kSwitch, kChoice };

struct ParamInfo {
    const char* name;    // what the host shows
    const char* symbol;
    const char* caption; // on the knob
    const char* unit;
    float min, max, def;
    Curve curve;
    Kind kind;
};

static const char* const kViewNames[3] = {"ROOM", "STARS", "FIELD"};
static const char* const kLfoWaves[5] = {"SINE", "TRIANGLE", "SAW", "SQUARE", "DRIFT"};
// LFO SYNC: note lengths, and how many beats each is (reverbs like slow ones, so bars too)
static const char* const kDivNames[12] = {"8 BARS", "4 BARS", "2 BARS", "1 BAR", "1/2", "1/4", "1/8", "1/16", "1/4T", "1/8T", "1/4.", "1/8."};
static const double kDivBeats[12] = {32, 16, 8, 4, 2, 1, 0.5, 0.25, 2.0 / 3, 1.0 / 3, 1.5, 0.75};

static const ParamInfo kInfo[kLinkBase] = {
    {"Mode", "mode", "MODE", "", 0, 2, 1, kLin, kChoice},
    {"Sides", "sides", "SIDES", "", 0, 1, 2.0f / 6, kLin, kKnob},
    {"Playlist", "playlist", "PLAYLIST", "", 0, 1, 0, kLin, kSwitch},
    {"Morph", "morph", "MORPH", "%", 0, 1, 0, kLin, kKnob},
    {"Slots", "slots", "SLOTS", "", 1, kMaxSlots, 3, kLin, kInt},
    {"Slot 1", "slot1", "SLOT", "", 0, kNumShapes - 1, 1, kLin, kChoice},    // SQUARE
    {"Slot 2", "slot2", "SLOT", "", 0, kNumShapes - 1, 11, kLin, kChoice},   // CUBE
    {"Slot 3", "slot3", "SLOT", "", 0, kNumShapes - 1, 17, kLin, kChoice},   // TESSERACT
    {"Slot 4", "slot4", "SLOT", "", 0, kNumShapes - 1, 10, kLin, kChoice},
    {"Slot 5", "slot5", "SLOT", "", 0, kNumShapes - 1, 10, kLin, kChoice},
    {"Slot 6", "slot6", "SLOT", "", 0, kNumShapes - 1, 10, kLin, kChoice},
    {"Slot 7", "slot7", "SLOT", "", 0, kNumShapes - 1, 10, kLin, kChoice},
    {"Slot 8", "slot8", "SLOT", "", 0, kNumShapes - 1, 10, kLin, kChoice},
    {"Size", "size", "SIZE", "m", 2, 60, 14, kLog, kKnob},
    {"Decay", "decay", "DECAY", "s", 0.2f, 30, 2.5f, kLog, kKnob},
    {"Pre-delay", "predelay", "PRE", "ms", 0, 250, 12, kSquare, kKnob},
    {"Damp", "damp", "DAMP", "%", 0, 1, 0.4f, kLin, kKnob},
    {"Width", "width", "WIDTH", "%", 0, 1, 0.9f, kLin, kKnob},
    {"Walls", "walls", "WALLS", "%", 0, 1, 0.6f, kLin, kKnob},
    {"Spin", "spin", "SPIN", "Hz", 0, 2, 0.06f, kSquare, kKnob},
    {"Mix", "mix", "MIX", "%", 0, 1, 0.35f, kLin, kKnob},
    {"Listener X", "listen_x", "X", "", -1, 1, 0, kLin, kKnob},
    {"Listener Z", "listen_z", "Z", "", -1, 1, 0, kLin, kKnob},
    {"View", "view", "VIEW", "", 0, 2, 0, kLin, kChoice},
    {"LFO Rate", "lfo_rate", "RATE", "Hz", 0.01f, 10, 0.15f, kLog, kKnob},
    {"LFO Wave", "lfo_wave", "WAVE", "", 0, 4, 0, kLin, kChoice},
    {"LFO Sync", "lfo_sync", "SYNC", "", 0, 1, 0, kLin, kSwitch},
    {"LFO Division", "lfo_div", "RATE", "", 0, 11, 3, kLin, kChoice},
};

inline const ParamInfo& info(int p)
{
    static const ParamInfo link = {"", "", "", "", -1, 1, 0, kLin, kKnob};
    return p < 0 || p >= kLinkBase ? link : kInfo[p];
}
inline std::string paramName(int p) { return isLink(p) ? std::string("LFO > ") + kInfo[kDests[p - kLinkBase]].name : info(p).name; }
inline std::string paramSymbol(int p) { return isLink(p) ? std::string("lfo_") + kInfo[kDests[p - kLinkBase]].symbol : info(p).symbol; }
inline float paramMin(int p) { return info(p).min; }
inline float paramMax(int p) { return info(p).max; }
inline float paramDefault(int p) { return info(p).def; }

// value <-> position on the knob (0..1)
inline float toNorm(int p, float v)
{
    const float lo = paramMin(p), hi = paramMax(p);
    const Curve c = info(p).curve;
    float n;
    if (c == kLog) n = std::log(std::max(v, lo) / lo) / std::log(hi / lo);
    else if (c == kSquare) n = std::sqrt(std::max(v - lo, 0.0f) / (hi - lo));
    else n = (v - lo) / (hi - lo);
    return std::clamp(n, 0.0f, 1.0f);
}
inline float fromNorm(int p, float n)
{
    n = std::clamp(n, 0.0f, 1.0f);
    const float lo = paramMin(p), hi = paramMax(p);
    const Curve c = info(p).curve;
    if (c == kLog) return lo * std::pow(hi / lo, n);
    if (c == kSquare) return lo + (hi - lo) * n * n;
    return lo + (hi - lo) * n;
}

// the shape list
inline int slotCount(const float* P) { return std::clamp((int)std::lround(P[kSlots]), 1, kMaxSlots); }
inline int slotShape(const float* P, int i) { return std::clamp((int)std::lround(P[kSlot0 + i]), 0, kNumShapes - 1); }
inline int modeOf(const float* P) { return std::clamp((int)std::lround(P[kMode]), 0, kNumModes - 1); }

// which two shapes, and how far between, for SIDES / MORPH where they are now
// (sides, morph: as the LFO has moved them)
inline Blend blendAt(const float* P, float sides, float morph)
{
    Blend b;
    float pos;
    int n;
    if (P[kPlaylist] > 0.5f) {
        n = slotCount(P);
        pos = std::clamp(morph, 0.0f, 1.0f) * (n - 1);
    } else {
        const int m = modeOf(P);
        n = kModeFirst[m + 1] - kModeFirst[m];
        pos = std::clamp(sides, 0.0f, 1.0f) * (n - 1);
    }
    const int i0 = std::min((int)pos, n - 1), i1 = std::min(i0 + 1, n - 1);
    b.t = i1 == i0 ? 0 : pos - i0;
    b.posA = i0;
    if (P[kPlaylist] > 0.5f) {
        b.a = slotShape(P, i0);
        b.b = slotShape(P, i1);
    } else {
        b.a = kModeFirst[modeOf(P)] + i0;
        b.b = kModeFirst[modeOf(P)] + i1;
    }
    return b;
}

} // namespace hr
