#include <hum/core/AudioBuffer.hpp>
#include <hum/dsp/Automation.hpp>
#include <hum/dsp/Conversions.hpp>
#include <hum/dsp/Effects.hpp>
#include <hum/dsp/Envelope.hpp>
#include <hum/dsp/Fft.hpp>
#include <hum/dsp/Gain.hpp>
#include <hum/dsp/Interpolation.hpp>
#include <hum/dsp/Modulation.hpp>
#include <hum/dsp/Oscillator.hpp>
#include <hum/dsp/Random.hpp>
#include <hum/dsp/Resampler.hpp>
#include <hum/dsp/Tempo.hpp>
#include <hum/dsp/Windows.hpp>

#include <complex>

static_assert(hum::dsp::hz_to_normalized_frequency(12000.0, 48000.0) == 0.25);

int main()
{
    hum::dsp::Random random(0);
    hum::dsp::FftPlan fft(1);
    std::complex<double> spectrum[] = {{2.0, 0.0}};
    const hum::dsp::ResamplerPlan resampler(48000, 24000);
    const float input[] = {0.5f, 0.5f};
    float resampled[] = {0.0f};
    hum::core::AudioBuffer buffer;
    hum::dsp::Gain gain;
    if (!buffer.prepare({}, 1) || !gain.prepare({48000, 1, {}}))
        return 1;
    auto block = buffer.view();
    *block.sample(0, 0) = 0.5f;
    const auto parameter = hum::dsp::SignalView::scalar(2.0f);
    hum::dsp::Oscillator oscillator(hum::dsp::Waveform::square);
    hum::dsp::Envelope envelope({});
    hum::dsp::AmplitudeModulation am(hum::dsp::AmplitudeModulationMode::amplitude);
    hum::dsp::PitchShift pitch;
    const auto ramp = hum::dsp::Ramp::create(0, 2, 0, 1);
    return gain.process({48000, 0, 1}, block, {&parameter, 1}) && *block.sample(0, 0) == 1.0f
        && oscillator.prepare({48000, 1, {}})
        && oscillator.process({48000, 0, 1}, block) && *block.sample(0, 0) == 1.0f
        && envelope.prepare({48000, 1, {}})
        && envelope.process({48000, 0, 1}, block, {&parameter, 1}) && *block.sample(0, 0) == 1.0f
        && am.prepare({48000, 1, {}})
        && am.process({48000, 0, 1}, block, {&parameter, 1}) && *block.sample(0, 0) == 3.0f
        && pitch.prepare({48000, 1, {}}) && pitch.latency() == 0
        && pitch.process({48000, 0, 1}, block) && *block.sample(0, 0) == 3.0f
        && ramp && ramp->value_at(1) == 0.5f
        && hum::dsp::midi_note_to_hz(69.0) == 440.0
        && hum::dsp::hz_to_midi_note(880.0f) == 81.0f
        && hum::dsp::beats_to_samples(0.5, 120.0, 48000.0) == 12000u
        && hum::dsp::interpolate_linear(0.0, 1.0, 0.5) == 0.5
        && hum::dsp::hann_window(0, 1) == 1.0
        && random.next_uint64() == 0xe220a8397b1dcdafULL
        && fft.transform(spectrum, spectrum) && spectrum[0].real() == 2.0
        && resampler.process(input, resampled) && resampled[0] == 0.5f ? 0 : 1;
}
