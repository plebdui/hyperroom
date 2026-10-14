// The window. Left: the room, drawn like the inside of Tron. The shape floats
// over a neon floor grid, some faces lit up as LED dot panels, some solid,
// some bare wire. Whenever sound comes in, a ripple goes out from the middle
// and each wall flashes when it hits (and again on the bounces). The cyan ring
// on the floor is you, the listener; it glows with the output.
// Drag the ring around the floor to move where you're listening from (the
// small cyan marker in the shape is you); right-click the floor to go back
// to the middle.
// Top right of the room view: ROOM / STARS / FIELD picks what it shows.
//  STARS: every echo is a star. How far out is when it arrives, the angle is
//    where it comes from; second bounces are joined to the first bounce they
//    came from. On each hit they light in order (slowed down so you can see it).
//  FIELD: no shapes, slow glowing colour. The room picks the colours, the
//    sound how bright, DECAY how slowly it drifts, SPIN how it swirls.
// Right: SHAPE (2D/3D/4D, SIDES, the playlist and its MORPH), ROOM (the reverb knobs),
// and the LFO: drag its plug onto a knob to wire it there; drag the orange tag
// under the knob to set how much, right-click the tag to unwire.
// Faders: drag the cap (or click the slot to jump there), scroll to nudge, right-click for the default.
#include "DistrhoUI.hpp"
#include "Shared.hpp"
#include "MonoFont.hpp"
#include "Presets.hpp"
#include "OpenGL.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

// NanoVG's additive blending (DPF doesn't wrap it): for FIELD's glowing colours
extern "C" void nvgGlobalCompositeOperation(NVGcontext* ctx, int op);
static constexpr int kNvgSourceOver = 0, kNvgLighter = 8;

START_NAMESPACE_DISTRHO

using namespace hr;

static constexpr float kW = 1000, kH = 620;  // everything below the logo bar
static constexpr float kTop = 0;               // nothing above the top bar
static constexpr float kLeft = 72;             // the logo strip, down the left side

// the logo: "HYPERROOM" in the FIGlet font Isometric1, one letter at a time (stacked down the left side), drawn as neon strokes
static constexpr int kLogoLetters = 9, kLogoRows = 11;
static const char* const kLogo[kLogoLetters][kLogoRows] = {
    {R"(      ___)", R"(     /\__\)", R"(    /:/  /)", R"(   /:/__/)", R"(  /::\  \ ___)", R"( /:/\:\  /\__\)", R"( \/__\:\/:/  /)", R"(      \::/  /)", R"(      /:/  /)", R"(     /:/  /)", R"(     \/__/)"},
    {R"(      ___)", R"(     |\__\)", R"(     |:|  |)", R"(     |:|  |)", R"(     |:|__|__)", R"(     /::::\__\)", R"(    /:/~~/~)", R"(   /:/  /)", R"(   \/__/)", R"()", R"()"},
    {R"(      ___)", R"(     /\  \)", R"(    /::\  \)", R"(   /:/\:\  \)", R"(  /::\~\:\  \)", R"( /:/\:\ \:\__\)", R"( \/__\:\/:/  /)", R"(      \::/  /)", R"(       \/__/)", R"()", R"()"},
    {R"(      ___)", R"(     /\  \)", R"(    /::\  \)", R"(   /:/\:\  \)", R"(  /::\~\:\  \)", R"( /:/\:\ \:\__\)", R"( \:\~\:\ \/__/)", R"(  \:\ \:\__\)", R"(   \:\ \/__/)", R"(    \:\__\)", R"(     \/__/)"},
    {R"(      ___)", R"(     /\  \)", R"(    /::\  \)", R"(   /:/\:\  \)", R"(  /::\~\:\  \)", R"( /:/\:\ \:\__\)", R"( \/_|::\/:/  /)", R"(    |:|::/  /)", R"(    |:|\/__/)", R"(    |:|  |)", R"(     \|__|)"},
    {R"(      ___)", R"(     /\  \)", R"(    /::\  \)", R"(   /:/\:\  \)", R"(  /::\~\:\  \)", R"( /:/\:\ \:\__\)", R"( \/_|::\/:/  /)", R"(    |:|::/  /)", R"(    |:|\/__/)", R"(    |:|  |)", R"(     \|__|)"},
    {R"(      ___)", R"(     /\  \)", R"(    /::\  \)", R"(   /:/\:\  \)", R"(  /:/  \:\  \)", R"( /:/__/ \:\__\)", R"( \:\  \ /:/  /)", R"(  \:\  /:/  /)", R"(   \:\/:/  /)", R"(    \::/  /)", R"(     \/__/)"},
    {R"(      ___)", R"(     /\  \)", R"(    /::\  \)", R"(   /:/\:\  \)", R"(  /:/  \:\  \)", R"( /:/__/ \:\__\)", R"( \:\  \ /:/  /)", R"(  \:\  /:/  /)", R"(   \:\/:/  /)", R"(    \::/  /)", R"(     \/__/)"},
    {R"(      ___)", R"(     /\__\)", R"(    /::|  |)", R"(   /:|:|  |)", R"(  /:/|:|__|__)", R"( /:/ |::::\__\)", R"( \/__/~~/:/  /)", R"(       /:/  /)", R"(      /:/  /)", R"(     /:/  /)", R"(     \/__/)"},
};

struct Box {
    float x, y, w, h;
    bool has(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

// the Tron palette
static const Color kBg(5, 6, 12), kPanel(10, 12, 24), kInk(150, 170, 200), kDim(70, 82, 110), kFaint(28, 34, 52);
static const Color kGreen(57, 255, 106), kMagenta(255, 47, 208), kViolet(150, 90, 255), kCyan(63, 216, 255),
                   kOrange(255, 154, 31), kRed(255, 59, 47), kWhite(235, 240, 255);
static Color alpha(Color c, float a)
{
    c.alpha = a;
    return c;
}
static Color mix(const Color& a, const Color& b, float t)
{
    return Color(a.red + (b.red - a.red) * t, a.green + (b.green - a.green) * t, a.blue + (b.blue - a.blue) * t, a.alpha + (b.alpha - a.alpha) * t);
}
static Color times(Color c, float k) { c.red *= k; c.green *= k; c.blue *= k; return c; }

// layout
static const Box kView = {10, 50, 590, 560};
static constexpr float kCol = 614;
static const Box kShapePanel = {kCol, 50, 376, 214}, kRoomPanel = {kCol, 274, 376, 196}, kLfoPanel = {kCol, 480, 376, 130};
static Box modeBox(int m) { return {kCol + 8 + m * 122.0f, 70, 116, 24}; }
static const Box kReadout = {kCol + 104, 102, 264, 68};  // right of the SIDES / MORPH faders
static const Box kPlaylistBox = {kCol + 104, 178, 264, 22};
static Box chipBox(int i) { return {kCol + 104 + i * 29.0f, 206, 27, 22}; }
static const Box kSlotPrev = {kCol + 104, 234, 22, 22}, kSlotName = {kCol + 130, 234, 140, 22}, kSlotNext = {kCol + 274, 234, 22, 22},
                 kSlotRemove = {kCol + 300, 234, 68, 22};
static const Box kLfoGraph = {kCol + 212, 504, 98, 58}, kHandle = {kCol + 316, 498, 52, 104};

// the preset picker, in the logo bar (window coordinates): < NAME >, click the name for the list
static const Box kPresetPrev = {604, 12, 20, 20}, kPresetName = {628, 12, 176, 20}, kPresetNext = {808, 12, 20, 20};
static constexpr float kPresetRow = 18;
static Box presetRow(int i) { return {kPresetName.x, kPresetName.y + kPresetName.h + 2 + i * kPresetRow, kPresetName.w, kPresetRow}; }

static Box viewBox(int m) { return {kView.x + kView.w - 3 * 58.0f - 6 + m * 58.0f, kView.y + 8, 54, 18}; }
static constexpr float kStarSlow = 12;  // STARS plays the echoes this many times slower than they happen

static constexpr int kLfoRateCtl = 1000;  // the LFO's RATE spot: RATE in Hz, or the note length when SYNC is on

struct Ctl {
    int param;
    Box b;
    Color col;
};

class HyperroomUI : public UI {
public:
    HyperroomUI()
        : UI((uint)(kLeft + kW), (uint)(kH + kTop))
    {
        createFontFromMemory("mono", kMonoFont, kMonoFontSize, false);
        for (int p = 0; p < kParamCount; ++p)
            fValues[p] = paramDefault(p);
        fCtls.push_back({kSides, {kCol + 8, 100, 46, 158}, kMagenta});
        fCtls.push_back({kMorph, {kCol + 54, 100, 46, 158}, kMagenta});
        static const int room[8] = {kSize, kDecay, kPredelay, kDamp, kWidth, kWalls, kSpin, kMix};
        for (int i = 0; i < 8; ++i)
            fCtls.push_back({room[i], {kCol + 8 + i * 45.0f, 290, 45, 176}, kGreen});  // a row of mixer faders
        fCtls.push_back({kLfoRateCtl, {kCol + 8, 496, 46, 112}, kCyan});
        fCtls.push_back({kLfoWave, {kCol + 58, 500, 86, 104}, kCyan});
        fCtls.push_back({kLfoSync, {kCol + 148, 500, 60, 104}, kCyan});
        for (int i = 0; i < kNumDests; ++i) fLive.value[i] = paramDefault(kDests[i]);
        if (const char* p = std::getenv("HYPERROOM_DUMP"))  // testing: save frames to this file
            fDumpPath = p;
        // ...at these times (seconds after opening, comma separated; 3, 8 and 14 if not set)
        if (const char* t = std::getenv("HYPERROOM_SHOTS"))
            for (const char* c = t; *c; ) {
                fShotTimes.push_back((float)std::atof(c));
                while (*c && *c != ',') ++c;
                if (*c) ++c;
            }
        if (fShotTimes.empty()) fShotTimes = {3, 8, 14};
    }

protected:
    void parameterChanged(uint32_t index, float value) override
    {
        if (index < (uint32_t)kParamCount) {
            fValues[index] = value;
            repaint();
        }
    }

    // the host loaded a preset (its own preset menu): show its values and name
    void programLoaded(uint32_t index) override
    {
        presetValues((int)index, fValues);
        fPreset = (int)index;
        repaint();
    }

    void uiIdle() override
    {
        if (HyperroomPlugin* plugin = static_cast<HyperroomPlugin*>(getPluginInstancePointer()))
            fHaveLive = plugin->view.read(fLive) || fHaveLive;
        repaint();
    }

    void onNanoDisplay() override
    {
        const auto now = std::chrono::steady_clock::now();
        const float dt = std::min(std::chrono::duration<float>(now - fLast).count(), 0.1f);
        fLast = now;
        fTime += dt;
        if (!fHaveLive) idleLive(dt);
        animate(dt);

        const float s = (float)getScaleFactor();
        save();
        scale(s, s);
        fontFace("mono");
        beginPath();
        rect(0, 0, kLeft + kW, kH + kTop);
        fillColor(kBg);
        fill();
        drawLogoStrip();
        translate(kLeft, kTop);  // everything else sits right of the logo
        drawTop();
        drawView();
        drawShapePanel();
        drawRoomPanel();
        drawLfoPanel();
        for (const Ctl& c : fCtls)
            if (!hidden(c)) drawCtl(c);
        drawWires();
        if (fLinking) {  // carrying the LFO's plug: a loose cable sagging under its weight
            const float x0 = kHandle.x + kHandle.w / 2, y0 = kHandle.y + 70;
            const float sag = 50 + 0.3f * std::fabs(fMouseX - x0);
            beginPath();
            moveTo(x0, y0);
            bezierTo(x0, std::min(y0 + sag, kH - 14), fMouseX, std::min(fMouseY + sag, kH - 14), fMouseX, fMouseY);
            cable();
            jack(fMouseX, fMouseY);
        }
        restore();
        save();
        scale(s, s);
        translate(kLeft, kTop);
        fontFace("mono");
        drawPresetMenu();
        restore();

        if (!fDumpPath.empty() && fDumps < (int)fShotTimes.size()) {  // testing hook: snapshots at HYPERROOM_SHOTS seconds after opening
            const float* when = fShotTimes.data();
            const float age = std::chrono::duration<float>(now - fOpened).count();
            if (age > when[fDumps]) {
                static_cast<NanoVG*>(this)->endFrame();
                dumpFrontBuffer(fDumpPath + "." + std::to_string(fDumps + 1) + ".ppm");
                static_cast<NanoVG*>(this)->beginFrame(getWidth(), getHeight());
                ++fDumps;
            }
        }
    }

    bool onMouse(const MouseEvent& ev) override
    {
        const float s = (float)getScaleFactor();
        const float x = (float)ev.pos.getX() / s - kLeft, y = (float)ev.pos.getY() / s - kTop;
        fMouseX = x;
        fMouseY = y;
        const bool left = ev.button == kMouseButtonLeft, right = ev.button == kMouseButtonRight;
        if (ev.press && presetClick(left, x, y + kTop)) return true;
        if (!ev.press) {
            if (fLinking) {  // dropped the plug on a knob
                const Ctl* c = ctlAt(x, y);
                const int d = c ? destIndex(paramOf(*c)) : -1;
                if (d >= 0 && fValues[linkParam(d)] == 0) setValue(linkParam(d), 0.5f, true);
                fLinking = false;
            }
            if (fDragParam >= 0) {
                editParameter(fDragParam, false);
                fDragParam = -1;
            }
            if (fListening) {
                editParameter(kListenX, false);
                editParameter(kListenZ, false);
                fListening = false;
            }
            return true;
        }
        for (int m = 0; m < 3; ++m)
            if (left && viewBox(m).has(x, y)) {
                setValue(kViewMode, (float)m, true);
                return true;
            }
        // the floor: grab the ring (anywhere on the floor), right-click to go back to the middle
        if (viewMode() == 0 && kView.has(x, y) && y > horizon()) {
            if (right) {
                setValue(kListenX, 0, true);
                setValue(kListenZ, 0, true);
            } else if (left) {
                fListening = true;
                editParameter(kListenX, true);
                editParameter(kListenZ, true);
                moveListener(x, y);
            }
            return true;
        }
        if (left && kHandle.has(x, y)) {
            fLinking = true;
            return true;
        }
        for (int m = 0; m < kNumModes; ++m)
            if (left && modeBox(m).has(x, y)) {  // a mode starts on its home shape: square, cube, tesseract
                static const float home[kNumModes] = {1.0f / 8, 2.0f / 6, 1.0f / 3};
                setValue(kMode, (float)m, true);
                setValue(kSides, home[m], true);
                return true;
            }
        if (left && kPlaylistBox.has(x, y)) {
            setValue(kPlaylist, fValues[kPlaylist] > 0.5f ? 0.0f : 1.0f, true);
            return true;
        }
        const int n = slotCount(fValues);
        for (int i = 0; i < kMaxSlots; ++i) {
            if (!chipBox(i).has(x, y)) continue;
            if (i < n) fSel = i;
            else if (i == n && left) addSlot();
            return true;
        }
        if (kSlotPrev.has(x, y) || kSlotNext.has(x, y) || kSlotName.has(x, y)) {
            stepSlot(kSlotPrev.has(x, y) || (kSlotName.has(x, y) && right) ? -1 : 1);
            return true;
        }
        if (left && kSlotRemove.has(x, y)) {
            removeSlot();
            return true;
        }
        // a wire's tag: drag to set how much, right-click to unwire
        for (const Ctl& c : fCtls) {
            Box t;
            if (!tagBox(c, t) || !t.has(x, y)) continue;
            const int lp = linkParam(destIndex(paramOf(c)));
            if (right) setValue(lp, 0, true);
            else if (left) startDrag(lp, y);
            return true;
        }
        const Ctl* c = ctlAt(x, y);
        if (!c) return false;
        const int p = paramOf(*c);
        const Kind kind = info(p).kind;
        if (kind == kSwitch) {
            setValue(p, fValues[p] > 0.5f ? 0.0f : 1.0f, true);
        } else if (kind == kChoice) {
            const int m = (int)paramMax(p) + 1;
            setValue(p, (float)(((int)std::lround(fValues[p]) + (right ? -1 : 1) + m) % m), true);
        } else if (right) {
            setValue(p, paramDefault(p), true);
        } else if (left) {
            float top, bottom;
            faderTravel(*c, top, bottom);
            const float capY = bottom - toNorm(p, fValues[p]) * (bottom - top);
            if (y >= top - 6 && y <= bottom + 6 && std::fabs(y - capY) > 7)  // clicked the slot, not the cap: jump there
                setValue(p, fromNorm(p, (bottom - y) / (bottom - top)), false);
            startDrag(p, y, bottom - top);
        }
        return true;
    }

    bool onMotion(const MotionEvent& ev) override
    {
        const float s = (float)getScaleFactor();
        fMouseX = (float)ev.pos.getX() / s - kLeft;
        fMouseY = (float)ev.pos.getY() / s - kTop;
        if (fListening) {  // moving where you listen from
            moveListener(fMouseX, fMouseY);
            return true;
        }
        if (fLinking) {
            repaint();
            return true;
        }
        if (fDragParam < 0) return false;
        const int p = fDragParam;
        const float dy = (fDragY - fMouseY) / fDragTravel;  // a fader's cap follows the mouse
        float v;
        if (isLink(p)) {
            v = std::clamp(fDragStart + dy * 0.5f, -1.0f, 1.0f);
            if (std::fabs(v) < 0.02f) v = 0.0001f;  // keep the wire while passing through 0
        } else {
            v = fromNorm(p, toNorm(p, fDragStart) + dy);
            if (info(p).kind == kInt) v = std::round(v);
        }
        setValue(p, v, false);
        return true;
    }

    bool onScroll(const ScrollEvent& ev) override
    {
        const float s = (float)getScaleFactor();
        const float x = (float)ev.pos.getX() / s - kLeft, y = (float)ev.pos.getY() / s - kTop;
        if (ev.delta.getY() == 0) return false;
        const int dir = ev.delta.getY() > 0 ? 1 : -1;
        if (kSlotName.has(x, y)) {
            stepSlot(dir);
            return true;
        }
        for (int i = 0; i < slotCount(fValues); ++i)
            if (chipBox(i).has(x, y)) {
                fSel = i;
                stepSlot(dir);
                return true;
            }
        const Ctl* c = ctlAt(x, y);
        if (!c) return false;
        const int p = paramOf(*c);
        const Kind kind = info(p).kind;
        float v;
        if (kind == kSwitch) v = dir > 0 ? 1.0f : 0.0f;
        else if (kind == kInt || kind == kChoice) v = std::clamp(std::round(fValues[p] + dir), paramMin(p), paramMax(p));
        else v = fromNorm(p, toNorm(p, fValues[p]) + dir * 0.02f);
        setValue(p, v, true);
        return true;
    }

private:
    float fValues[kParamCount];
    std::vector<Ctl> fCtls;
    Live fLive;
    bool fHaveLive = false;
    std::chrono::steady_clock::time_point fLast = std::chrono::steady_clock::now(), fOpened = fLast;
    float fTime = 0;
    std::string fDumpPath;
    std::vector<float> fShotTimes;
    int fDumps = 0;
    // mouse
    float fMouseX = 0, fMouseY = 0, fDragY = 0, fDragStart = 0, fDragTravel = 100;
    int fDragParam = -1;
    bool fLinking = false, fListening = false;
    int fSel = 0;  // the selected playlist slot
    int fPreset = -1;      // the last preset picked (-1: none yet)
    bool fPresetOpen = false;
    // the picture: ripples going out from the middle, and how lit each wall is
    struct Ripple { float age; };
    std::vector<Ripple> fRipples;
    float fGlow[kMaxTaps] = {};
    float fStar[kMaxTaps] = {};  // STARS: how lit each echo is
    float fDrift = 0, fSwirl = 0, fFlash = 0;  // FIELD
    int fGlowShape = -1;
    float fPrevIn = 0, fSinceRipple = 10, fRing = 0, fScroll = 0;

    // ---- values

    int paramOf(const Ctl& c) const { return c.param == kLfoRateCtl ? (fValues[kLfoSync] > 0.5f ? kLfoDiv : kLfoRate) : c.param; }

    void setValue(int p, float v, bool gesture)
    {
        v = std::clamp(v, paramMin(p), paramMax(p));
        fValues[p] = v;
        if (gesture) editParameter(p, true);
        setParameterValue(p, v);
        if (gesture) editParameter(p, false);
        repaint();
    }
    void startDrag(int p, float y, float travel = 100)
    {
        fDragParam = p;
        fDragY = y;
        fDragTravel = std::max(travel, 30.0f);
        fDragStart = fValues[p];
        editParameter(p, true);
    }
    const Ctl* ctlAt(float x, float y) const
    {
        for (const Ctl& c : fCtls)
            if (!hidden(c) && c.b.has(x, y)) return &c;
        return nullptr;
    }
    // MORPH only shows with the playlist on (it moves through the playlist)
    bool hidden(const Ctl& c) const { return c.param == kMorph && fValues[kPlaylist] <= 0.5f; }

    // ---- where you listen from: the ring on the floor
    static float horizon() { return kView.y + kView.h * 0.68f; }
    static void ringAt(float lx, float lz, float& x, float& y, float& scale)
    {
        const float hy = horizon();
        x = kView.x + kView.w / 2 + lx * 170;
        y = hy + (kView.y + kView.h - hy) * 0.45f + lz * 55;
        scale = 1 + lz * 0.3f;
    }
    void moveListener(float x, float y)
    {
        float cx, cy, sc;
        ringAt(0, 0, cx, cy, sc);
        float lx = (x - cx) / 170, lz = (y - cy) / 55;
        const float r = std::hypot(lx, lz);
        if (r > 1) { lx /= r; lz /= r; }
        setValue(kListenX, lx, false);
        setValue(kListenZ, lz, false);
    }
    // the same spot inside the room the sound uses (Engine.hpp)
    V4 listenerFromValues() const
    {
        const Library& L = library();
        const Pose& pose = fLive.pose;
        const float lx = fValues[kListenX], lz = fValues[kListenZ];
        V4 p = {lx, -lz * pose.k2, lz * (1 - pose.k2), 0};
        return inside(L[fLive.blend.b], pose, inside(L[fLive.blend.a], pose, p));
    }
    // a knob as the LFO has it right now
    float liveValue(int p) const
    {
        const int d = destIndex(p);
        return d >= 0 ? fLive.value[d] : fValues[p];
    }

    // no sound running (the plugin isn't processing): keep the picture moving anyway
    void idleLive(float dt)
    {
        for (int d = 0; d < kNumDests; ++d) fLive.value[d] = fValues[kDests[d]];
        fLive.blend = blendAt(fValues, fValues[kSides], fValues[kMorph]);
        fLive.pose.k2 = fLive.blend.dimWeight(2);
        fLive.pose.k3 = fLive.blend.dimWeight(3);
        fLive.pose.k4 = fLive.blend.dimWeight(4);
        fLive.pose.advance(6.2831853f * fValues[kSpin] * dt);
        fLive.listener = listenerFromValues();
    }

    // ---- the playlist

    void stepSlot(int dir)
    {
        const int i = std::min(fSel, slotCount(fValues) - 1);
        setValue(kSlot0 + i, (float)((slotShape(fValues, i) + dir + kNumShapes) % kNumShapes), true);
    }
    void addSlot()
    {
        const int n = slotCount(fValues);
        if (n >= kMaxSlots) return;
        setValue(kSlot0 + n, (float)((slotShape(fValues, n - 1) + 1) % kNumShapes), true);
        setValue(kSlots, (float)(n + 1), true);
        fSel = n;
    }
    void removeSlot()
    {
        const int n = slotCount(fValues);
        if (n <= 1) return;
        for (int i = std::min(fSel, n - 1); i < n - 1; ++i) setValue(kSlot0 + i, fValues[kSlot0 + i + 1], true);
        setValue(kSlots, (float)(n - 1), true);
        fSel = std::min(fSel, n - 2);
    }

    // ---- the picture's own motion: ripples, wall flashes, the floor

    float roomScale() const { return 0.12f + liveValue(kSize) / 45; }  // seconds for a ripple to go one unit

    void animate(float dt)
    {
        const Library& L = library();
        const Blend& b = fLive.blend;
        const int shape = b.t < 0.5f ? b.a : b.b;
        if (shape != fGlowShape) {
            std::fill(std::begin(fStar), std::end(fStar), 0.0f);
            std::fill(std::begin(fGlow), std::end(fGlow), 0.0f);
            fGlowShape = shape;
        }
        // a new ripple when sound comes in (a hit, or every so often while it keeps going)
        const float in = fLive.in;
        fSinceRipple += dt;
        if ((in > 0.02f && in > fPrevIn * 1.5f + 0.01f && fSinceRipple > 0.12f) || (in > 0.05f && fSinceRipple > 0.9f)) {
            if (fRipples.size() < 6) fRipples.push_back({0});
            fSinceRipple = 0;
        }
        fPrevIn = in;
        // a wall lights when a ripple reaches it, then on each bounce back (1, 3, 5 times as far), fainter each time
        const Shape& S = L[shape];
        const float speed = 1 / roomScale();
        float reach[kMaxTaps];  // how far each wall is from you
        for (int w = 0; w < S.walls() && w < kMaxTaps; ++w)
            reach[w] = std::max(S.dists[w] - dot(fLive.pose.apply(S.normals[w]), fLive.listener), 0.02f);
        const float keep = std::clamp(0.25f + liveValue(kDecay) / 12, 0.3f, 0.85f);
        for (Ripple& r : fRipples) {
            const float r0 = r.age * speed, r1 = (r.age + dt) * speed;
            for (int w = 0; w < S.walls() && w < kMaxTaps; ++w)
                for (int k = 0; k < 3; ++k) {
                    const float at = reach[w] * (2 * k + 1);
                    if (r0 < at && r1 >= at) fGlow[w] = std::max(fGlow[w], std::pow(keep, (float)k));
                }
            r.age += dt;
        }
        // STARS: an echo lights when the slowed-down clock since a hit passes its arrival time
        for (const Ripple& r : fRipples)
            for (int i = 0; i < fLive.echoes; ++i) {
                const float at = fLive.echoMs[i] * 0.001f * kStarSlow;
                if (r.age - dt < at && r.age >= at) fStar[i] = 1;
            }
        const float starFade = std::exp(-dt / (0.25f + 0.12f * liveValue(kDecay)));
        for (float& g : fStar) g *= starFade;
        // FIELD: drifts slower the longer the decay; SPIN swirls it; hits flash it
        fDrift += dt * 0.5f / std::sqrt(std::max(liveValue(kDecay), 0.2f));
        fSwirl += dt * 6.2831853f * liveValue(kSpin) * 0.5f;
        fFlash *= std::exp(-dt * 4);
        if (fSinceRipple == 0) fFlash = std::min(fFlash + 0.6f, 1.0f);
        fRipples.erase(std::remove_if(fRipples.begin(), fRipples.end(), [&](const Ripple& r) { return r.age * speed > 6 && r.age > 3; }), fRipples.end());
        const float fade = std::exp(-dt / (0.15f + 0.05f * liveValue(kDecay)));
        for (float& g : fGlow) g *= fade;
        fRing += (std::min(fLive.out * 2.5f, 1.0f) - fRing) * std::min(dt * 10, 1.0f);
        fScroll = std::fmod(fScroll + dt * (0.15f + liveValue(kSpin) * 0.5f), 1.0f);
    }

    // ---- drawing helpers

    void fillBox(const Box& b, const Color& c)
    {
        beginPath();
        rect(b.x, b.y, b.w, b.h);
        fillColor(c);
        fill();
    }
    void outline(const Box& b, const Color& c, float w = 1)
    {
        beginPath();
        rect(b.x + 0.5f, b.y + 0.5f, b.w - 1, b.h - 1);
        strokeColor(c);
        strokeWidth(w);
        stroke();
    }
    void label(float x, float y, const char* t, const Color& c, float size, int align)
    {
        fontSize(size);
        fillColor(c);
        textAlign(align);
        text(x, y, t, nullptr);
    }
    // neon text: a soft glow, then the letters
    void neonText(float x, float y, const char* t, const Color& c, float size, int align)
    {
        fontSize(size);
        textAlign(align);
        fontBlur(size * 0.35f);
        fillColor(alpha(c, 0.8f));
        text(x, y, t, nullptr);
        fontBlur(0);
        fillColor(mix(c, kWhite, 0.45f));
        text(x, y, t, nullptr);
    }
    // a neon line already on the path: a wide faint glow, then the bright tube
    void neon(const Color& c, float w, float a = 1)
    {
        lineCap(ROUND);
        lineJoin(ROUND);
        strokeColor(alpha(c, 0.16f * a));
        strokeWidth(w * 4);
        stroke();
        strokeColor(alpha(mix(c, kWhite, 0.25f), 0.95f * a));
        strokeWidth(w);
        stroke();
    }
    void button(const Box& b, const char* t, const Color& c, bool on)
    {
        fillBox(b, on ? alpha(c, 0.22f) : kPanel);
        beginPath();
        rect(b.x + 0.5f, b.y + 0.5f, b.w - 1, b.h - 1);
        if (on) neon(c, 1.2f);
        else { strokeColor(alpha(c, 0.45f)); strokeWidth(1); stroke(); }
        label(b.x + b.w / 2, b.y + b.h / 2 + 1, t, on ? mix(c, kWhite, 0.5f) : alpha(c, 0.8f), 11, ALIGN_CENTER | ALIGN_MIDDLE);
    }
    // a panel: dark, a neon trim line along the top with its title cut in
    void panel(const Box& b, const char* title, const Color& c)
    {
        fillBox(b, kPanel);
        outline(b, kFaint);
        beginPath();
        moveTo(b.x, b.y + 0.5f);
        lineTo(b.x + 10, b.y + 0.5f);
        moveTo(b.x + 18 + std::strlen(title) * 7.2f, b.y + 0.5f);
        lineTo(b.x + b.w, b.y + 0.5f);
        neon(c, 1.2f);
        label(b.x + 14, b.y + 1, title, c, 11, ALIGN_LEFT | ALIGN_MIDDLE);
    }

    // the logo down the left side: the letters stacked, each upright, magenta at the top to cyan at the bottom
    void drawLogoStrip()
    {
        const float cw = 3.6f, ch = (kH + kTop - 14) / (float)(kLogoLetters * kLogoRows);
        for (int i = 0; i < kLogoLetters; ++i) {
            const float t = (i + 0.5f) / kLogoLetters;
            const Color col = t < 0.5f ? mix(kMagenta, kViolet, t * 2) : mix(kViolet, kCyan, t * 2 - 1);
            drawLetter(kLogo[i], 6, 6 + i * kLogoRows * ch, cw, ch, col);
        }
        beginPath();
        moveTo(kLeft - 3.5f, 10);
        lineTo(kLeft - 3.5f, kH + kTop - 10);
        neon(kViolet, 1);
    }

    // the top bar: GEOMETRIC REVERB, the LED strip, the presets, which room
    void drawTop()
    {
        drawPresetPicker();
        label(14, 22, "GEOMETRIC REVERB", kViolet, 11, ALIGN_LEFT | ALIGN_MIDDLE);
        // a strip of LED dots, like the wall panels
        for (int i = 0; i < 40; ++i) {
            const float on = 0.5f + 0.5f * std::sin(fTime * 2.2f - i * 0.45f);
            beginPath();
            circle(160 + i * 10.0f, 22, 2);
            fillColor(alpha(i % 7 == 3 ? kOrange : kMagenta, 0.25f + 0.7f * on * (0.3f + fLive.out)));
            fill();
        }
        beginPath();
        moveTo(10, kTop + 44.5f);
        lineTo(kW - 10, kTop + 44.5f);
        neon(kViolet, 1);
        // which room, top right
        const Library& L = library();
        const Blend& b = fLive.blend;
        const Shape& S = L[b.t < 0.5f ? b.a : b.b];
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%s :: %d WALLS", kModeNames[S.dim - 2], S.walls());
        label(kW - 14, 22, buf, kCyan, 12, ALIGN_RIGHT | ALIGN_MIDDLE);
    }

    // ---- presets: < NAME > in the logo bar; the name opens the list

    void applyPreset(int i)
    {
        const int n = (int)presets().size();
        i = (i + n) % n;
        float v[kParamCount];
        presetValues(i, v);
        for (int p = 0; p < kParamCount; ++p)
            if (v[p] != fValues[p]) setValue(p, v[p], true);
        fPreset = i;
        fSel = 0;
    }

    // a click in window coordinates; true if the presets took it
    bool presetClick(bool left, float x, float wy)
    {
        if (fPresetOpen) {
            for (int i = 0; i < (int)presets().size(); ++i)
                if (left && presetRow(i).has(x, wy)) applyPreset(i);
            fPresetOpen = false;  // any click closes the list
            repaint();
            return true;
        }
        if (!left) return false;
        if (kPresetPrev.has(x, wy)) applyPreset(fPreset < 0 ? 0 : fPreset - 1);
        else if (kPresetNext.has(x, wy)) applyPreset(fPreset + 1);
        else if (kPresetName.has(x, wy)) fPresetOpen = true;
        else return false;
        repaint();
        return true;
    }

    void drawPresetPicker()
    {
        for (const Box* b : {&kPresetPrev, &kPresetNext}) {
            chamfer(*b, 4);
            fillColor(Color(4, 4, 10));
            fill();
            strokeColor(alpha(kMagenta, 0.6f));
            strokeWidth(1);
            stroke();
            arrow(b == &kPresetPrev ? b->x + 12 : b->x + 8, b->y + 10, b == &kPresetPrev ? -1 : 1, kMagenta);
        }
        chamfer(kPresetName, 5);
        fillColor(Color(4, 4, 10));
        fill();
        if (fPresetOpen) neon(kMagenta, 1);
        else { strokeColor(alpha(kMagenta, 0.6f)); strokeWidth(1); stroke(); }
        label(kPresetName.x + kPresetName.w / 2, kPresetName.y + 10.5f, fPreset < 0 ? "PRESETS" : presets()[fPreset].name,
              fPreset < 0 ? alpha(kMagenta, 0.7f) : mix(kMagenta, kWhite, 0.4f), 10, ALIGN_CENTER | ALIGN_MIDDLE);
    }

    void drawPresetMenu()
    {
        if (!fPresetOpen) return;
        const int n = (int)presets().size();
        const Box all = {kPresetName.x - 4, kPresetName.y + kPresetName.h, kPresetName.w + 8, 6 + n * kPresetRow};
        chamfer(all, 6);
        fillColor(Color(6, 6, 16, 0.97f));
        fill();
        neon(kMagenta, 1, 0.8f);
        const float my = fMouseY + kTop;
        for (int i = 0; i < n; ++i) {
            const Box r = presetRow(i);
            const bool hover = r.has(fMouseX, my);
            if (hover) fillBox(r, alpha(kMagenta, 0.2f));
            char buf[48];
            std::snprintf(buf, sizeof(buf), "%2d  %s", i + 1, presets()[i].name);
            label(r.x + 10, r.y + r.h / 2 + 0.5f, buf, i == fPreset ? kWhite : hover ? mix(kMagenta, kWhite, 0.5f) : kMagenta, 10,
                  ALIGN_LEFT | ALIGN_MIDDLE);
        }
    }

    // one letter of the logo: its characters as lines, each in a cw x ch cell
    void drawLetter(const char* const* rows, float x0, float y0, float cw, float ch, const Color& col)
    {
        beginPath();
        std::vector<std::pair<float, float>> dots;
        for (int r = 0; r < kLogoRows; ++r)
            for (int c = 0; rows[r][c]; ++c) {
                const float x = x0 + c * cw, y = y0 + r * ch;
                switch (rows[r][c]) {
                case '/': moveTo(x + cw * 0.88f, y); lineTo(x + cw * 0.12f, y + ch); break;  // inset, like the real glyphs
                case '\\': moveTo(x + cw * 0.12f, y); lineTo(x + cw * 0.88f, y + ch); break;
                case '_': moveTo(x, y + ch); lineTo(x + cw, y + ch); break;
                case '|': moveTo(x + cw / 2, y); lineTo(x + cw / 2, y + ch); break;
                case '-': moveTo(x, y + ch / 2); lineTo(x + cw, y + ch / 2); break;
                case '~': moveTo(x, y + ch * 0.45f); lineTo(x + cw / 2, y + ch * 0.3f); lineTo(x + cw, y + ch * 0.45f); break;
                case ':': dots.push_back({x + cw / 2, y + ch * 0.3f}); dots.push_back({x + cw / 2, y + ch * 0.75f}); break;
                default: break;
                }
            }
        neon(col, 1.0f);
        beginPath();
        for (const auto& d : dots) circle(d.first, d.second, 0.75f);
        fillColor(alpha(mix(col, kWhite, 0.3f), 0.9f));
        fill();
    }

    // ---- the room

    struct Pt { float x, y, z, s; };  // on screen, how near (bigger is nearer), how much perspective

    Pt project(V4 p) const
    {
        // 4D -> 3D: the 4th dimension as perspective (far side of the hypercube is the small inner one)
        const float s4 = 2.2f / (2.2f - p.w);
        float x = p.x * s4, y = p.y * s4, z = p.z * s4;
        // plates lean back so you look down on them
        const float tilt = -1.05f * fLive.pose.k2;
        const float c = std::cos(tilt), sn = std::sin(tilt);
        const float y2 = c * y - sn * z, z2 = sn * y + c * z;
        const float s3 = 4.2f / (4.2f - z2);
        const Box& v = kView;
        const float R = v.h * 0.29f;
        return {v.x + v.w / 2 + x * s3 * R, v.y + v.h * 0.42f - y2 * s3 * R, z2, s3 * s4};
    }

    int viewMode() const { return std::clamp((int)std::lround(fValues[kViewMode]), 0, 2); }

    void drawView()
    {
        const Box& v = kView;
        save();
        scissor(v.x, v.y, v.w, v.h);
        if (viewMode() == 1) drawStars();
        else if (viewMode() == 2) drawField();
        else drawRoom();
        drawReadout();
        // CRT: scanlines and a dark edge
        beginPath();
        for (float y = v.y; y < v.y + v.h; y += 3) rect(v.x, y, v.w, 1);
        fillColor(Color(0, 0, 0, 0.22f));
        fill();
        beginPath();
        rect(v.x, v.y, v.w, v.h);
        fillPaint(boxGradient(v.x, v.y, v.w, v.h, 40, 90, Color(0, 0, 0, 0), Color(0, 0, 0, 0.6f)));
        fill();
        restore();
        beginPath();
        roundedRect(v.x + 0.5f, v.y + 0.5f, v.w - 1, v.h - 1, 4);
        neon(kCyan, 1, 0.7f);
        for (int m = 0; m < 3; ++m) {  // the view picker
            const Box b = viewBox(m);
            const bool on = viewMode() == m;
            chamfer(b, 4);
            fillColor(on ? alpha(kCyan, 0.25f) : Color(4, 4, 10, 0.8f));
            fill();
            if (on) neon(kCyan, 1);
            else { strokeColor(alpha(kCyan, 0.4f)); strokeWidth(1); stroke(); }
            label(b.x + b.w / 2, b.y + b.h / 2 + 0.5f, kViewNames[m], on ? kWhite : alpha(kCyan, 0.7f), 9, ALIGN_CENTER | ALIGN_MIDDLE);
        }
    }

    // ROOM: the Tron room with the shape in it
    void drawRoom()
    {
        const Box& v = kView;
        const float hy = v.y + v.h * 0.68f;  // the horizon
        // the dark room
        beginPath();
        rect(v.x, v.y, v.w, v.h);
        fillPaint(linearGradient(v.x, v.y, v.x, hy, Color(3, 4, 10), Color(16, 10, 38)));
        fill();
        // back wall: panels with neon trim, a magenta LED panel and a column of cyan dots, like the film's corridor
        drawBackWall(hy);
        // the floor
        beginPath();
        rect(v.x, hy, v.w, v.y + v.h - hy);
        fillPaint(linearGradient(v.x, hy, v.x, v.y + v.h, Color(14, 8, 30), Color(2, 3, 8)));
        fill();
        drawFloorGrid(hy);
        beginPath();  // horizon glow
        rect(v.x, hy - 10, v.w, 20);
        fillPaint(linearGradient(v.x, hy - 10, v.x, hy + 10, alpha(kViolet, 0), alpha(kViolet, 0)));
        fill();
        beginPath();
        moveTo(v.x, hy);
        lineTo(v.x + v.w, hy);
        neon(kViolet, 1.4f);

        drawListener(hy);
        drawRipples();
        drawShape();
        drawYou();
    }

    // STARS: the echoes as a constellation around you
    void drawStars()
    {
        const Box& v = kView;
        const float cx = v.x + v.w / 2, cy = v.y + v.h * 0.48f, maxR = std::min(v.w, v.h) * 0.42f;
        beginPath();
        rect(v.x, v.y, v.w, v.h);
        fillPaint(radialGradient(cx, cy, 20, v.w * 0.7f, Color(14, 8, 34), Color(2, 2, 6)));
        fill();
        // a faint sky behind, twinkling more while the tail rings
        beginPath();
        for (int i = 0; i < 140; ++i) {
            const uint32_t h = (uint32_t)i * 2654435761u;
            const float x = v.x + (h % 1000) / 1000.0f * v.w, y = v.y + ((h >> 10) % 1000) / 1000.0f * v.h;
            const float tw = 0.5f + 0.5f * std::sin(fTime * (0.7f + (h >> 20) % 7 * 0.3f) + i);
            circle(x, y, 0.5f + 0.6f * tw * (0.3f + fRing));
        }
        fillColor(alpha(kInk, 0.35f));
        fill();
        const int n = fLive.echoes;
        if (n == 0) return;
        float maxMs = 1, maxG = 1e-6f;
        for (int i = 0; i < n; ++i) { maxMs = std::max(maxMs, fLive.echoMs[i]); maxG = std::max(maxG, fLive.echoGain[i]); }
        auto radius = [&](float ms) { return maxR * std::sqrt(std::max(ms, 0.0f) / maxMs); };
        // where each echo sits: out by when it arrives, round by where it comes from
        std::vector<std::pair<float, float>> at(n);
        for (int i = 0; i < n; ++i) {
            const V4& d = fLive.echoDir[i];
            float px = d.x + 0.35f * d.w, py = -0.8f * d.y + 0.6f * d.z - 0.35f * d.w;
            if (std::hypot(px, py) < 1e-3f) { px = std::cos(i * 2.4f); py = std::sin(i * 2.4f); }
            const float a = std::atan2(py, px), r = radius(fLive.echoMs[i]);
            at[i] = {cx + std::cos(a) * r, cy + std::sin(a) * r};
        }
        // flutter: rings at each ping
        if (fLive.flutter > 0.05f && fLive.flutterMs > 0.5f)
            for (int k = 1; k * fLive.flutterMs < maxMs * 1.3f && k < 40; ++k) {
                beginPath();
                circle(cx, cy, radius(k * fLive.flutterMs));
                strokeColor(alpha(kGreen, 0.35f * fLive.flutter * std::pow(0.85f, (float)k)));
                strokeWidth(1);
                stroke();
            }
        // the clock since the last hit, as a ring sweeping out
        for (const Ripple& r : fRipples) {
            const float ms = r.age / kStarSlow * 1000;
            if (ms > maxMs * 1.1f) continue;
            beginPath();
            circle(cx, cy, radius(ms));
            neon(kCyan, 1, 0.5f * (1 - ms / (maxMs * 1.1f)));
        }
        // the lines: each second bounce back to the first bounce it came from
        for (int i = 0; i < n; ++i) {
            const int p = fLive.echoParent[i];
            if (p < 0 || p >= n) continue;
            beginPath();
            moveTo(at[p].first, at[p].second);
            lineTo(at[i].first, at[i].second);
            const float lit = std::max(fStar[i], fStar[p]);
            strokeColor(alpha(mix(kViolet, kWhite, 0.5f * lit), 0.18f + 0.6f * lit));
            strokeWidth(1 + lit);
            stroke();
        }
        // the stars: first bounces cyan, second bounces magenta; bigger when louder
        for (int i = 0; i < n; ++i) {
            const bool first = fLive.echoParent[i] < 0;
            const Color c = first ? kCyan : kMagenta;
            const float g = std::sqrt(fLive.echoGain[i] / maxG), lit = fStar[i];
            const float r = 1.2f + 3.2f * g + 3 * lit;
            beginPath();
            circle(at[i].first, at[i].second, r * 3);
            fillPaint(radialGradient(at[i].first, at[i].second, 0, r * 3, alpha(c, 0.15f + 0.5f * lit), alpha(c, 0)));
            fill();
            beginPath();
            circle(at[i].first, at[i].second, r);
            fillColor(mix(alpha(c, 0.45f + 0.4f * g), kWhite, 0.7f * lit));
            fill();
        }
        // you, in the middle
        beginPath();
        circle(cx, cy, 7);
        neon(kCyan, 1.4f, 0.6f + 0.4f * fRing);
        beginPath();
        circle(cx, cy, 2.2f);
        fillColor(kWhite);
        fill();
    }

    // FIELD: slow glowing colour, picked by the room
    static float shapeHue(int shape)
    {
        const int m = Library::modeOf(shape);
        static const float base[kNumModes] = {0.06f, 0.40f, 0.74f};  // plates warm, rooms green/cyan, 4D violet
        return base[m] + 0.035f * (shape - kModeFirst[m]);
    }
    void drawField()
    {
        const Box& v = kView;
        beginPath();
        rect(v.x, v.y, v.w, v.h);
        fillColor(Color(2, 2, 6));
        fill();
        const Blend& b = fLive.blend;
        const float hue = shapeHue(b.a) + (shapeHue(b.b) - shapeHue(b.a)) * b.t;
        const float bright = 0.08f + 0.3f * fRing + 0.2f * fFlash;
        const float cx = v.x + v.w / 2, cy = v.y + v.h / 2, m = std::min(v.w, v.h);
        static const float offs[6] = {0, 0.09f, -0.08f, 0.5f, 0.16f, -0.15f};
        nvgGlobalCompositeOperation(getContext(), kNvgLighter);
        for (int k = 0; k < 6; ++k) {
            const float ph = fDrift * (0.6f + 0.17f * k) + k * 1.9f;
            const float x = 0.36f * std::sin(ph * 1.3f + k), y = 0.3f * std::sin(ph * 0.9f + k * 1.7f);
            const float c = std::cos(fSwirl), sn = std::sin(fSwirl);  // SPIN swirls the whole field
            const float px = cx + (c * x - sn * y) * v.w, py = cy + (sn * x + c * y) * v.h;
            const float R = m * (0.32f + 0.1f * std::sin(ph * 0.7f + k));
            const float h = std::fmod(hue + offs[k] + 1.0f, 1.0f);
            const Color col = Color::fromHSL(h, 0.85f, k == 3 ? bright * 0.6f : bright, 1);
            beginPath();
            circle(px, py, R);
            fillPaint(radialGradient(px, py, 0, R, alpha(col, 0.75f), alpha(col, 0)));
            fill();
        }
        nvgGlobalCompositeOperation(getContext(), kNvgSourceOver);
    }


    void drawBackWall(float hy)
    {
        const Box& v = kView;
        // vertical trim lines: green at the sides, violet further in
        const float xs[4] = {v.x + 40, v.x + 70, v.x + v.w - 70, v.x + v.w - 40};
        for (int i = 0; i < 4; ++i) {
            beginPath();
            moveTo(xs[i], v.y);
            lineTo(xs[i], hy);
            neon(i == 0 || i == 3 ? kGreen : kViolet, 1, 0.55f);
        }
        // a magenta LED panel (top left) and a cyan dot column (right), breathing with the sound
        const float lit = 0.25f + 0.75f * fRing;
        beginPath();
        for (int r = 0; r < 18; ++r)
            for (int c = 0; c < 4; ++c) circle(v.x + 10 + c * 6.0f, v.y + 20 + r * 6.0f, 1.3f);
        fillColor(alpha(kMagenta, 0.35f + 0.4f * lit));
        fill();
        beginPath();
        for (int r = 0; r < 26; ++r)
            for (int c = 0; c < 3; ++c)
                if ((r * 7 + c * 3 + (int)(fTime * 6)) % 5) circle(v.x + v.w - 26 + c * 7.0f, v.y + 30 + r * 7.0f, 1.2f);
        fillColor(alpha(kCyan, 0.25f + 0.5f * lit));
        fill();
    }

    void drawFloorGrid(float hy)
    {
        const Box& v = kView;
        const float cx = v.x + v.w / 2, bottom = v.y + v.h, depth = bottom - hy;
        beginPath();
        for (int i = -14; i <= 14; ++i) {  // lines running away to the vanishing point
            moveTo(cx + i * 6.0f, hy);
            lineTo(cx + i * 80.0f, bottom);
        }
        for (int k = 0; k < 14; ++k) {  // lines across, closer together toward the horizon, sliding toward you
            const float z = 1 + (k - fScroll) * 0.6f;
            if (z <= 0.3f) continue;
            const float y = hy + depth / z * 0.9f;
            if (y > bottom) continue;
            moveTo(v.x, y);
            lineTo(v.x + v.w, y);
        }
        strokeColor(alpha(kGreen, 0.1f));
        strokeWidth(3);
        stroke();
        strokeColor(alpha(kGreen, 0.55f));
        strokeWidth(0.9f);
        stroke();
        // fade the grid into the horizon
        beginPath();
        rect(v.x, hy, v.w, depth * 0.35f);
        fillPaint(linearGradient(v.x, hy, v.x, hy + depth * 0.35f, Color(14, 8, 30, 0.95f), Color(14, 8, 30, 0)));
        fill();
    }

    // the listener: a glowing ring on the floor (drag it), and a beam up to you, the marker in the room
    void drawListener(float)
    {
        float cx, cy, sc;
        ringAt(fValues[kListenX], fValues[kListenZ], cx, cy, sc);
        const float g = 0.35f + 0.65f * fRing + (fListening ? 0.3f : 0);
        beginPath();
        ellipse(cx, cy, 110 * sc, 20 * sc);
        fillPaint(radialGradient(cx, cy, 10, 110 * sc, alpha(kCyan, 0.25f * g), alpha(kCyan, 0)));
        fill();
        beginPath();
        ellipse(cx, cy, 78 * sc, 13 * sc);
        neon(kCyan, 2.2f, std::min(g, 1.0f));
        // the beam, from the ring up to where you are in the room
        const Pt m = project(fLive.listener);
        beginPath();
        moveTo(cx - 60 * sc, cy);
        lineTo(m.x - 6, m.y);
        lineTo(m.x + 6, m.y);
        lineTo(cx + 60 * sc, cy);
        closePath();
        fillPaint(linearGradient(0, m.y, 0, cy, alpha(kCyan, 0.05f + 0.1f * fRing), alpha(kCyan, 0.02f + 0.12f * fRing)));
        fill();
    }
    // you, inside the room: drawn over the shape
    void drawYou()
    {
        const Pt m = project(fLive.listener);
        beginPath();
        circle(m.x, m.y, 7 * m.s);
        neon(kCyan, 1.4f, 0.6f + 0.4f * fRing);
        beginPath();
        circle(m.x, m.y, 2.2f * m.s);
        fillColor(kWhite);
        fill();
    }

    void drawRipples()
    {
        const Box& v = kView;
        const float speed = 1 / roomScale();
        const float R = v.h * 0.29f;
        for (const Ripple& r : fRipples) {
            const float rad = r.age * speed;
            if (rad > 1.4f) continue;
            beginPath();
            const Pt m = project(fLive.listener);  // ripples spread out from you
            circle(m.x, m.y, rad * R);
            neon(kCyan, 1.2f, std::max(0.0f, 0.8f * (1 - rad / 1.4f)));
        }
    }

    // ---- the shape

    struct FaceDraw { const Shape* s; int face; float depth; float a; std::vector<Pt> pts; float glow; };

    void drawShape()
    {
        const Library& L = library();
        const Blend& b = fLive.blend;
        const Shape& A = L[b.a];
        const Shape& B = L[b.b];
        const bool both = b.a != b.b && b.t > 0.001f;
        const int lit = b.t < 0.5f ? b.a : b.b;
        // each shape's corners, slid toward the other one's skin as the morph goes
        std::vector<Pt> pa, pb;
        place(A, B, both ? b.t : 0, pa);
        if (both) place(B, A, 1 - b.t, pb);
        std::vector<FaceDraw> faces;
        collect(A, pa, both ? 1 - b.t : 1, b.a == lit, faces);
        if (both) collect(B, pb, b.t, b.b == lit, faces);
        std::sort(faces.begin(), faces.end(), [](const FaceDraw& x, const FaceDraw& y) { return x.depth < y.depth; });
        for (const FaceDraw& f : faces) drawFace(f);
        drawEdges(A, pa, both ? 1 - b.t : 1, b.a == lit);
        if (both) drawEdges(B, pb, b.t, b.b == lit);
    }

    void place(const Shape& s, const Shape& other, float t, std::vector<Pt>& out) const
    {
        out.clear();
        for (const V4& v : s.verts) out.push_back(project(fLive.pose.apply(t > 0 ? lerp(v, onto(other, v), t) : v)));
    }

    // what each face looks like: LED dots, a solid panel, or bare wire (fixed per face, so it doesn't flicker)
    static int faceStyle(const Shape& s, int f)
    {
        if (s.dim == 2) return 0;
        return (int)((f * 2654435761u + s.walls() * 97u) >> 7) % 3;
    }
    static Color faceColour(const Shape& s, int f)
    {
        static const Color pal[4] = {kMagenta, kCyan, kOrange, kViolet};
        if (s.dim == 2) return kMagenta;
        return pal[(int)((f * 40503u + 11u) >> 3) % 4];
    }

    void collect(const Shape& s, const std::vector<Pt>& p, float a, bool lit, std::vector<FaceDraw>& out) const
    {
        for (size_t f = 0; f < s.faces.size(); ++f) {
            FaceDraw d{&s, (int)f, 0, a, {}, 0};
            for (int v : s.faces[f]) {
                d.pts.push_back(p[v]);
                d.depth += p[v].z;
            }
            d.depth /= s.faces[f].size();
            if (lit)
                for (int w : s.faceWalls[f]) d.glow = std::max(d.glow, fGlow[std::min(w, kMaxTaps - 1)]);
            if (lit && s.dim == 2)  // a plate: lit by any of its edges
                for (int w = 0; w < s.walls(); ++w) d.glow = std::max(d.glow, fGlow[w] * 0.6f);
            out.push_back(std::move(d));
        }
    }

    void drawFace(const FaceDraw& f)
    {
        const int style = faceStyle(*f.s, f.face);
        if (style == 2) return;  // bare wire: just its edges
        const auto& p = f.pts;
        const int n = (int)p.size();
        // how much it faces you (from the corners on screen), nearer is brighter
        float area = 0;
        for (int i = 0; i < n; ++i) area += p[i].x * p[(i + 1) % n].y - p[(i + 1) % n].x * p[i].y;
        float cx = 0, cy = 0, size = 0;
        for (const Pt& q : p) { cx += q.x / n; cy += q.y / n; }
        for (const Pt& q : p) size = std::max(size, std::hypot(q.x - cx, q.y - cy));
        const float facing = std::clamp(std::fabs(area) / (size * size * 2.2f + 1), 0.15f, 1.0f);
        const float near = std::clamp(0.55f + 0.45f * f.depth, 0.25f, 1.0f);
        const float shade = facing * near;
        const Color c = faceColour(*f.s, f.face);
        if (style == 1) {  // a solid panel: dark, tinted, shaded
            beginPath();
            moveTo(p[0].x, p[0].y);
            for (int i = 1; i < n; ++i) lineTo(p[i].x, p[i].y);
            closePath();
            Color body = mix(Color(18, 20, 36), c, 0.18f + 0.25f * shade);
            body = mix(body, kWhite, 0.5f * f.glow);
            fillColor(alpha(times(body, 0.5f + 0.6f * shade), 0.85f * f.a));
            fill();
            return;
        }
        // an LED panel: a dark backing, then a grid of dots across the face (in the face's own plane, so they sit in perspective)
        beginPath();
        moveTo(p[0].x, p[0].y);
        for (int i = 1; i < n; ++i) lineTo(p[i].x, p[i].y);
        closePath();
        fillColor(alpha(Color(10, 4, 20), 0.6f * f.a));
        fill();
        const int N = std::clamp((int)(size / 9), 2, 11);
        beginPath();
        for (int i = 0; i < n; ++i) {  // each slice from the middle to an edge, filled with dots
            const Pt& u = p[i];
            const Pt& w = p[(i + 1) % n];
            for (int a = 0; a < N; ++a)
                for (int b = 0; a + b < N; ++b) {
                    const float wa = (a + 0.33f) / N, wb = (b + 0.33f) / N, wc = 1 - wa - wb;
                    const float x = cx * wc + u.x * wa + w.x * wb, y = cy * wc + u.y * wa + w.y * wb;
                    const float s = (u.s * wa + w.s * wb + (u.s + w.s) * 0.5f * wc) * 1.1f;
                    circle(x, y, std::clamp(s, 0.6f, 2.2f));
                }
        }
        const float bright = 0.3f + 0.6f * shade + 0.6f * f.glow;
        fillColor(alpha(mix(c, kWhite, 0.55f * f.glow), std::min(bright, 1.0f) * f.a));
        fill();
    }

    void drawEdges(const Shape& s, const std::vector<Pt>& p, float a, bool lit)
    {
        // edge colour by kind of room: plates orange, rooms green, 4D violet; nearer is brighter
        const Color base = s.dim == 2 ? kOrange : s.dim == 3 ? kGreen : kViolet;
        for (size_t e = 0; e < s.edges.size(); ++e) {
            const Pt& u = p[s.edges[e][0]];
            const Pt& w = p[s.edges[e][1]];
            float g = 0;
            if (lit)
                for (int wl : s.edgeWalls[e]) g = std::max(g, fGlow[std::min(wl, kMaxTaps - 1)]);
            const float near = std::clamp(0.45f + 0.55f * (u.z + w.z) * 0.5f + 0.25f, 0.25f, 1.0f);
            beginPath();
            moveTo(u.x, u.y);
            lineTo(w.x, w.y);
            neon(mix(base, kWhite, 0.6f * g), 1.1f + 0.9f * near + 1.2f * g, a * near);
        }
        // corners: small bright points
        beginPath();
        for (const Pt& q : p) circle(q.x, q.y, 1.4f * q.s);
        fillColor(alpha(mix(base, kWhite, 0.6f), 0.8f * a));
        fill();
    }

    void drawReadout()
    {
        const Box& v = kView;
        const Library& L = library();
        const Blend& b = fLive.blend;
        char buf[96];
        if (b.a != b.b && b.t > 0.005f)
            std::snprintf(buf, sizeof(buf), "> %s >> %s  %d%%", L[b.a].name, L[b.b].name, (int)std::lround(b.t * 100));
        else
            std::snprintf(buf, sizeof(buf), "> %s", L[b.a].name);
        label(v.x + 14, v.y + v.h - 34, buf, kGreen, 13, ALIGN_LEFT | ALIGN_MIDDLE);
        std::snprintf(buf, sizeof(buf), "  %.1f m  %.1f s  spin %.2f Hz", liveValue(kSize), liveValue(kDecay), liveValue(kSpin));
        label(v.x + 14, v.y + v.h - 16, buf, alpha(kGreen, 0.6f), 11, ALIGN_LEFT | ALIGN_MIDDLE);
    }

    // ---- the panels

    void drawShapePanel()
    {
        panel(kShapePanel, "SHAPE", kMagenta);
        const bool list = fValues[kPlaylist] > 0.5f;
        const int mode = modeOf(fValues);
        for (int m = 0; m < kNumModes; ++m) button(modeBox(m), kModeNames[m], list ? kDim : kMagenta, !list && m == mode);
        // what's playing now, big
        const Library& L = library();
        const Blend& b = fLive.blend;
        const Box& r = kReadout;
        fillBox(r, Color(4, 4, 10));
        outline(r, kFaint);
        const Shape& S = L[b.t < 0.5f ? b.a : b.b];
        neonText(r.x + r.w / 2, r.y + 20, S.name, kMagenta, S.walls() > 0 && std::strlen(S.name) > 10 ? 15 : 18, ALIGN_CENTER | ALIGN_MIDDLE);
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%s  %d WALLS", kModeNames[S.dim - 2], S.walls());
        label(r.x + r.w / 2, r.y + 38, buf, kInk, 10, ALIGN_CENTER | ALIGN_MIDDLE);
        if (b.a != b.b && b.t > 0.005f) {  // the morph: from, to, and a bar
            std::snprintf(buf, sizeof(buf), "%s > %s", L[b.a].shortName, L[b.b].shortName);
            label(r.x + r.w / 2, r.y + 52, buf, kViolet, 10, ALIGN_CENTER | ALIGN_MIDDLE);
            fillBox({r.x + 14, r.y + 60, r.w - 28, 3}, kFaint);
            fillBox({r.x + 14, r.y + 60, (r.w - 28) * b.t, 3}, kMagenta);
        }
        // the playlist (greyed out while it's off: you can still set it up, it just isn't playing)
        button(kPlaylistBox, "PLAYLIST", kOrange, list);
        const int n = slotCount(fValues);
        const float on = list ? 1.0f : 0.0f;
        auto grey = [&](const Color& c) { return list ? c : alpha(mix(c, kDim, 0.75f), 0.55f); };
        fSel = std::min(fSel, n - 1);
        for (int i = 0; i < kMaxSlots; ++i) {
            const Box c = chipBox(i);
            if (i < n) {
                const Shape& cs = L[slotShape(fValues, i)];
                const Color col = grey(cs.dim == 2 ? kOrange : cs.dim == 3 ? kGreen : kViolet);
                const bool playing = list && (i == b.posA || (b.t > 0.005f && i == b.posA + 1));
                fillBox(c, playing ? alpha(col, 0.25f) : kPanel);
                beginPath();
                rect(c.x + 0.5f, c.y + 0.5f, c.w - 1, c.h - 1);
                if (i == fSel) neon(col, 1.2f, 0.4f + 0.6f * on);
                else { strokeColor(alpha(col, 0.5f)); strokeWidth(1); stroke(); }
                label(c.x + c.w / 2, c.y + c.h / 2 + 1, cs.shortName, i == fSel && list ? kWhite : col, 8.5f, ALIGN_CENTER | ALIGN_MIDDLE);
            } else if (i == n) {
                outline(c, grey(kDim));
                label(c.x + c.w / 2, c.y + c.h / 2 + 1, "+", grey(kInk), 14, ALIGN_CENTER | ALIGN_MIDDLE);
            }
        }
        button(kSlotPrev, "<", grey(kOrange), false);
        button(kSlotNext, ">", grey(kOrange), false);
        fillBox(kSlotName, Color(4, 4, 10));
        outline(kSlotName, alpha(grey(kOrange), 0.5f));
        std::snprintf(buf, sizeof(buf), "%d: %s", fSel + 1, L[slotShape(fValues, fSel)].name);
        label(kSlotName.x + kSlotName.w / 2, kSlotName.y + 13, buf, grey(kOrange), 11, ALIGN_CENTER | ALIGN_MIDDLE);
        button(kSlotRemove, "REMOVE", grey(n > 1 ? kRed : kDim), false);
    }

    void drawRoomPanel() { panel(kRoomPanel, "ROOM", kGreen); }

    void drawLfoPanel()
    {
        panel(kLfoPanel, "LFO", kCyan);
        // its wave over one cycle, and where it is now
        const Box& g = kLfoGraph;
        fillBox(g, Color(4, 4, 10));
        outline(g, kFaint);
        const int wave = (int)std::lround(fValues[kLfoWave]);
        beginPath();
        for (int i = 0; i <= 60; ++i) {
            const float ph = i / 60.0f;
            float v;
            switch (wave) {
            case 0: v = std::sin(6.2831853f * ph); break;
            case 1: v = ph < 0.25f ? 4 * ph : ph < 0.75f ? 2 - 4 * ph : 4 * ph - 4; break;
            case 2: v = 2 * ph - 1; break;
            case 3: v = ph < 0.5f ? 1.0f : -1.0f; break;
            default: v = std::sin(6.2831853f * ph * 1.3f + 1) * 0.6f + std::sin(6.2831853f * ph * 2.7f) * 0.35f; break;
            }
            const float x = g.x + 4 + (g.w - 8) * ph, y = g.y + g.h / 2 - v * (g.h / 2 - 6);
            if (i == 0) moveTo(x, y);
            else lineTo(x, y);
        }
        neon(kCyan, 1.1f, 0.8f);
        const float px = g.x + 4 + (g.w - 8) * fLive.lfoPhase, py = g.y + g.h / 2 - fLive.lfo * (g.h / 2 - 6);
        beginPath();
        circle(px, py, 2.8f);
        fillColor(kWhite);
        fill();
        label(g.x + g.w / 2, g.y + g.h + 12, kLfoWaves[std::clamp(wave, 0, 4)], kDim, 9, ALIGN_CENTER | ALIGN_MIDDLE);
        // the plug you drag onto a knob
        const Box& h = kHandle;
        fillBox(h, fLinking ? alpha(kOrange, 0.18f) : Color(4, 4, 10));
        beginPath();
        rect(h.x + 0.5f, h.y + 0.5f, h.w - 1, h.h - 1);
        neon(kOrange, 1, 0.8f);
        label(h.x + h.w / 2, h.y + 18, "WIRE", kOrange, 10, ALIGN_CENTER | ALIGN_MIDDLE);
        label(h.x + h.w / 2, h.y + 32, "ME", kOrange, 10, ALIGN_CENTER | ALIGN_MIDDLE);
        beginPath();
        circle(h.x + h.w / 2, h.y + 70, 9);
        fillColor(kBg);
        fill();
        neon(kOrange, 1.6f, 0.6f + 0.4f * std::fabs(fLive.lfo));
        beginPath();
        circle(h.x + h.w / 2, h.y + 70, 3.5f);
        fillColor(alpha(kOrange, 0.5f + 0.5f * std::fabs(fLive.lfo)));
        fill();
    }

    // ---- the wires, hanging from the LFO's plug down and over into each knob

    void cable()
    {
        lineCap(ROUND);
        strokeColor(Color(0, 0, 0, 0.75f));
        strokeWidth(5);
        stroke();
        strokeColor(alpha(kOrange, 0.25f));
        strokeWidth(7);
        stroke();
        strokeColor(alpha(mix(kOrange, kWhite, 0.2f), 0.95f));
        strokeWidth(2);
        stroke();
    }
    void jack(float x, float y)
    {
        beginPath();
        circle(x, y, 4);
        fillColor(kBg);
        fill();
        strokeColor(kOrange);
        strokeWidth(1.6f);
        stroke();
    }

    void drawWires()
    {
        const float x0 = kHandle.x + kHandle.w / 2, y0 = kHandle.y + 70;
        int n = 0;
        for (const Ctl& c : fCtls) {
            const int d = destIndex(paramOf(c));
            if (d < 0 || fValues[linkParam(d)] == 0 || hidden(c)) continue;
            ++n;
            const float tx = c.b.x + c.b.w - 6, ty = c.b.y + 8;  // plugs into the frame's cut top-right corner
            // sags below both ends, more the further it reaches, and swings a little
            // (kept inside the window: the low point stops just above the bottom edge)
            const float sag = 40 + 0.22f * std::hypot(tx - x0, ty - y0);
            const float sway = 4 * std::sin(fTime * 1.3f + n);
            const float low = std::min(std::max(y0, ty) + sag, kH - 14);
            beginPath();
            moveTo(x0, y0);
            bezierTo(x0 + (tx - x0) * 0.15f + sway, low, tx - sway, ty + (low - ty) * 0.8f, tx, ty);
            cable();
            jack(tx, ty);
        }
        jack(x0, y0);
    }

    // ---- knobs

    bool tagBox(const Ctl& c, Box& r) const
    {
        const int d = destIndex(paramOf(c));
        if (d < 0 || fValues[linkParam(d)] == 0 || hidden(c)) return false;
        r = {c.b.x + c.b.w / 2 - 15, c.b.y + c.b.h - 13, 30, 12};  // under the fader's frame
        return true;
    }

    void valueText(int p, char* buf, size_t n) const
    {
        const float v = fValues[p];
        const Library& L = library();
        if (p == kSides) {  // which shape SIDES is on
            const int m = modeOf(fValues), cnt = kModeFirst[m + 1] - kModeFirst[m];
            std::snprintf(buf, n, "%s", L[kModeFirst[m] + std::clamp((int)std::lround(v * (cnt - 1)), 0, cnt - 1)].shortName);
        } else if (p == kLfoWave) std::snprintf(buf, n, "%s", kLfoWaves[std::clamp((int)std::lround(v), 0, 4)]);
        else if (p == kLfoDiv) std::snprintf(buf, n, "%s", kDivNames[std::clamp((int)std::lround(v), 0, 11)]);
        else if (info(p).kind == kSwitch) std::snprintf(buf, n, "%s", v > 0.5f ? "ON" : "OFF");
        else if (!std::strcmp(info(p).unit, "%")) std::snprintf(buf, n, "%d%%", (int)std::lround(v * 100));
        else if (p == kSize) std::snprintf(buf, n, "%.1fm", v);
        else if (p == kDecay) std::snprintf(buf, n, v < 10 ? "%.2fs" : "%.1fs", v);
        else if (p == kPredelay) std::snprintf(buf, n, "%dms", (int)std::lround(v));
        else if (p == kSpin || p == kLfoRate) std::snprintf(buf, n, v < 1 ? "%.2fHz" : "%.1fHz", v);
        else std::snprintf(buf, n, "%g", v);
    }

    void drawCtl(const Ctl& c)
    {
        const int p = paramOf(c);
        const Kind kind = info(p).kind;
        const float cx = c.b.x + c.b.w / 2;
        const bool list = fValues[kPlaylist] > 0.5f;
        const bool dim = (p == kSides && list) || (p == kMorph && (!list || slotCount(fValues) < 2));
        const Color col = dim ? kDim : c.col;
        char buf[48];
        valueText(p, buf, sizeof(buf));
        const int d = destIndex(p);
        if (fLinking && d >= 0)  // carrying the plug: where it can go
            outline({c.b.x + 2, c.b.y + 2, c.b.w - 4, c.b.h - 4}, alpha(kOrange, 0.7f));
        // early-80s vector-terminal look: a cut-corner frame with the caption cut into its top edge
        const Box f = kind == kKnob ? faderFrame(c) : Box{c.b.x + 5, c.b.y + 5, c.b.w - 10, 54};
        chamfer(f, 6);
        strokeColor(alpha(col, dim ? 0.25f : 0.45f));
        strokeWidth(1);
        stroke();
        const char* cap = info(p).caption;
        const float capW = std::strlen(cap) * 5.6f + 6;
        fillBox({cx - capW / 2, f.y - 5, capW, 10}, kPanel);
        label(cx, f.y + 0.5f, cap, dim ? kDim : mix(col, kWhite, 0.35f), 8.5f, ALIGN_CENTER | ALIGN_MIDDLE);
        if (kind == kSwitch) {
            const bool on = fValues[p] > 0.5f;
            const Box sw = {cx - 18, f.y + 16, 36, 18};
            chamfer(sw, 4);
            fillColor(on ? alpha(col, 0.25f) : Color(4, 4, 10));
            fill();
            if (on) neon(col, 1.1f);
            else { strokeColor(alpha(col, 0.5f)); strokeWidth(1); stroke(); }
            label(cx, sw.y + 9.5f, on ? "ON" : "OFF", on ? kWhite : alpha(col, 0.7f), 10, ALIGN_CENTER | ALIGN_MIDDLE);
            blocks(cx, f.y + 44, on ? 1.0f : 0.0f, 4, col);
            return;
        }
        if (kind == kChoice) {
            const Box rd = {f.x + 6, f.y + 16, f.w - 12, 18};
            fillBox(rd, Color(4, 4, 10));
            outline(rd, alpha(col, 0.4f));
            label(cx, rd.y + 9.5f, buf, mix(col, kWhite, 0.4f), 10, ALIGN_CENTER | ALIGN_MIDDLE);
            arrow(rd.x - 1, rd.y + 9, -1, col);
            arrow(rd.x + rd.w + 1, rd.y + 9, 1, col);
            const int n = (int)paramMax(p) + 1, at = (int)std::lround(fValues[p]);
            for (int i = 0; i < n; ++i) {  // which one of how many, as a row of pips
                beginPath();
                rect(cx - n * 2.5f + i * 5.0f, f.y + 42, 3, 3);
                fillColor(i == at ? mix(col, kWhite, 0.4f) : kFaint);
                fill();
            }
            return;
        }
        // a mixer fader: a slot, an LED ladder lit up to the value on the left, ticks on the right, a cap
        const float n = toNorm(p, fValues[p]);
        float top, bottom;
        faderTravel(c, top, bottom);
        const float H = bottom - top, capY = bottom - n * H;
        const int segs = std::max(6, (int)(H / 4.5f));
        const int lit = (int)std::lround(n * segs);
        beginPath();
        for (int i = lit; i < segs; ++i) rect(cx - 13, bottom - (i + 1) * H / segs + 1, 6, H / segs - 1.6f);
        fillColor(kFaint);
        fill();
        if (lit > 0) {
            beginPath();
            for (int i = 0; i < lit; ++i) rect(cx - 13, bottom - (i + 1) * H / segs + 1, 6, H / segs - 1.6f);
            fillColor(alpha(mix(col, kWhite, 0.15f), dim ? 0.4f : 1.0f));
            fill();
        }
        beginPath();  // ticks: every quarter long, the rest short
        for (int k = 0; k <= 8; ++k) {
            const float y = bottom - H * k / 8;
            moveTo(cx + 6, y);
            lineTo(cx + (k % 2 ? 9 : 12), y);
        }
        strokeColor(alpha(col, 0.35f));
        strokeWidth(1);
        stroke();
        fillBox({cx - 1.5f, top - 3, 3, H + 6}, Color(0, 0, 0));  // the slot
        outline({cx - 2.5f, top - 4, 5, H + 8}, alpha(col, 0.25f));
        // the LFO's reach beside the slot, and where it has the fader now
        if (d >= 0 && fValues[linkParam(d)] != 0) {
            const float amt = std::fabs(fValues[linkParam(d)]);
            const float lo = std::clamp(n - amt, 0.0f, 1.0f), hi = std::clamp(n + amt, 0.0f, 1.0f);
            fillBox({cx + 14, bottom - hi * H, 2, std::max((hi - lo) * H, 1.0f)}, kOrange);
            const float ly = bottom - toNorm(p, liveValue(p)) * H;
            fillBox({cx - 7, ly - 1, 14, 2}, kWhite);
            Box t;
            tagBox(c, t);
            fillBox(t, Color(4, 4, 10));
            outline(t, kOrange);
            char tb[16];
            std::snprintf(tb, sizeof(tb), "%+d", (int)std::lround(fValues[linkParam(d)] * 100));
            label(t.x + t.w / 2, t.y + t.h / 2 + 0.5f, tb, kOrange, 9, ALIGN_CENTER | ALIGN_MIDDLE);
        }
        // the cap: a cut-corner block with a bright groove across it
        const Box capB = {cx - 11, capY - 6, 22, 12};
        chamfer(capB, 3);
        fillColor(Color(10, 12, 24));
        fill();
        neon(col, 1.1f, dim ? 0.4f : 1.0f);
        beginPath();
        moveTo(cx - 7, capY);
        lineTo(cx + 7, capY);
        strokeColor(dim ? kDim : kWhite);
        strokeWidth(1.4f);
        stroke();
        // the readout: a little boxed display under it
        const Box rd = {f.x + 2, f.y + f.h - 17, f.w - 4, 13};
        fillBox(rd, Color(4, 4, 10));
        outline(rd, alpha(col, 0.3f));
        label(cx, rd.y + 7, buf, dim ? kDim : mix(col, kWhite, 0.45f), 8.5f, ALIGN_CENTER | ALIGN_MIDDLE);
    }

    // a fader's frame (room left under it for a wire's tag), and how far its cap travels
    static Box faderFrame(const Ctl& c) { return {c.b.x + 3, c.b.y + 5, c.b.w - 6, c.b.h - 20}; }
    static void faderTravel(const Ctl& c, float& top, float& bottom)
    {
        const Box f = faderFrame(c);
        top = f.y + 14;
        bottom = f.y + f.h - 26;
    }

    // a box with its corners cut off (on the path, not drawn yet)
    void chamfer(const Box& b, float k)
    {
        beginPath();
        moveTo(b.x + k, b.y + 0.5f);
        lineTo(b.x + b.w - k, b.y + 0.5f);
        lineTo(b.x + b.w - 0.5f, b.y + k);
        lineTo(b.x + b.w - 0.5f, b.y + b.h - k);
        lineTo(b.x + b.w - k, b.y + b.h - 0.5f);
        lineTo(b.x + k, b.y + b.h - 0.5f);
        lineTo(b.x + 0.5f, b.y + b.h - k);
        lineTo(b.x + 0.5f, b.y + k);
        closePath();
    }
    // a small solid triangle pointing left (-1) or right (1)
    void arrow(float x, float y, int dir, const Color& c)
    {
        beginPath();
        moveTo(x + dir * 5, y);
        lineTo(x, y - 4);
        lineTo(x, y + 4);
        closePath();
        fillColor(c);
        fill();
    }
    // a row of blocks, lit from the left (a switch's state)
    void blocks(float cx, float y, float amount, int n, const Color& c)
    {
        for (int i = 0; i < n; ++i) {
            beginPath();
            rect(cx - n * 4.0f + i * 8.0f + 1, y, 6, 3);
            fillColor(i < amount * n ? mix(c, kWhite, 0.2f) : kFaint);
            fill();
        }
    }

    // testing hook: the frame just drawn
    void dumpFrontBuffer(const std::string& path)
    {
        const int w = (int)getWidth(), h = (int)getHeight();
        std::vector<uint8_t> px((size_t)w * h * 4);
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        if (FILE* f = std::fopen(path.c_str(), "wb")) {
            std::fprintf(f, "P6 %d %d 255\n", w, h);
            for (int y = h - 1; y >= 0; --y)  // OpenGL rows run bottom-up
                for (int x = 0; x < w; ++x)
                    std::fwrite(&px[((size_t)y * w + x) * 4], 1, 3, f);
            std::fclose(f);
        }
    }

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HyperroomUI)
};

UI* createUI()
{
    return new HyperroomUI();
}

END_NAMESPACE_DISTRHO
