#include <hum/dsp/Wavetable.hpp>

#include <hum/dsp/Math.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace hum::dsp
{
    namespace
    {
        constexpr auto max_frequency = std::numeric_limits<core::Sample>::max();
        constexpr ParameterInfo wavetable_info[] = {
            {"frequency", "Hz", -max_frequency, max_frequency, 0.0f}
        };
    }

    Wavetable::Wavetable(std::span<const core::Sample> samples)
        : samples_(samples.begin(), samples.end()) {}

    std::shared_ptr<const Wavetable> Wavetable::create(std::span<const core::Sample> samples)
    {
        if (samples.size() < 2 || !std::ranges::all_of(samples, [](auto sample) { return is_finite(sample); }))
            return {};

        return std::shared_ptr<const Wavetable>(new Wavetable(samples));
    }

    core::Sample Wavetable::lookup(double cycles) const noexcept
    {
        if (!is_finite(cycles))
            return 0.0f;

        const double phase = cycles >= 0.0 && cycles < 1.0 ? cycles : wrap_normalized_phase(cycles);
        const double position = phase * static_cast<double>(samples_.size());
        // Rounding near one cycle can land on the wrapped endpoint.
        if (position >= static_cast<double>(samples_.size()))
            return samples_.front();

        const auto index = static_cast<std::size_t>(position);
        const auto next = index + 1 == samples_.size() ? 0 : index + 1;
        return static_cast<core::Sample>(std::lerp(static_cast<double>(samples_[index]),
                                                  static_cast<double>(samples_[next]),
                                                  position - static_cast<double>(index)));
    }

    WavetableOscillator::WavetableOscillator(std::shared_ptr<const Wavetable> table) noexcept
        : table_(std::move(table)) {}

    bool WavetableOscillator::prepare(core::ProcessingSpec spec) noexcept
    {
        if (!table_ || !spec.valid())
            return false;
        spec_ = spec;
        reset();
        return true;
    }

    void WavetableOscillator::reset() noexcept
    {
        phase_ = PhaseAccumulator{};
    }

    bool WavetableOscillator::reset_phase(double cycles) noexcept
    {
        return phase_.reset(cycles);
    }

    double WavetableOscillator::phase() const noexcept
    {
        return phase_.phase();
    }

    std::span<const ParameterInfo> WavetableOscillator::parameters() const noexcept
    {
        return wavetable_info;
    }

    bool WavetableOscillator::process(core::ProcessingContext context, core::AudioView block,
                                      std::span<const SignalView> signals) noexcept
    {
        if (!table_ || !spec_ || !spec_->accepts(context, block) || signals.size() > 1)
            return false;

        const auto frequency = signals.empty() ? SignalView::scalar(wavetable_info[0].default_value) : signals[0];
        if (!frequency.covers(context))
            return false;

        for (std::size_t frame = 0; frame < context.frames; ++frame)
        {
            core::Sample sample = 0.0f;
            const double hz = *frequency.value_at(context.sample_position + frame);
            if (is_valid_frequency(hz, FrequencyDomain::signed_nyquist, context.sample_rate))
            {
                sample = table_->lookup(phase_.phase());
                static_cast<void>(phase_.advance(hz / context.sample_rate));
            }

            for (std::size_t channel = 0; channel < block.channels().count; ++channel)
                *block.sample(channel, frame) = sample;
        }
        return true;
    }
}
