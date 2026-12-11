#pragma once

#include <hum/dsp/Processor.hpp>

#include "ProcessingMath.hpp"

#include <cmath>

namespace hum::dsp::effects_detail
{
    using detail::clean_sample;

    inline bool in_range(double value, double minimum, double maximum) noexcept
    {
        return value >= minimum && value <= maximum;
    }

    inline bool mono_or_stereo(core::ProcessingSpec spec) noexcept
    {
        return spec.valid() && (spec.channels.layout == core::ChannelLayout::mono
            || spec.channels.layout == core::ChannelLayout::stereo);
    }

    inline bool accepts(const std::optional<core::ProcessingSpec>& spec, core::ProcessingContext context,
                        core::AudioView block, std::span<const SignalView> signals) noexcept
    {
        return signals.empty() && spec && spec->accepts(context, block);
    }

    inline double wrap_phase(double phase) noexcept
    {
        return phase - std::floor(phase);
    }
}
