#include "Render.hpp"

#include <iostream>

int main(int argc, char** argv)
{
    if (argc > 2)
    {
        std::cerr << "Usage: hum_synthesis_waveforms [output-directory]\n";
        return 2;
    }

    using hum::dsp::Waveform;
    constexpr synthesis::Settings settings{};
    constexpr struct
    {
        Waveform waveform;
        const char* filename;
    } files[] = {
        {Waveform::sine, "sine.wav"},
        {Waveform::triangle, "triangle.wav"},
        {Waveform::saw, "sawtooth.wav"},
        {Waveform::square, "square.wav"},
        {Waveform::pulse, "pulse.wav"}
    };
    const std::filesystem::path directory = argc == 2 ? argv[1] : ".";
    for (const auto& file : files)
    {
        if (!synthesis::render(settings, file.waveform, directory / file.filename))
            return 1;
    }
    return 0;
}
