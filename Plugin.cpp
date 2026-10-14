#include "Shared.hpp"

START_NAMESPACE_DISTRHO

HyperroomPlugin::HyperroomPlugin()
    : Plugin(hr::kParamCount, (uint32_t)hr::presets().size(), 0)
{
    for (int p = 0; p < hr::kParamCount; ++p)
        fParams[p] = hr::paramDefault(p);
    fEngine.setSampleRate((float)getSampleRate());
}

void HyperroomPlugin::initAudioPort(bool input, uint32_t index, AudioPort& port)
{
    port.groupId = kPortGroupStereo;
    Plugin::initAudioPort(input, index, port);
}

void HyperroomPlugin::initParameter(uint32_t index, Parameter& p)
{
    using namespace hr;
    const int i = (int)index;
    p.hints = kParameterIsAutomatable;
    p.ranges.min = paramMin(i);
    p.ranges.max = paramMax(i);
    p.ranges.def = paramDefault(i);
    p.name = paramName(i).c_str();
    p.symbol = paramSymbol(i).c_str();
    p.unit = info(i).unit;
    if (info(i).curve == kLog) p.hints |= kParameterIsLogarithmic;
    const Kind kind = info(i).kind;
    if (kind == kInt || kind == kChoice) p.hints |= kParameterIsInteger;
    if (kind == kSwitch) p.hints |= kParameterIsBoolean | kParameterIsInteger;
    // the choices, by name
    auto names = [&](int n, auto name) {
        ParameterEnumerationValue* v = new ParameterEnumerationValue[n];
        for (int k = 0; k < n; ++k) { v[k].value = (float)k; v[k].label = name(k); }
        p.enumValues.count = (uint8_t)n;
        p.enumValues.restrictedMode = true;
        p.enumValues.values = v;
    };
    if (i == kMode) names(kNumModes, [](int k) { return kModeNames[k]; });
    if (i >= kSlot0 && i < kSlot0 + kMaxSlots) names(kNumShapes, [](int k) { return library()[k].name; });
    if (i == kLfoWave) names(5, [](int k) { return kLfoWaves[k]; });
    if (i == kLfoDiv) names(12, [](int k) { return kDivNames[k]; });
    if (i == kViewMode) {  // only how the window looks: saved with the project, kept out of automation lists
        names(3, [](int k) { return kViewNames[k]; });
        p.hints &= ~kParameterIsAutomatable;
    }
}

void HyperroomPlugin::initProgramName(uint32_t index, String& name)
{
    name = hr::presets()[index].name;
}

void HyperroomPlugin::loadProgram(uint32_t index)
{
    hr::presetValues((int)index, fParams);
}

float HyperroomPlugin::getParameterValue(uint32_t index) const
{
    return index < (uint32_t)hr::kParamCount ? fParams[index] : 0.0f;
}

void HyperroomPlugin::setParameterValue(uint32_t index, float value)
{
    if (index < (uint32_t)hr::kParamCount)
        fParams[index] = value;
}

void HyperroomPlugin::activate()
{
    fEngine.setSampleRate((float)getSampleRate());
    fEngine.reset();
}

void HyperroomPlugin::sampleRateChanged(double newSampleRate)
{
    fEngine.setSampleRate((float)newSampleRate);
}

void HyperroomPlugin::run(const float** inputs, float** outputs, uint32_t frames)
{
    const TimePosition& tp = getTimePosition();
    fEngine.setTransport(tp.playing && tp.bbt.valid,
                         tp.bbt.valid ? (tp.bbt.bar - 1) * tp.bbt.beatsPerBar + (tp.bbt.beat - 1) + tp.bbt.tick / tp.bbt.ticksPerBeat : 0,
                         tp.bbt.valid ? tp.bbt.beatsPerMinute : 120);
    fEngine.process(inputs[0], inputs[1], outputs[0], outputs[1], frames);
    view.write(fEngine);
}

Plugin* createPlugin()
{
    return new HyperroomPlugin();
}

END_NAMESPACE_DISTRHO
