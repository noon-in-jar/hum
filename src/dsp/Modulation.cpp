#include <hum/dsp/Modulation.hpp>

#include <algorithm>
#include <limits>

namespace hum::dsp
{
    namespace
    {
        constexpr auto sample_max = std::numeric_limits<core::Sample>::max();
        constexpr ParameterInfo modulation_info[] = {{"modulator", "linear", -sample_max, sample_max, 0.0f}};

        [[nodiscard]] double finite_or_zero(core::Sample value) noexcept
        {
            return core::is_finite(value) ? value : 0.0;
        }
    }

    AmplitudeModulation::AmplitudeModulation(AmplitudeModulationMode mode, core::Sample depth) noexcept
        : mode_(mode), depth_(depth) {}

    bool AmplitudeModulation::prepare(core::ProcessingSpec spec) noexcept
    {
        if (!spec.valid() || (mode_ != AmplitudeModulationMode::amplitude && mode_ != AmplitudeModulationMode::ring)
            || !core::is_finite(depth_) || depth_ < 0.0f)
            return false;

        spec_ = spec;
        return true;
    }

    void AmplitudeModulation::reset() noexcept {}

    std::span<const ParameterInfo> AmplitudeModulation::parameters() const noexcept
    {
        return modulation_info;
    }

    bool AmplitudeModulation::process(core::ProcessingContext context, core::AudioView block,
                                      std::span<const SignalView> signals) noexcept
    {
        if (!spec_ || !spec_->accepts(context, block) || signals.size() > 1)
            return false;

        const auto modulator = signals.empty() ? SignalView::scalar(0.0f) : signals.front();
        if (!modulator.covers(context))
            return false;

        const double bias = mode_ == AmplitudeModulationMode::amplitude ? 1.0 : 0.0;
        for (std::size_t frame = 0; frame < context.frames; ++frame)
        {
            const double gain = bias + depth_ * finite_or_zero(*modulator.value_at(context.sample_position + frame));
            for (std::size_t channel = 0; channel < block.channels().count; ++channel)
            {
                auto& sample = *block.sample(channel, frame);
                const double value = finite_or_zero(sample) * gain;
                sample = static_cast<core::Sample>(std::clamp<double>(value, -sample_max, sample_max));
            }
        }
        return true;
    }

    bool ModulationMatrix::configure(std::span<const ModulationRoute> routes) noexcept
    {
        if (routes.size() > max_routes)
            return false;

        for (const auto& route : routes)
        {
            if (route.source >= max_sources || route.destination >= max_destinations || !core::is_finite(route.depth))
                return false;
        }
        std::copy(routes.begin(), routes.end(), routes_.begin());
        route_count_ = routes.size();
        return true;
    }

    bool ModulationMatrix::render(std::size_t destination, core::ProcessingContext context, SignalView base,
                                  std::span<const SignalView> sources, core::Sample minimum,
                                  core::Sample maximum, std::span<core::Sample> output) const noexcept
    {
        if (destination >= max_destinations || output.size() != context.frames || !base.covers(context)
            || !core::is_finite(minimum) || !core::is_finite(maximum) || minimum > maximum)
            return false;

        std::array<const ModulationRoute*, max_routes> active{};
        std::size_t count = 0;
        for (const auto& route : std::span(routes_).first(route_count_))
        {
            if (route.destination != destination)
                continue;
            if (route.source >= sources.size() || !sources[route.source].covers(context))
                return false;
            active[count++] = &route;
        }

        for (std::size_t frame = 0; frame < output.size(); ++frame)
        {
            const auto position = context.sample_position + frame;
            double value = finite_or_zero(*base.value_at(position));
            for (const auto* route : std::span(active).first(count))
                value += route->depth * finite_or_zero(*sources[route->source].value_at(position));
            output[frame] = static_cast<core::Sample>(std::clamp<double>(value, minimum, maximum));
        }
        return true;
    }

    std::optional<SignalView> convert_signal_rate(SignalView input, core::SampleCount first_frame,
                                                 core::SampleCount period, std::span<core::Sample> output) noexcept
    {
        const auto remaining = std::numeric_limits<core::SampleCount>::max() - first_frame;
        if (period == 0 || output.size() > remaining / period)
            return std::nullopt;

        // SignalView coverage is contiguous, so checking the outer ticks covers all sampled ticks.
        if (!output.empty() && (!input.value_at(first_frame)
            || !input.value_at(first_frame + (output.size() - 1) * period)))
            return std::nullopt;

        for (std::size_t i = 0; i < output.size(); ++i)
            output[i] = *input.value_at(first_frame + i * period);

        if (period == 1)
            return SignalView::audio(output, first_frame);
        return SignalView::control(output, first_frame, period);
    }
}
