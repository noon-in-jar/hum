#pragma once

#include <hum/dsp/Oscillator.hpp>

#include <cstdint>
#include <filesystem>

namespace synthesis
{
    struct Settings
    {
        std::uint32_t sample_rate = 48000;
        float frequency = 440.0f;
        double seconds = 2.0;
        float amplitude = 0.25f;
        float pulse_width = 0.25f;
    };

    [[nodiscard]] bool render(const Settings& settings, hum::dsp::Waveform waveform,
                              const std::filesystem::path& path);
}
