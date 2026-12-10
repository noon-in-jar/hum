#pragma once

#include <hum/core/Math.hpp>

#include <cmath>
#include <concepts>
#include <limits>

namespace hum::dsp
{
    /// Interpolate between two finite samples. Finite positions clamp to [0, 1].
    /// Any non-finite argument returns quiet NaN.
    /// @param start Sample at position zero.
    /// @param end Sample at position one.
    /// @param position Normalized position between the start and end samples.
    /// @return Interpolated sample, or quiet NaN for a non-finite argument.
    template<std::floating_point T>
    [[nodiscard]] constexpr T interpolate_linear(T start, T end, T position) noexcept
    {
        if (!core::is_finite(start) || !core::is_finite(end) || !core::is_finite(position))
            return std::numeric_limits<T>::quiet_NaN();

        if (position <= T{0})
            return start;
        if (position >= T{1})
            return end;

        return std::lerp(start, end, position);
    }

    /// Interpolate between two samples with explicit endpoint slopes per unit position.
    /// Finite positions clamp to [0, 1]. Any non-finite argument returns quiet NaN.
    /// @param start Sample at position zero.
    /// @param end Sample at position one.
    /// @param start_slope Derivative at position zero.
    /// @param end_slope Derivative at position one.
    /// @param position Normalized position between the start and end samples.
    /// @return Interpolated sample, or quiet NaN for a non-finite argument.
    template<std::floating_point T>
    [[nodiscard]] constexpr T interpolate_hermite(T start, T end, T start_slope, T end_slope,
                                                  T position) noexcept
    {
        if (!core::is_finite(start) || !core::is_finite(end) || !core::is_finite(start_slope)
            || !core::is_finite(end_slope) || !core::is_finite(position))
            return std::numeric_limits<T>::quiet_NaN();

        if (position <= T{0})
            return start;
        if (position >= T{1})
            return end;

        const T remaining = T{1} - position;
        const T blend = position * position * (T{1} + T{2} * remaining);
        return std::lerp(start, end, blend)
             + (position * remaining * remaining) * start_slope
             - (position * position * remaining) * end_slope;
    }

    /// Catmull–Rom interpolation between the middle two of four uniformly spaced samples.
    /// Finite positions clamp to [0, 1]. Any non-finite argument returns quiet NaN.
    /// @param previous Sample one step before the start.
    /// @param start Sample at position zero.
    /// @param end Sample at position one.
    /// @param next Sample one step after the end.
    /// @param position Normalized position between the start and end samples.
    /// @return Interpolated sample, or quiet NaN for a non-finite argument.
    template<std::floating_point T>
    [[nodiscard]] constexpr T interpolate_cubic(T previous, T start, T end, T next,
                                                T position) noexcept
    {
        if (!core::is_finite(previous) || !core::is_finite(next))
            return std::numeric_limits<T>::quiet_NaN();

        // Halve before subtracting so opposite-sign samples cannot overflow the slopes.
        return interpolate_hermite(start, end, end / T{2} - previous / T{2},
                                   next / T{2} - start / T{2}, position);
    }
}
