// The sound. Plain C++ (no plugin framework), so tests can run it directly.
//
// The shape is the room, and it decides the sound in four ways:
//  - WALL ECHOES: one echo per wall. The sound starts just off-centre and you
//    listen from the ring (the middle unless you move it); each wall's echo is
//    the sound's mirror image in that wall (like a reflection in a mirror): how
//    far away the image is sets when you hear it, which side it's on sets where
//    it pans.
//  - SECOND BOUNCES: off a wall, then a neighbouring one (corners) or the one
//    facing it. Facing walls that are truly parallel (cube, square, hexagon,
//    tesseract) ring loudest: the "ping-ping-ping" flutter of parallel walls.
//  - THE TAIL: 16 delay lines feeding back into each other (a feedback delay
//    network). Line i is as long as a sound ray fired from the source in
//    direction i travels in two bounces. Round rooms send every ray back the
//    same way (even lengths: ringing, focused); boxes give a regular pattern;
//    pointy rooms scatter them (uneven lengths: grainy).
//  - FLUTTER: walls that squarely face each other (even-sided shapes, and
//    most of all round ones, which send everything back to the middle at once)
//    ping back and forth like clapping in a bare hallway. Odd-sided and pointy
//    shapes have no facing walls, so they don't.
//  - CORNERS SCATTER: the pointier the room (nearest wall close in), the more
//    the sound is smeared before the tail, so pointy rooms wash, round ones stay sharp.
// The room turns (SPIN), so walls slowly move: echoes drift and pan, the tail
// shimmers. 4D rooms turn through the 4th dimension too, so they move most.
// Morphing between two shapes crossfades their echoes and slides the tail's
// lengths from one to the other.
#pragma once

#include "Params.hpp"
#include <cstdint>
#include <cstring>
#include <vector>

namespace hr {

static constexpr int kLines = 16;
static constexpr int kMaxTaps = 128;  // first bounces plus second ones (24-cell: 24 + 96)
static constexpr int kTick = 32;      // the shape, links and lengths are worked out every 32 samples
static constexpr float kSound = 343;  // m/s

// what the window shows, copied out after every block
struct Live {
    float value[kNumDests];  // each linkable knob as the LFO has it now
    float lfo = 0, lfoPhase = 0;
    Pose pose;
    Blend blend;
    float in = 0, out = 0;   // levels
    V4 listener;             // where you're listening from, kept inside the room
    // the echoes of the shape you mostly hear (for STARS): when each arrives, from where, how loud,
    // and for a second bounce, which first bounce it came from (-1: it is one)
    int echoes = 0;
    float echoMs[kMaxTaps], echoGain[kMaxTaps];
    V4 echoDir[kMaxTaps];
    int echoParent[kMaxTaps];
    float flutter = 0, flutterMs = 0;  // walls pinging back and forth: how much, and how often
};

class Engine {
public:
    explicit Engine(const float* params)
        : P(params)
    {
        for (int i = 0; i < kLines; ++i) {
            // lengths spread out so no two lines ring together
            fSpread[i] = 0.93f + 0.14f * std::fmod(i * 0.6180340f + 0.11f, 1.0f);
            fModRate[i] = 0.11f + 0.071f * i;
        }
        setSampleRate(48000);
    }

    void setSampleRate(float sr)
    {
        if (sr == fSr && !fIn[0].empty()) return;
        fSr = sr;
        fInSize = pow2((int)(sr * 1.2f));
        fLineSize = fInSize;  // same size, so one write position serves both
        for (auto& b : fIn) b.assign(fInSize, 0.0f);
        fMono.assign(fInSize, 0.0f);
        fLine.assign((size_t)fLineSize * kLines, 0.0f);
        fFlut.assign(fInSize, 0.0f);
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < 4; ++k) {
                static const int base[4] = {113, 167, 241, 347};
                fAp[c][k].len = std::max(1, (int)((base[k] + 13 * c) * sr / 48000));
                fAp[c][k].buf.assign(fAp[c][k].len, 0.0f);
            }
        reset();
    }

    void reset()
    {
        for (auto& b : fIn) std::fill(b.begin(), b.end(), 0.0f);
        std::fill(fMono.begin(), fMono.end(), 0.0f);
        std::fill(fLine.begin(), fLine.end(), 0.0f);
        std::fill(fFlut.begin(), fFlut.end(), 0.0f);
        fFlutLp = 0;
        std::memset(fLp, 0, sizeof(fLp));
        for (auto& ch : fAp)
            for (Allpass& a : ch) { std::fill(a.buf.begin(), a.buf.end(), 0.0f); a.pos = 0; }
        for (Bank& b : fBank) b.shape = -1;
        fFirst = true;
        fTickPos = 0;
    }

    // the host's song position (LFO SYNC)
    void setTransport(bool playing, double beat, double bpm)
    {
        fPlaying = playing;
        fBeat = beat;
        fBpm = bpm > 0 ? bpm : 120;
    }

    void process(const float* inL, const float* inR, float* outL, float* outR, uint32_t frames)
    {
        float peakIn = 0, peakOut = 0;
        for (uint32_t k = 0; k < frames; ++k) {
            if (fTickPos == 0) tick();
            const float xl = inL[k], xr = inR[k];
            fIn[0][fW] = xl;
            fIn[1][fW] = xr;
            fMono[fW] = 0.5f * (xl + xr);

            // wall echoes
            float erL = 0, erR = 0;
            for (Bank& b : fBank) {
                if (b.n == 0 || (b.gain < 1e-5f && b.gainInc <= 0)) { b.step(); continue; }
                for (int i = 0; i < b.n; ++i) {
                    const float s = read(fMono.data(), fInSize - 1, b.d[i]) * b.gain;
                    erL += s * b.gl[i];
                    erR += s * b.gr[i];
                }
                b.step();
            }

            // flutter: the sound pinging between facing walls (a repeating echo, duller each time)
            const float fo = read(fFlut.data(), fInSize - 1, fFlutD);
            fFlutLp = fo + (fFlutLp - fo) * fDampA;
            fFlut[fW] = read(fMono.data(), fInSize - 1, fPre) + fFlutLp * fFlutG;
            const float flut = fo * fFlutOut;
            fFlutD += fFlutDInc;
            fFlutOut += fFlutOutInc;
            erL += flut;
            erR += flut;

            // the tail
            float pl = read(fIn[0].data(), fInSize - 1, fPre), pr = read(fIn[1].data(), fInSize - 1, fPre);
            // corners scatter: smear the sound (more for pointy rooms)
            for (int k = 0; k < 4; ++k) {
                pl = fAp[0][k].run(pl, fDiffuse);
                pr = fAp[1][k].run(pr, fDiffuse);
            }
            fDiffuse += fDiffuseInc;
            float s[kLines];
            for (int i = 0; i < kLines; ++i) {
                const float v = read(&fLine[(size_t)i * fLineSize], fLineSize - 1, fLen[i]);
                fLp[i] = v + (fLp[i] - v) * fDampA;
                s[i] = fLp[i] * fG[i];
                fLen[i] += fLenInc[i];
            }
            float tl = 0, tr = 0;
            for (int i = 0; i < kLines; i += 2) {
                const float sg = (i & 2) ? -1.0f : 1.0f;
                tl += s[i] * sg;
                tr += s[i + 1] * sg;
            }
            hadamard(s);
            for (int i = 0; i < kLines; ++i) {
                const float sg = ((i * 5) & 4) ? -1.0f : 1.0f;
                const float in = ((i & 1) ? pr + 0.3f * erR : pl + 0.3f * erL) * 0.3f * sg;
                fLine[(size_t)i * fLineSize + fW] = s[i] + in;
            }

            fPre += fPreInc;
            float wl = (erL * fWallsGain + tl * 0.5f) * fLevel, wr = (erR * fWallsGain + tr * 0.5f) * fLevel;
            fLevel += fLevelInc;
            // WIDTH: squeeze the sides toward the middle
            const float m = 0.5f * (wl + wr), sd = 0.5f * (wl - wr) * fWidth;
            wl = m + sd;
            wr = m - sd;
            fMix += fMixInc;
            fWidth += fWidthInc;
            fWallsGain += fWallsInc;
            const float ol = xl * (1 - fMix) + wl * fMix, orr = xr * (1 - fMix) + wr * fMix;
            outL[k] = ol;
            outR[k] = orr;
            peakIn = std::max(peakIn, std::max(std::fabs(xl), std::fabs(xr)));
            peakOut = std::max(peakOut, std::max(std::fabs(ol), std::fabs(orr)));
            fW = (fW + 1) & (fInSize - 1);
            if (++fTickPos == kTick) fTickPos = 0;
        }
        // levels for the window, falling back slowly
        const float fall = std::exp(-(float)frames / (0.25f * fSr));
        fLevelIn = std::max(peakIn, fLevelIn * fall);
        fLevelOut = std::max(peakOut, fLevelOut * fall);
    }

    void live(Live& l) const
    {
        for (int d = 0; d < kNumDests; ++d) l.value[d] = fLive[d];
        l.lfo = fLfo;
        l.lfoPhase = (float)fLfoPh;
        l.pose = fPose;
        l.blend = fBlend;
        l.in = fLevelIn;
        l.out = fLevelOut;
        l.listener = fListener;
        const Bank& b = fBank[fDominant];
        l.echoes = b.n;
        for (int i = 0; i < b.n; ++i) {
            l.echoMs[i] = b.vMs[i];
            l.echoGain[i] = b.vGain[i];
            l.echoDir[i] = b.vDir[i];
            l.echoParent[i] = b.vParent[i];
        }
        l.flutter = fFlutAmount;
        l.flutterMs = fFlutD / fSr * 1000;
    }

    // tests: how long line i is right now, in samples
    float lineLength(int i) const { return fLen[i]; }

private:
    // one shape's wall echoes; two banks, so a morph crossfades between them
    // a Schroeder allpass: smears a sound in time without colouring it
    struct Allpass {
        std::vector<float> buf;
        int len = 1, pos = 0;
        float run(float x, float g)
        {
            const float d = buf[pos];
            const float w = x + g * d;
            buf[pos] = w;
            if (++pos >= len) pos = 0;
            return d - g * w;
        }
    };

    struct Bank {
        int shape = -1, n = 0;
        float d[kMaxTaps], gl[kMaxTaps], gr[kMaxTaps];
        float dInc[kMaxTaps], glInc[kMaxTaps], grInc[kMaxTaps];
        float gain = 0, gainInc = 0;
        float vMs[kMaxTaps], vGain[kMaxTaps];  // for the window: arrival (ms after the direct sound), loudness,
        V4 vDir[kMaxTaps];                     // direction it comes from,
        int vParent[kMaxTaps];                 // and the first bounce a second bounce came from
        void step()
        {
            for (int i = 0; i < n; ++i) { d[i] += dInc[i]; gl[i] += glInc[i]; gr[i] += grInc[i]; }
            gain += gainInc;
        }
    };

    static int pow2(int n)
    {
        int p = 1;
        while (p < n) p <<= 1;
        return p;
    }
    // `delay` samples back from the write point, between samples
    float read(const float* buf, int mask, float delay) const
    {
        const float pos = (float)fW - delay;
        const float fl = std::floor(pos);
        const int i = (int)fl;
        const float f = pos - fl;
        const float a = buf[i & mask], b = buf[(i + 1) & mask];
        return a + (b - a) * f;
    }
    // mix the 16 lines into each other evenly (and keep the energy the same)
    static void hadamard(float* s)
    {
        for (int h = 1; h < kLines; h <<= 1)
            for (int i = 0; i < kLines; i += h << 1)
                for (int j = i; j < i + h; ++j) {
                    const float a = s[j], b = s[j + h];
                    s[j] = a + b;
                    s[j + h] = a - b;
                }
        for (int i = 0; i < kLines; ++i) s[i] *= 0.25f;
    }

    float modulated(int p) const
    {
        const int d = destIndex(p);
        if (d < 0) return P[p];
        return fromNorm(p, toNorm(p, P[p]) + P[linkParam(d)] * fLfo);
    }

    float lfoShape(double ph)
    {
        const float p = (float)ph;
        switch (std::clamp((int)std::lround(P[kLfoWave]), 0, 4)) {
        case 0: return std::sin(6.2831853f * p);
        case 1: return p < 0.25f ? 4 * p : p < 0.75f ? 2 - 4 * p : 4 * p - 4;
        case 2: return 2 * p - 1;
        case 3: return p < 0.5f ? 1.0f : -1.0f;
        default: {  // DRIFT: glides from one random value to the next
            const float e = 0.5f - 0.5f * std::cos(3.14159265f * p);
            return fDriftA + (fDriftB - fDriftA) * e;
        }
        }
    }

    // every 32 samples: the LFO, the shape, then everything the shape decides
    void tick()
    {
        const float dt = kTick / fSr;
        // LFO
        double inc;
        if (P[kLfoSync] > 0.5f) {
            const double beats = kDivBeats[std::clamp((int)std::lround(P[kLfoDiv]), 0, 11)];
            if (fPlaying) {
                const double ph = fBeat / beats - std::floor(fBeat / beats);
                if (ph < fLfoPh - 0.5) newDrift();
                fLfoPh = ph;
                fBeat += dt * fBpm / 60;
            }
            inc = fPlaying ? 0 : dt * fBpm / 60 / beats;
        } else {
            inc = modulated(kLfoRate) * dt;
        }
        fLfoPh += inc;
        if (fLfoPh >= 1) {
            fLfoPh -= std::floor(fLfoPh);
            newDrift();
        }
        fLfo = lfoShape(fLfoPh);
        for (int d = 0; d < kNumDests; ++d) fLive[d] = modulated(kDests[d]);

        // smoothed (about 40 ms) so turning a knob doesn't click
        const float sm = fFirst ? 1.0f : 1 - std::exp(-dt / 0.04f);
        auto follow = [&](float& v, float target) {
            v += (target - v) * sm;
            if (std::fabs(target - v) < 1e-4f * (1 + std::fabs(target))) v = target;  // land exactly (no 99.9% morphs)
        };
        follow(fSides, live(kSides));
        follow(fMorphPos, live(kMorph));
        follow(fSizeM, live(kSize));
        follow(fDecay, live(kDecay));
        follow(fDampV, live(kDamp));
        const float spin = std::max(live(kSpin), 0.0f);

        fBlend = blendAt(P, fSides, fMorphPos);
        const Library& L = library();
        const float t = fBlend.t;
        fPose.k2 = fBlend.dimWeight(2);
        fPose.k3 = fBlend.dimWeight(3);
        fPose.k4 = fBlend.dimWeight(4);
        fPose.advance(6.2831853f * spin * dt);

        // how big one unit of the shape is (SIZE is across the room). Plates are smaller and denser.
        const float unit = fSizeM * 0.5f * (1 - 0.45f * fPose.k2);
        const float toSamples = unit / kSound * fSr;
        const float preS = live(kPredelay) * 0.001f * fSr;

        // where you listen from: the ring's spot on the floor (a plate lies flat, so its "floor" is its own plane)
        const Shape& sa = L[fBlend.a];
        const Shape& sb = L[fBlend.b];
        const float lx = P[kListenX], lz = P[kListenZ];
        V4 lis = {lx, -lz * fPose.k2, lz * (1 - fPose.k2), 0};
        lis = inside(sb, fPose, inside(sa, fPose, lis));
        if (fFirst) fListener = lis;
        fListener = lerp(fListener, lis, sm);

        // the wall echoes: shape a in the bank for its place in the list, b in the other
        const int bankA = fBlend.posA & 1;
        setBank(fBank[bankA], fBlend.a, 1 - t, toSamples, preS);
        setBank(fBank[bankA ^ 1], fBlend.b, fBlend.a == fBlend.b ? 0 : t, toSamples, preS);
        fDominant = t < 0.5f ? bankA : bankA ^ 1;

        // the tail: line i as long as sound ray i travels in two bounces
        const float rt = std::max(fDecay, 0.05f);
        const float modDepth = fSr * (0.0003f + 0.0016f * fPose.k4 + 0.0004f * spin);
        for (int i = 0; i < kLines; ++i) {
            const float wa = sa.ray[i], wb = sb.ray[i];
            fModPh[i] = std::remainder(fModPh[i] + 6.2831853f * fModRate[i] * dt, 6.2831853f);
            float target = (wa + (wb - wa) * t) * fSpread[i] * toSamples + modDepth * (1 + std::sin(fModPh[i]));
            target = std::clamp(target, 24.0f, (float)fLineSize - 8);
            if (fFirst) fLen[i] = target;
            fLenInc[i] = (target - fLen[i]) / kTick;
            fG[i] = std::pow(10.0f, -3 * target / fSr / rt);
        }
        // DAMP: the tail loses its top end on every pass (plates stay brighter)
        const float fc = 18000 * std::pow(0.05f, fDampV) * (1 + 0.6f * fPose.k2);
        fDampA = std::exp(-6.2831853f * std::min(fc, 0.45f * fSr) / fSr);

        auto ramp = [&](float& v, float& inc, float target) {
            if (fFirst) v = target;
            inc = (target - v) / kTick;
        };
        ramp(fPre, fPreInc, std::clamp(preS, 0.0f, (float)fInSize * 0.3f));
        ramp(fMix, fMixInc, live(kMix));
        ramp(fWidth, fWidthInc, live(kWidth));
        ramp(fWallsGain, fWallsInc, live(kWalls) * 1.2f);
        const float round = sa.roundness + (sb.roundness - sa.roundness) * t;
        ramp(fDiffuse, fDiffuseInc, std::clamp(1.05f - 1.1f * round, 0.04f, 0.75f));
        // flutter: one ping per trip across and back; fades over about a second (or DECAY, if shorter)
        const float flut = sa.flutter + (sb.flutter - sa.flutter) * t;
        fFlutAmount = flut;
        const float fw = sa.flutterWidth + (sb.flutterWidth - sa.flutterWidth) * t;
        const float fd = std::clamp(fw * toSamples, 16.0f, (float)fInSize * 0.5f);
        ramp(fFlutD, fFlutDInc, fd);
        fFlutG = 0.93f * std::sqrt(flut) * std::pow(10.0f, -3 * fd / fSr / std::min(rt, 1.8f));
        ramp(fFlutOut, fFlutOutInc, 1.1f * flut);
        ramp(fLevel, fLevelInc, 1 / (1 + 0.42f * flut));  // the flutter adds level: take it back off, so shapes compare by character, not loudness
        fFirst = false;
    }

    float live(int p) const { return fLive[destIndex(p)]; }

    // a shape's wall echoes for this tick: first bounces, then second ones
    void setBank(Bank& b, int shape, float gain, float toSamples, float preS)
    {
        const Shape& s = library()[shape];
        const bool fresh = b.shape != shape || fFirst;
        b.shape = shape;
        const int n1 = std::min(s.walls(), kMaxTaps), n2 = std::min((int)s.pairs.size(), kMaxTaps - n1);
        b.n = n1 + n2;
        const V4 src = kSource;
        const float direct = len(src - fListener);
        V4 n[kMaxTaps];
        for (int i = 0; i < n1; ++i) n[i] = fPose.apply(s.normals[i]);
        auto mirror = [&](V4 p, int w) { return p - n[w] * (2 * (dot(n[w], p) - s.dists[w])); };
        const float norm1 = 1 / std::sqrt((float)n1), norm2 = n2 ? 0.8f / std::sqrt((float)n2) : 0;
        for (int i = 0; i < b.n; ++i) {
            V4 img;
            float g;
            if (i < n1) {
                img = mirror(src, i);
                g = norm1;
            } else {
                const auto& pr = s.pairs[i - n1];
                img = mirror(mirror(src, pr[0]), pr[1]);
                g = norm2 * s.pairGain[i - n1];
            }
            const V4 to = img - fListener;
            const float path = len(to);
            b.vMs[i] = (path - direct) * toSamples / fSr * 1000;
            b.vGain[i] = g * 2.2f / (1 + path);
            b.vDir[i] = to * (1 / std::max(path, 1e-4f));
            b.vParent[i] = i < n1 ? -1 : s.pairs[i - n1][0];
            const float d = std::clamp(preS + (path - direct) * toSamples, 1.0f, (float)fInSize - 8);
            g *= 2.2f / (1 + path);
            const float pan = std::clamp(to.x / std::max(path, 1e-4f), -1.0f, 1.0f);
            const float gl = g * std::sqrt(0.5f * (1 - pan)), gr = g * std::sqrt(0.5f * (1 + pan));
            if (fresh) { b.d[i] = d; b.gl[i] = gl; b.gr[i] = gr; }
            b.dInc[i] = (d - b.d[i]) / kTick;
            b.glInc[i] = (gl - b.gl[i]) / kTick;
            b.grInc[i] = (gr - b.gr[i]) / kTick;
        }
        if (fFirst) b.gain = gain;
        b.gainInc = (gain - b.gain) / kTick;
    }

    void newDrift()
    {
        fRng = fRng * 1664525u + 1013904223u;
        fDriftA = fDriftB;
        fDriftB = (fRng >> 8) / 8388608.0f - 1;
    }

    const float* P;
    float fSr = 0;
    int fInSize = 0, fLineSize = 0, fW = 0, fTickPos = 0;
    std::vector<float> fIn[2], fMono, fLine;
    Bank fBank[2];
    Allpass fAp[2][4];
    std::vector<float> fFlut;
    float fLevel = 1, fLevelInc = 0;
    int fDominant = 0;
    float fFlutAmount = 0;
    float fFlutD = 100, fFlutDInc = 0, fFlutG = 0, fFlutOut = 0, fFlutOutInc = 0, fFlutLp = 0;
    float fDiffuse = 0.4f, fDiffuseInc = 0;
    V4 fListener;
    float fSpread[kLines], fModRate[kLines], fModPh[kLines] = {};
    float fLen[kLines] = {}, fLenInc[kLines] = {}, fG[kLines] = {}, fLp[kLines] = {};
    float fDampA = 0;
    float fPre = 0, fPreInc = 0, fMix = 0, fMixInc = 0, fWidth = 1, fWidthInc = 0, fWallsGain = 0, fWallsInc = 0;
    float fSides = 0, fMorphPos = 0, fSizeM = 10, fDecay = 2, fDampV = 0.5f;
    bool fFirst = true;
    // LFO
    double fLfoPh = 0, fBeat = 0, fBpm = 120;
    bool fPlaying = false;
    float fLfo = 0, fDriftA = 0, fDriftB = 0;
    uint32_t fRng = 12345;
    float fLive[kNumDests] = {};
    Pose fPose;
    Blend fBlend;
    float fLevelIn = 0, fLevelOut = 0;
};

} // namespace hr
