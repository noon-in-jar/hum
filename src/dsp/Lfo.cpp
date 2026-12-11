#include <hum/dsp/Lfo.hpp>

#include <hum/dsp/Math.hpp>

#include <array>
#include <limits>

namespace hum::dsp
{
    Lfo::Lfo(Waveform waveform) noexcept : oscillator_(waveform) {}

    bool Lfo::prepare(double audio_sample_rate, core::SampleCount frames_per_tick,
                      std::size_t max_ticks, core::Sample frequency) noexcept
    {
        if (!core::is_valid_sample_rate(audio_sample_rate) || frames_per_tick == 0)
            return false;
        const double control_rate = audio_sample_rate / static_cast<double>(frames_per_tick);
        if (!is_valid_frequency(static_cast<double>(frequency), FrequencyDomain::signed_nyquist, control_rate)
            || !oscillator_.prepare({control_rate, max_ticks, {}}))
            return false;

        control_rate_ = control_rate;
        frames_per_tick_ = frames_per_tick;
        frequency_ = frequency;
        return true;
    }

    void Lfo::reset() noexcept
    {
        oscillator_.reset();
    }

    std::optional<SignalView> Lfo::render(std::span<core::Sample> values,
                                          core::SampleCount first_audio_frame) noexcept
    {
        const auto remaining = std::numeric_limits<core::SampleCount>::max() - first_audio_frame;
        if (frames_per_tick_ == 0 || values.size() > remaining / frames_per_tick_)
            return std::nullopt;

        const auto block = core::AudioView::create(values, {}, values.size(), core::SampleOrder::planar);
        const std::array signals{SignalView::scalar(frequency_)};
        if (!block || !oscillator_.process({control_rate_, 0, values.size()}, *block, signals))
            return std::nullopt;

        return SignalView::control(values, first_audio_frame, frames_per_tick_);
    }
}
