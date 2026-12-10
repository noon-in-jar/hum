#pragma once

#include <algorithm>
#include <cmath>
#include <concepts>
#include <limits>
#include <type_traits>

namespace hum::core
{
    /// Return whether a value is finite. Both signed zeros and subnormals are finite.
    /// @param value Value to check or map.
    /// @return True if the value is finite.
    template<std::floating_point T>
    [[nodiscard]] constexpr bool is_finite(T value) noexcept
    {
        if (!std::is_constant_evaluated())
            return std::isfinite(value);

        // C++20 lacks constexpr classification in <cmath>.
        constexpr T maximum = std::numeric_limits<T>::max();
        return value >= -maximum && value <= maximum;
    }

    namespace detail
    {
        template<std::floating_point T>
        [[nodiscard]] constexpr bool is_positive_finite(T value) noexcept
        {
            return value > T{0} && is_finite(value);
        }

        template<std::floating_point T>
        [[nodiscard]] constexpr bool difference_overflows(T lhs, T rhs) noexcept
        {
            constexpr T limit = std::numeric_limits<T>::max();
            return (rhs < T{0} && lhs > limit + rhs) || (rhs > T{0} && lhs < -limit + rhs);
        }

        template<std::floating_point T>
        [[nodiscard]] T difference_fraction(T lhs, T rhs, int& exponent) noexcept
        {
            if (difference_overflows(lhs, rhs))
            {
                const T fraction = std::frexp(lhs / T{2} - rhs / T{2}, &exponent);
                ++exponent;
                return fraction;
            }
            return std::frexp(lhs - rhs, &exponent);
        }

        // Compose the affine map without representing an extreme normalized value in T.
        template<std::floating_point T>
        [[nodiscard]] T remap_scaled(T value, T input_minimum, T input_maximum,
                                     T output_minimum, T output_maximum) noexcept
        {
            int offset_exponent{};
            int input_exponent{};
            int output_exponent{};
            const T offset = difference_fraction(value, input_minimum, offset_exponent);
            const T input_width = difference_fraction(input_maximum, input_minimum, input_exponent);
            const T output_width = difference_fraction(output_maximum, output_minimum, output_exponent);

            const int product_exponent = offset_exponent - input_exponent + output_exponent;
            if (output_minimum == T{0})
                return std::ldexp((offset / input_width) * output_width, product_exponent);

            int base_exponent{};
            const T base = std::frexp(output_minimum, &base_exponent);
            const int exponent = product_exponent > base_exponent ? product_exponent : base_exponent;
            return std::ldexp(std::fma(offset / input_width, std::ldexp(output_width, product_exponent - exponent),
                                       std::ldexp(base, base_exponent - exponent)), exponent);
        }
    }

    /// Compute (value - minimum) / (maximum - minimum) for finite inputs.
    /// Supports reversed endpoints and extrapolation. Equal endpoints return NaN.
    /// @param value Value to check or map.
    /// @param minimum Endpoint corresponding to normalized zero.
    /// @param maximum Endpoint corresponding to normalized one.
    /// @return Dimensionless normalized coordinate.
    template<std::floating_point T>
    [[nodiscard]] constexpr T normalize_range(T value, T minimum, T maximum) noexcept
    {
        if (!is_finite(value) || !is_finite(minimum) || !is_finite(maximum) || minimum == maximum)
            return std::numeric_limits<T>::quiet_NaN();

        // Halve before subtracting if either difference could overflow.
        const bool scale_offset = detail::difference_overflows(value, minimum);
        const bool scale_width = detail::difference_overflows(maximum, minimum);
        if (scale_offset || scale_width)
        {
            // If halving a tiny width erased it, the quotient necessarily overflows.
            const T width = scale_width ? maximum / T{2} - minimum / T{2}
                                        : (maximum - minimum) / T{2};
            if (width == T{0})
                return (value > minimum) == (maximum > minimum)
                    ? std::numeric_limits<T>::infinity() : -std::numeric_limits<T>::infinity();
            const T offset = scale_offset ? value / T{2} - minimum / T{2}
                                          : (value - minimum) / T{2};
            return offset / width;
        }
        return (value - minimum) / (maximum - minimum);
    }

    /// Compute minimum + normalized * (maximum - minimum) for finite inputs.
    /// Supports reversed or equal endpoints and extrapolation. Non-finite input returns NaN.
    /// @param normalized Dimensionless coordinate.
    /// @param minimum Endpoint corresponding to normalized zero.
    /// @param maximum Endpoint corresponding to normalized one.
    /// @return Mapped value in the range endpoints’ units.
    template<std::floating_point T>
    [[nodiscard]] constexpr T denormalize_range(T normalized, T minimum, T maximum) noexcept
    {
        if (!is_finite(normalized) || !is_finite(minimum) || !is_finite(maximum))
            return std::numeric_limits<T>::quiet_NaN();

        if (minimum == maximum)
            return minimum;
        if (!std::is_constant_evaluated() && (normalized < T{0} || normalized > T{1})
            && ((minimum > T{0} && maximum > T{0}) || (minimum < T{0} && maximum < T{0})))
            return std::fma(normalized, maximum - minimum, minimum);
        return std::lerp(minimum, maximum, normalized);
    }

    /// Normalize against the input endpoints and denormalize against the output endpoints.
    /// Supports reversal and extrapolation. Invalid inputs or equal input endpoints return NaN.
    /// @param value Value to check or map.
    /// @param input_minimum Input endpoint corresponding to normalized zero.
    /// @param input_maximum Input endpoint corresponding to normalized one.
    /// @param output_minimum Output endpoint corresponding to normalized zero.
    /// @param output_maximum Output endpoint corresponding to normalized one.
    /// @return Mapped value in the output endpoints’ units.
    template<std::floating_point T>
    [[nodiscard]] constexpr T remap_range(T value, T input_minimum, T input_maximum,
                                         T output_minimum, T output_maximum) noexcept
    {
        const T normalized = normalize_range(value, input_minimum, input_maximum);
        if (!is_finite(output_minimum) || !is_finite(output_maximum) || normalized != normalized)
            return std::numeric_limits<T>::quiet_NaN();
        if (output_minimum == output_maximum)
            return output_minimum;
        if (!std::is_constant_evaluated() && value != input_minimum
            && (!is_finite(normalized) || std::abs(normalized) < std::numeric_limits<T>::min()))
            return detail::remap_scaled(value, input_minimum, input_maximum, output_minimum, output_maximum);
        return denormalize_range(normalized, output_minimum, output_maximum);
    }
}
