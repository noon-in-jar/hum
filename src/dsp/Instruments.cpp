#include <hum/dsp/Instruments.hpp>

#include <hum/dsp/Constants.hpp>

#include "BiquadStep.hpp"
#include "ProcessingMath.hpp"

#include <algorithm>
#include <cmath>

namespace hum::dsp
{
    bool AdditiveVoice::prepare(double sample_rate, std::span<const core::Sample> amplitudes) noexcept
    {
        if (!core::is_valid_sample_rate(sample_rate) || amplitudes.size() > max_harmonics
            || !std::ranges::all_of(amplitudes, [](auto a) { return std::isfinite(a); }))
            return false;
        std::ranges::copy(amplitudes, amplitudes_.begin());
        count_ = amplitudes.size();
        sample_rate_ = sample_rate;
        reset();
        return true;
    }

    void AdditiveVoice::reset() noexcept
    {
        phase_ = {};
    }

    core::Sample AdditiveVoice::next(double hertz) noexcept
    {
        if (!(hertz > 0.0 && hertz < sample_rate_ * 0.5))
            return 0.0f;

        const double step = hertz / sample_rate_;
        const double angle = two_pi<double> * phase_.phase();
        double value = 0.0;
        for (std::size_t i = 0; i < count_; ++i)
        {
            const auto harmonic = static_cast<double>(i + 1);
            if (harmonic * step >= 0.5)
                break;
            value += amplitudes_[i] * std::sin(harmonic * angle);
        }
        static_cast<void>(phase_.advance(step));
        return detail::clean_sample(value);
    }

    bool FmVoice::prepare(double sample_rate, std::span<const FmOperator> operators) noexcept
    {
        if (!core::is_valid_sample_rate(sample_rate) || operators.size() > max_operators
            || !std::ranges::all_of(operators, [](const auto& op) {
                return std::isfinite(op.ratio) && op.ratio > 0.0 && std::abs(op.index) <= 32.0;
            }))
            return false;
        std::ranges::copy(operators, operators_.begin());
        count_ = operators.size();
        sample_rate_ = sample_rate;
        reset();
        return true;
    }

    void FmVoice::reset() noexcept
    {
        carrier_ = {};
        phases_.fill(PhaseAccumulator{});
    }

    core::Sample FmVoice::next(double hertz) noexcept
    {
        if (!(hertz > 0.0 && hertz < sample_rate_ * 0.5))
            return 0.0f;

        const double step = hertz / sample_rate_;
        double angle = two_pi<double> * carrier_.phase();
        for (std::size_t i = 0; i < count_; ++i)
        {
            const auto& op = operators_[i];
            const double advance = step * op.ratio;
            if (advance < 0.5)
            {
                angle += op.index * std::sin(two_pi<double> * phases_[i].phase());
                static_cast<void>(phases_[i].advance(advance));
            }
        }
        static_cast<void>(carrier_.advance(step));
        return static_cast<core::Sample>(std::sin(angle));
    }

    bool SubtractiveVoice::prepare(double sample_rate, Waveform waveform, BiquadDesign filter,
                                   EnvelopeSettings envelope) noexcept
    {
        const auto coefficients = design_biquad(sample_rate, filter);
        Oscillator source(waveform, BandLimiting::poly_blep);
        Envelope amplitude(envelope);
        if (!coefficients || !source.prepare({sample_rate, 1, {}}) || !amplitude.prepare({sample_rate, 1, {}}))
            return false;
        oscillator_ = source;
        envelope_ = amplitude;
        filter_ = *coefficients;
        reset();
        return true;
    }

    void SubtractiveVoice::reset() noexcept
    {
        oscillator_.reset();
        envelope_.reset();
        first_ = second_ = 0.0;
    }

    core::Sample SubtractiveVoice::next(double hertz, bool gate, double pulse_width) noexcept
    {
        const double value = detail::biquad_step(filter_, oscillator_.next(hertz, pulse_width), first_, second_);
        return detail::clean_sample(value * envelope_.next(gate));
    }

    bool NoiseVoice::prepare(double sample_rate, std::span<const NoiseLayer> layers,
                             EnvelopeSettings envelope) noexcept
    {
        Envelope amplitude(envelope);
        if (layers.empty() || layers.size() > max_layers || !amplitude.prepare({sample_rate, 1, {}}))
            return false;
        std::array<Layer, max_layers> prepared{};
        for (std::size_t i = 0; i < layers.size(); ++i)
        {
            const auto& layer = layers[i];
            const auto filter = design_biquad(sample_rate, layer.filter);
            if (!filter || !std::isfinite(layer.gain))
                return false;
            prepared[i] = Layer{*filter, layer.gain, layer.seed};
        }
        layers_ = prepared;
        count_ = layers.size();
        envelope_ = amplitude;
        reset();
        return true;
    }

    void NoiseVoice::reset() noexcept
    {
        envelope_.reset();
        for (auto& layer : std::span(layers_).first(count_))
        {
            layer.random.reseed(layer.seed);
            layer.first = layer.second = 0.0;
        }
    }

    core::Sample NoiseVoice::next(bool gate) noexcept
    {
        double value = 0.0;
        for (auto& layer : std::span(layers_).first(count_))
        {
            value += layer.gain * detail::biquad_step(layer.filter, layer.random.next_signed_float(),
                                                      layer.first, layer.second);
        }
        return detail::clean_sample(value * envelope_.next(gate));
    }
}
