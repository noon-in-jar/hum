#include <hum/dsp/Gain.hpp>

#include <hum/core/Math.hpp>

#include <algorithm>
#include <limits>

namespace hum::dsp
{
    namespace
    {
        constexpr ParameterInfo gain_info[] = {{"gain", "linear", 0.0f, 4.0f, 1.0f}};

        [[nodiscard]] core::Sample clean_sample(double value) noexcept
        {
            constexpr double normal_min = std::numeric_limits<core::Sample>::min();
            constexpr double finite_max = std::numeric_limits<core::Sample>::max();

            if (!core::is_finite(value) || (value > -normal_min && value < normal_min))
                return 0.0f;
            return static_cast<core::Sample>(std::clamp(value, -finite_max, finite_max));
        }
    }

    bool Gain::prepare(core::ProcessingSpec spec) noexcept
    {
        if (!spec.valid())
            return false;
        spec_ = spec;
        reset();
        return true;
    }

    void Gain::reset() noexcept
    {
    }

    std::span<const ParameterInfo> Gain::parameters() const noexcept
    {
        return gain_info;
    }

    bool Gain::process(core::ProcessingContext context, core::AudioView block,
                       std::span<const SignalView> signals) noexcept
    {
        if (!spec_ || !spec_->accepts(context, block) || signals.size() > 1)
            return false;

        const auto& info = gain_info[0];
        const auto signal = signals.empty() ? SignalView::scalar(info.default_value) : signals.front();
        if (!signal.covers(context))
            return false;

        for (std::size_t frame = 0; frame < context.frames; ++frame)
        {
            const auto gain = std::clamp(clean_sample(*signal.value_at(context.sample_position + frame)),
                                         info.minimum, info.maximum);
            for (std::size_t channel = 0; channel < block.channels().count; ++channel)
            {
                auto& sample = *block.sample(channel, frame);
                sample = clean_sample(static_cast<double>(clean_sample(sample)) * gain);
            }
        }
        return true;
    }
}
