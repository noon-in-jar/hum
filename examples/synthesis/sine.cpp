#include "Render.hpp"

#include <iostream>

int main(int argc, char** argv)
{
    if (argc > 2)
    {
        std::cerr << "Usage: hum_synthesis_sine [output.wav]\n";
        return 2;
    }

    constexpr synthesis::Settings settings{};
    return synthesis::render(settings, hum::dsp::Waveform::sine, argc == 2 ? argv[1] : "sine.wav") ? 0 : 1;
}
