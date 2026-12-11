#include <hum/dsp/Oscillator.hpp>

#include <hum/dsp/Math.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace hum::dsp
{
    namespace
    {
        constexpr auto max_frequency = std::numeric_limits<core::Sample>::max();
        constexpr ParameterInfo oscillator_info[] = {
            {"frequency", "Hz", -max_frequency, max_frequency, 0.0f},
            {"pulse_width", "fraction", 0.0f, 1.0f, 0.5f},
            {"phase_reset", "cycles", -1.0f, 1.0f, -1.0f},
            {"phase_offset", "cycles", -max_frequency, max_frequency, 0.0f}
        };

        [[nodiscard]] double poly_blep(double phase, double step) noexcept
        {
            if (phase < step)
            {
                const double distance = 1.0 - phase / step;
                return -distance * distance;
            }
            if (phase > 1.0 - step)
            {
                const double distance = 1.0 - (1.0 - phase) / step;
                return distance * distance;
            }
            return 0.0;
        }

        [[nodiscard]] core::Sample waveform_sample(Waveform waveform, double phase, double width) noexcept
        {
            switch (waveform)
            {
            case Waveform::sine: return static_cast<core::Sample>(std::sin(two_pi<double> * phase));
            case Waveform::triangle: return static_cast<core::Sample>(1.0 - 4.0 * std::abs(phase - 0.5));
            case Waveform::saw: return static_cast<core::Sample>(2.0 * phase - 1.0);
            case Waveform::square: return phase < 0.5 ? 1.0f : -1.0f;
            case Waveform::pulse: return phase < width ? 1.0f : -1.0f;
            }
            return 0.0f;
        }
        [[nodiscard]] core::Sample corrected_sample(Waveform waveform, double phase,
                                                       double width, double step) noexcept
        {
            const double naive = waveform_sample(waveform, phase, width);
            if (step == 0.0 || waveform == Waveform::sine || waveform == Waveform::triangle)
                return static_cast<core::Sample>(naive);

            const double wrap_correction = poly_blep(phase, step);
            double corrected = naive - wrap_correction;
            double dc = 0.0;
            if (waveform != Waveform::saw)
            {
                const double duty = waveform == Waveform::square ? 0.5 : width;
                if (duty == 0.0 || duty == 1.0)
                    return static_cast<core::Sample>(naive);
                dc = 2.0 * duty - 1.0;
                corrected = naive + wrap_correction - poly_blep(wrap_normalized_phase(phase - duty), step);
            }

            // Taper the discontinuous waveform's AC component in the final Nyquist interval.
            const double amount = std::clamp((0.5 - step) / 0.1, 0.0, 1.0);
            return static_cast<core::Sample>(std::lerp(dc, std::clamp(corrected, -1.0, 1.0), amount));
        }
    }

    double PhaseAccumulator::phase() const noexcept
    {
        return phase_;
    }

    bool PhaseAccumulator::reset(double cycles) noexcept
    {
        if (!is_finite(cycles))
            return false;

        phase_ = cycles > 0.0 && cycles < 1.0 ? cycles : wrap_normalized_phase(cycles);
        return true;
    }

    bool PhaseAccumulator::advance(double cycles) noexcept
    {
        // This form rejects NaN as well as increments outside the supported range.
        if (!(cycles >= -0.5 && cycles <= 0.5))
            return false;

        const double next = phase_ + cycles;
        if (next >= 0.0 && next < 1.0)
            phase_ = next;
        else
            phase_ = wrap_normalized_phase(next);
        return true;
    }

    Oscillator::Oscillator(Waveform waveform) noexcept : Oscillator(waveform, BandLimiting::naive) {}

    Oscillator::Oscillator(Waveform waveform, BandLimiting band_limiting) noexcept
        : waveform_(waveform), band_limiting_(band_limiting) {}

    bool Oscillator::prepare(core::ProcessingSpec spec) noexcept
    {
        if (!spec.valid() || waveform_ < Waveform::sine || waveform_ > Waveform::pulse
            || (band_limiting_ != BandLimiting::naive && band_limiting_ != BandLimiting::poly_blep))
            return false;

        spec_ = spec;
        reset();
        return true;
    }

    void Oscillator::reset() noexcept
    {
        phase_ = PhaseAccumulator{};
    }

    bool Oscillator::reset_phase(double cycles) noexcept
    {
        return phase_.reset(cycles);
    }

    double Oscillator::phase() const noexcept
    {
        return phase_.phase();
    }

    std::span<const ParameterInfo> Oscillator::parameters() const noexcept
    {
        return oscillator_info;
    }

    core::Sample Oscillator::next(double hertz, double pulse_width, double phase_offset) noexcept
    {
        if (!spec_ || !is_valid_frequency(hertz, FrequencyDomain::signed_nyquist, spec_->sample_rate))
            return 0.0f;
        const double width = is_finite(pulse_width) ? std::clamp(pulse_width, 0.0, 1.0) : 0.5;
        const double increment = hertz / spec_->sample_rate;
        const double phase = is_finite(phase_offset) && phase_offset != 0.0
            ? wrap_normalized_phase(phase_.phase() + std::fmod(phase_offset, 1.0)) : phase_.phase();
        const auto sample = band_limiting_ == BandLimiting::poly_blep
            ? corrected_sample(waveform_, phase, width, std::abs(increment))
            : waveform_sample(waveform_, phase, width);
        static_cast<void>(phase_.advance(increment));
        return sample;
    }

    bool Oscillator::process(core::ProcessingContext context, core::AudioView block,
                             std::span<const SignalView> signals) noexcept
    {
        if (!spec_ || !spec_->accepts(context, block) || signals.size() > parameters().size())
            return false;

        for (const auto& signal : signals)
        {
            if (!signal.covers(context))
                return false;
        }

        const auto frequency = signals.empty() ? SignalView::scalar(oscillator_info[0].default_value) : signals[0];
        const auto width = signals.size() < 2 ? SignalView::scalar(oscillator_info[1].default_value) : signals[1];
        const auto reset_value = signals.size() < 3 ? SignalView::scalar(oscillator_info[2].default_value) : signals[2];

        const auto offset = signals.size() < 4 ? SignalView::scalar(0.0f) : signals[3];

        for (std::size_t frame = 0; frame < context.frames; ++frame)
        {
            const auto position = context.sample_position + frame;
            const double requested_phase = *reset_value.value_at(position);
            if (requested_phase >= 0.0 && requested_phase <= 1.0)
                static_cast<void>(phase_.reset(requested_phase));

            const auto sample = next(*frequency.value_at(position), *width.value_at(position),
                                     *offset.value_at(position));

            for (std::size_t channel = 0; channel < block.channels().count; ++channel)
                *block.sample(channel, frame) = sample;
        }
        return true;
    }
}
