#include <hum/dsp/StateVariableFilter.hpp>

#include "ProcessingMath.hpp"

#include <hum/dsp/Constants.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace hum::dsp
{
    namespace
    {
        constexpr ParameterInfo filter_info[] = {
            {"cutoff", "Hz", 0, std::numeric_limits<float>::max(), 1000},
            {"q", "ratio", 0.1f, 32, 0.70710678f}
        };

        double parameter_at(SignalView signal, core::SampleCount frame, ParameterInfo info) noexcept
        {
            const float value = *signal.value_at(frame);
            return std::isfinite(value) ? std::clamp(value, info.minimum, info.maximum) : info.default_value;
        }
    }

    StateVariableFilter::StateVariableFilter(StateVariableOutput output) : output_(output)
    {
        switch (output)
        {
        case StateVariableOutput::low_pass:
        case StateVariableOutput::high_pass:
        case StateVariableOutput::band_pass:
        case StateVariableOutput::notch:
            return;
        }
        throw std::invalid_argument("Invalid state-variable filter output");
    }

    bool StateVariableFilter::prepare(core::ProcessingSpec spec)
    {
        if (!spec.valid() || spec.channels.count > states_.max_size())
            return false;
        states_.assign(spec.channels.count, {});
        spec_ = spec;
        return true;
    }

    void StateVariableFilter::reset() noexcept
    {
        std::ranges::fill(states_, State{});
    }

    std::span<const ParameterInfo> StateVariableFilter::parameters() const noexcept
    {
        return filter_info;
    }

    bool StateVariableFilter::process(core::ProcessingContext context, core::AudioView block,
                                      std::span<const SignalView> signals) noexcept
    {
        if (!spec_ || !spec_->accepts(context, block) || signals.size() > 2
            || !std::ranges::all_of(signals, [context](SignalView signal) { return signal.covers(context); }))
            return false;

        const auto cutoff = signals.empty() ? SignalView::scalar(filter_info[0].default_value) : signals[0];
        const auto q = signals.size() < 2 ? SignalView::scalar(filter_info[1].default_value) : signals[1];
        for (std::size_t frame = 0; frame < context.frames; ++frame)
        {
            const auto position = context.sample_position + frame;
            const double frequency = parameter_at(cutoff, position, filter_info[0]);
            const double g = std::tan(pi<double> * detail::cutoff_ratio(frequency, context.sample_rate));
            const double damping = 1 / parameter_at(q, position, filter_info[1]);
            const double scale = 1 / (1 + g * (g + damping));

            for (std::size_t channel = 0; channel < block.channels().count; ++channel)
            {
                auto& sample = *block.sample(channel, frame);
                auto& state = states_[channel];
                const double input = detail::clean_sample(sample);
                const double residual = input - state.low;
                const double band = scale * state.band + (g * scale) * residual;
                const double low = state.low + g * band;
                const double high = input - damping * band - low;

                state.band = 2 * band - state.band;
                state.low = 2 * low - state.low;

                double output = 0;
                switch (output_)
                {
                case StateVariableOutput::low_pass: output = low; break;
                case StateVariableOutput::high_pass: output = high; break;
                case StateVariableOutput::band_pass: output = band; break;
                case StateVariableOutput::notch: output = high + low; break;
                }
                sample = detail::clean_sample(output);
            }
        }
        return true;
    }
}
