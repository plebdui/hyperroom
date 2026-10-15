// What the plugin (sound) and its window share: the live shape, how it's
// turned, the LFO and the levels, so the picture matches what you hear.
#pragma once

#include "DistrhoPlugin.hpp"
#include "Engine.hpp"
#include "Presets.hpp"
#include <atomic>

START_NAMESPACE_DISTRHO

// written by the audio thread after every block, read by the window.
// A count that is odd while writing tells the window to try again.
struct LiveView {
    std::atomic<uint32_t> seq{0};
    hr::Live data;

    void write(const hr::Engine& e) noexcept
    {
        seq.fetch_add(1, std::memory_order_acq_rel);
        std::atomic_thread_fence(std::memory_order_release);
        e.live(data);
        seq.fetch_add(1, std::memory_order_release);
    }
    bool read(hr::Live& out) const noexcept
    {
        for (int tries = 0; tries < 8; ++tries) {
            const uint32_t s = seq.load(std::memory_order_acquire);
            if (s & 1) continue;
            out = data;
            std::atomic_thread_fence(std::memory_order_acquire);
            if (seq.load(std::memory_order_relaxed) == s) return true;
        }
        return false;
    }
};

class HyperroomPlugin : public Plugin {
public:
    HyperroomPlugin();
    LiveView view;

protected:
    const char* getLabel() const override { return "Hyperroom"; }
    const char* getDescription() const override
    {
        return "Reverb where the room is a shape you pick and morph: 2D plates, 3D rooms and 4D hyper-rooms. Every wall is an echo, and the room's width in every direction tunes the tail.";
    }
    const char* getMaker() const override { return "plebdui"; }
    const char* getHomePage() const override { return DISTRHO_PLUGIN_URI; }
    const char* getLicense() const override { return "ISC"; }
    uint32_t getVersion() const override { return d_version(1, 0, 0); }

    void initAudioPort(bool input, uint32_t index, AudioPort& port) override;
    void initParameter(uint32_t index, Parameter& parameter) override;
    void initProgramName(uint32_t index, String& name) override;
    void loadProgram(uint32_t index) override;
    float getParameterValue(uint32_t index) const override;
    void setParameterValue(uint32_t index, float value) override;
    void activate() override;
    void sampleRateChanged(double newSampleRate) override;
    void run(const float** inputs, float** outputs, uint32_t frames) override;

private:
    float fParams[hr::kParamCount];
    hr::Engine fEngine{fParams};
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HyperroomPlugin)
};

END_NAMESPACE_DISTRHO
