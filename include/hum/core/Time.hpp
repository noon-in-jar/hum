#pragma once

#include <hum/core/SampleRate.hpp>

#include <cmath>
#include <concepts>
#include <cstdint>
#include <limits>
#include <optional>
#include <type_traits>

namespace hum::core
{
    /// Seconds in a minute.
    inline constexpr int seconds_per_minute = 60;

    /// Whole sample count for a non-negative duration.
    using SampleCount = std::uint64_t;

    /// Selects the quantization of a non-negative fractional sample count.
    enum class SampleRounding
    {
        /// Round toward negative infinity.
        floor,
        /// Round toward positive infinity.
        ceiling,
        /// Round to the closest count, with halfway values rounded up.
        nearest,
        /// Discard the fractional part.
        toward_zero
    };

    /// Pass as the third argument to request a floating-point sample count.
    struct FractionalSamples {};

    namespace detail
    {
        inline constexpr int milliseconds_per_second = 1000;
        inline constexpr int microseconds_per_second = 1000000;

        template<typename T>
        concept SampleValue = std::floating_point<T> || (std::integral<T> && !std::same_as<T, bool>);

        template<std::floating_point T>
        [[nodiscard]] constexpr bool is_valid_duration(T value) noexcept
        {
            return value >= T{0} && is_finite(value);
        }

        // All scalars are finite and scale factors are strictly positive. Keep
        // significands bounded before combining factors with widely different exponents.
        template<std::floating_point T>
        [[nodiscard]] constexpr T scale(T value, T numerator, T denominator,
                                        T extra_numerator = T{1}, T extra_denominator = T{1}) noexcept
        {
            if (value == T{0})
                return value;
            if (std::is_constant_evaluated())
                return (value * numerator * extra_numerator) / (denominator * extra_denominator);

            int value_exponent{};
            int numerator_exponent{};
            int denominator_exponent{};
            int extra_numerator_exponent{};
            int extra_denominator_exponent{};
            const T value_fraction = std::frexp(value, &value_exponent);
            const T numerator_fraction = std::frexp(numerator, &numerator_exponent);
            const T denominator_fraction = std::frexp(denominator, &denominator_exponent);
            const T extra_numerator_fraction = std::frexp(extra_numerator, &extra_numerator_exponent);
            const T extra_denominator_fraction = std::frexp(extra_denominator, &extra_denominator_exponent);
            return std::ldexp((value_fraction * numerator_fraction * extra_numerator_fraction)
                                  / (denominator_fraction * extra_denominator_fraction),
                              value_exponent + numerator_exponent + extra_numerator_exponent
                                  - denominator_exponent - extra_denominator_exponent);
        }

        template<std::floating_point T>
        [[nodiscard]] constexpr std::optional<SampleCount> rounded_count(T count, SampleRounding rounding) noexcept
        {
            // The first excluded integer is exactly representable even when UINT64_MAX is not.
            constexpr T limit = static_cast<T>(std::uint64_t{1} << 63) * T{2};
            if (!(count >= T{0} && count < limit))
                return std::nullopt;

            const auto whole = static_cast<SampleCount>(count);
            const T fraction = count - static_cast<T>(whole);
            bool increment{};
            switch (rounding)
            {
            case SampleRounding::floor:
            case SampleRounding::toward_zero:
                break;
            case SampleRounding::ceiling:
                increment = fraction > T{0};
                break;
            case SampleRounding::nearest:
                increment = fraction >= T{0.5};
                break;
            default:
                return std::nullopt;
            }
            if (increment && whole == std::numeric_limits<SampleCount>::max())
                return std::nullopt;
            return whole + static_cast<SampleCount>(increment);
        }

        template<std::floating_point T>
        [[nodiscard]] constexpr T duration_to_samples(T duration, T sample_rate,
                                                       T numerator, T denominator) noexcept
        {
            if (!is_valid_duration(duration) || !is_valid_sample_rate(sample_rate))
                return std::numeric_limits<T>::quiet_NaN();

            return numerator == T{1} && denominator == T{1}
                ? duration * sample_rate : scale(duration, sample_rate, denominator, numerator);
        }

        template<std::floating_point T>
        [[nodiscard]] constexpr std::optional<SampleCount> duration_to_sample_count(
            T duration, T sample_rate, T numerator, T denominator, SampleRounding rounding) noexcept
        {
            const T count = duration_to_samples(duration, sample_rate, numerator, denominator);
            if (count == T{0} && duration > T{0} && rounding == SampleRounding::ceiling)
                return SampleCount{1};
            return rounded_count(count, rounding);
        }

        template<std::floating_point T>
        [[nodiscard]] constexpr T samples_to_duration(T samples, T sample_rate,
                                                       T numerator, T denominator) noexcept
        {
            if (!is_valid_duration(samples) || !is_valid_sample_rate(sample_rate))
                return std::numeric_limits<T>::quiet_NaN();

            return numerator == T{1} && denominator == T{1}
                ? samples / sample_rate : scale(samples, numerator, sample_rate, T{1}, denominator);
        }
    }

    /// Convert a non-negative finite duration to whole samples as seconds * sample_rate.
    /// @param seconds Duration in seconds.
    /// @param sample_rate Positive finite sample rate in samples per second.
    /// @param rounding Quantization, nearest with ties up by default.
    /// @return Whole sample count, or an empty result for invalid input or overflow.
    template<std::floating_point T>
    [[nodiscard]] constexpr std::optional<SampleCount> seconds_to_samples(
        T seconds, T sample_rate, SampleRounding rounding = SampleRounding::nearest) noexcept
    {
        using W = std::common_type_t<T, double>;
        return detail::duration_to_sample_count(W{seconds}, W{sample_rate}, W{1}, W{1}, rounding);
    }

    /// Convert a non-negative finite duration to fractional samples as seconds * sample_rate.
    /// @param seconds Duration in seconds.
    /// @param sample_rate Positive finite sample rate in samples per second.
    /// @return Floating-point sample count, or NaN for invalid input.
    template<std::floating_point T>
    [[nodiscard]] constexpr T seconds_to_samples(T seconds, T sample_rate, FractionalSamples) noexcept
    {
        return detail::duration_to_samples(seconds, sample_rate, T{1}, T{1});
    }

    /// Convert a non-negative finite whole or fractional count to seconds as samples / sample_rate.
    /// @param samples Count in samples.
    /// @param sample_rate Positive finite sample rate in samples per second.
    /// @return Duration in seconds, or NaN for invalid input.
    template<detail::SampleValue Samples, std::floating_point T>
    [[nodiscard]] constexpr auto samples_to_seconds(Samples samples, T sample_rate) noexcept
    {
        using R = std::common_type_t<Samples, T>;
        return detail::samples_to_duration(static_cast<R>(samples), static_cast<R>(sample_rate), R{1}, R{1});
    }

    /// Convert a non-negative finite duration to whole samples as milliseconds * sample_rate / 1000.
    /// @param milliseconds Duration in milliseconds.
    /// @param sample_rate Positive finite sample rate in samples per second.
    /// @param rounding Quantization, nearest with ties up by default.
    /// @return Whole sample count, or an empty result for invalid input or overflow.
    template<std::floating_point T>
    [[nodiscard]] constexpr std::optional<SampleCount> milliseconds_to_samples(
        T milliseconds, T sample_rate, SampleRounding rounding = SampleRounding::nearest) noexcept
    {
        using W = std::common_type_t<T, double>;
        return detail::duration_to_sample_count(W{milliseconds}, W{sample_rate}, W{1},
                                                W{detail::milliseconds_per_second}, rounding);
    }

    /// Convert a non-negative finite duration to fractional samples as milliseconds * sample_rate / 1000.
    /// @param milliseconds Duration in milliseconds.
    /// @param sample_rate Positive finite sample rate in samples per second.
    /// @return Floating-point sample count, or NaN for invalid input.
    template<std::floating_point T>
    [[nodiscard]] constexpr T milliseconds_to_samples(
        T milliseconds, T sample_rate, FractionalSamples) noexcept
    {
        return detail::duration_to_samples(milliseconds, sample_rate, T{1}, T{detail::milliseconds_per_second});
    }

    /// Convert a non-negative finite count to milliseconds as 1000 * samples / sample_rate.
    /// @param samples Whole or fractional count in samples.
    /// @param sample_rate Positive finite sample rate in samples per second.
    /// @return Duration in milliseconds, or NaN for invalid input.
    template<detail::SampleValue Samples, std::floating_point T>
    [[nodiscard]] constexpr auto samples_to_milliseconds(Samples samples, T sample_rate) noexcept
    {
        using R = std::common_type_t<Samples, T>;
        return detail::samples_to_duration(static_cast<R>(samples), static_cast<R>(sample_rate),
                                           R{detail::milliseconds_per_second}, R{1});
    }

    /// Divide a finite, signed millisecond interval by 1000.
    /// @param milliseconds Interval in milliseconds.
    /// @return Interval in seconds, or NaN for non-finite input.
    template<std::floating_point T>
    [[nodiscard]] constexpr T milliseconds_to_seconds(T milliseconds) noexcept
    {
        return is_finite(milliseconds) ? milliseconds / T{detail::milliseconds_per_second}
                                       : std::numeric_limits<T>::quiet_NaN();
    }

    /// Multiply a finite, signed second interval by 1000.
    /// @param seconds Interval in seconds.
    /// @return Interval in milliseconds, or NaN for non-finite input.
    template<std::floating_point T>
    [[nodiscard]] constexpr T seconds_to_milliseconds(T seconds) noexcept
    {
        return is_finite(seconds) ? seconds * T{detail::milliseconds_per_second}
                                  : std::numeric_limits<T>::quiet_NaN();
    }

    /// Divide a finite, signed microsecond interval by 1000000.
    /// @param microseconds Interval in microseconds.
    /// @return Interval in seconds, or NaN for non-finite input.
    template<std::floating_point T>
    [[nodiscard]] constexpr T microseconds_to_seconds(T microseconds) noexcept
    {
        return is_finite(microseconds) ? microseconds / T{detail::microseconds_per_second}
                                       : std::numeric_limits<T>::quiet_NaN();
    }

    /// Multiply a finite, signed second interval by 1000000.
    /// @param seconds Interval in seconds.
    /// @return Interval in microseconds, or NaN for non-finite input.
    template<std::floating_point T>
    [[nodiscard]] constexpr T seconds_to_microseconds(T seconds) noexcept
    {
        return is_finite(seconds) ? seconds * T{detail::microseconds_per_second}
                                  : std::numeric_limits<T>::quiet_NaN();
    }
}
