#include <hum/dsp/Wavetable.hpp>

#include <hum/dsp/Fft.hpp>
#include <hum/dsp/Math.hpp>

#include <algorithm>
#include <bit>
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

    BandLimitedWavetable::BandLimitedWavetable(std::vector<Level> levels)
        : levels_(std::move(levels)) {}

    std::shared_ptr<const BandLimitedWavetable> BandLimitedWavetable::create(
        std::span<const core::Sample> samples)
    {
        const auto size = samples.size();
        if (size < 2 || size > max_table_size || !std::has_single_bit(size)
            || !std::ranges::all_of(samples, [](auto s) { return s >= -1.0f && s <= 1.0f; }))
            return {};

        std::vector<Level> levels;
        levels.push_back({size / 2, Wavetable::create(samples)});
        FftPlan plan(size);
        std::vector<std::complex<double>> bins(samples.begin(), samples.end());
        std::vector<std::complex<double>> period(size);
        std::vector<core::Sample> waveform(size);
        if (!plan.transform(bins, bins))
            return {};

        for (auto limit = size / 4;; limit /= 2)
        {
            std::fill(bins.begin() + static_cast<std::ptrdiff_t>(limit + 1),
                      bins.end() - static_cast<std::ptrdiff_t>(limit), std::complex<double>{});
            if (!plan.transform(bins, period, FourierDirection::inverse))
                return {};
            std::ranges::transform(period, waveform.begin(),
                                   [](auto sample) { return static_cast<core::Sample>(sample.real()); });
            levels.push_back({limit, Wavetable::create(waveform)});
            if (limit == 0)
                break;
        }
        return std::shared_ptr<const BandLimitedWavetable>(new BandLimitedWavetable(std::move(levels)));
    }

    core::Sample BandLimitedWavetable::lookup(double cycles, double increment) const noexcept
    {
        const double step = std::abs(increment);
        if (!(step <= 0.5))
            return 0.0f;
        for (std::size_t i = 0; i + 1 < levels_.size(); ++i)
        {
            const auto& level = levels_[i];
            const double frequency = step * static_cast<double>(level.harmonics);
            if (frequency < 0.5)
            {
                const auto rich = level.table->lookup(cycles);
                if (frequency <= 0.45)
                    return rich;
                return std::lerp(rich, levels_[i + 1].table->lookup(cycles),
                                 static_cast<float>((frequency - 0.45) / 0.05));
            }
        }
        return levels_.back().table->lookup(cycles);
    }

    WavetableOscillator::WavetableOscillator(std::shared_ptr<const Wavetable> table) noexcept
        : table_(std::move(table)) {}

    WavetableOscillator WavetableOscillator::band_limited(
        std::shared_ptr<const BandLimitedWavetable> table) noexcept
    {
        WavetableOscillator oscillator(nullptr);
        oscillator.levels_ = std::move(table);
        return oscillator;
    }

    bool WavetableOscillator::prepare(core::ProcessingSpec spec) noexcept
    {
        if ((!table_ && !levels_) || !spec.valid())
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
        if ((!table_ && !levels_) || !spec_ || !spec_->accepts(context, block) || signals.size() > 1)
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
                const double step = hz / context.sample_rate;
                sample = levels_ ? levels_->lookup(phase_.phase(), step) : table_->lookup(phase_.phase());
                static_cast<void>(phase_.advance(step));
            }

            for (std::size_t channel = 0; channel < block.channels().count; ++channel)
                *block.sample(channel, frame) = sample;
        }
        return true;
    }
}
