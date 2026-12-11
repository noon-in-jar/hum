#pragma once

#include <hum/core/AudioBuffer.hpp>
#include <hum/core/Math.hpp>

#include <algorithm>
#include <limits>

namespace hum::dsp::detail
{
    inline constexpr double min_cutoff_ratio = 0.00001;
    inline constexpr double max_cutoff_ratio = 0.499;

    [[nodiscard]] inline double cutoff_ratio(double cutoff, double sample_rate) noexcept
    {
        return std::clamp(cutoff / sample_rate, min_cutoff_ratio, max_cutoff_ratio);
    }

    [[nodiscard]] inline core::Sample clean_sample(double value) noexcept
    {
        constexpr double normal_min = std::numeric_limits<core::Sample>::min();
        constexpr double finite_max = std::numeric_limits<core::Sample>::max();

        if (!core::is_finite(value) || (value > -normal_min && value < normal_min))
            return 0.0f;
        return static_cast<core::Sample>(std::clamp(value, -finite_max, finite_max));
    }
}
