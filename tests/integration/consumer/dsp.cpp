#include <hum/dsp/Conversions.hpp>
#include <hum/dsp/Interpolation.hpp>
#include <hum/dsp/Random.hpp>
#include <hum/dsp/Tempo.hpp>
#include <hum/dsp/Windows.hpp>

static_assert(hum::dsp::hz_to_normalized_frequency(12000.0, 48000.0) == 0.25);

int main()
{
    hum::dsp::Random random(0);
    return hum::dsp::midi_note_to_hz(69.0) == 440.0
        && hum::dsp::hz_to_midi_note(880.0f) == 81.0f
        && hum::dsp::beats_to_samples(0.5, 120.0, 48000.0) == 12000u
        && hum::dsp::interpolate_linear(0.0, 1.0, 0.5) == 0.5
        && hum::dsp::hann_window(0, 1) == 1.0
        && random.next_uint64() == 0xe220a8397b1dcdafULL ? 0 : 1;
}
