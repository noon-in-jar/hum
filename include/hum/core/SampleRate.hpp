#pragma once

#include <hum/core/Math.hpp>

namespace hum::core
{
    /// Return whether a rate in samples per second is finite and strictly positive.
    /// @param sample_rate Sample rate in samples per second.
    /// @return True if the sample rate is positive and finite.
    template<std::floating_point T>
    [[nodiscard]] constexpr bool is_valid_sample_rate(T sample_rate) noexcept
    {
        return detail::is_positive_finite(sample_rate);
    }
}
