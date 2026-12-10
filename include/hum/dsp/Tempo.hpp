#pragma once

#include <hum/core/Time.hpp>

#include <concepts>
#include <limits>
#include <optional>
#include <type_traits>

namespace hum::dsp
{
    /// Core constant giving the number of seconds in one minute.
    using core::seconds_per_minute;

    /// Convert a positive finite constant tempo to beat frequency as BPM / 60.
    /// @param bpm Tempo in beats per minute.
    /// @return Beat frequency in hertz, or NaN for invalid input.
    template<std::floating_point T>
    [[nodiscard]] constexpr T bpm_to_hz(T bpm) noexcept
    {
        return core::detail::is_positive_finite(bpm) ? bpm / T{seconds_per_minute}
                                               : std::numeric_limits<T>::quiet_NaN();
    }

    /// Convert positive finite beat frequency to tempo as 60 * frequency.
    /// @param frequency Beat frequency in hertz.
    /// @return Tempo in beats per minute, or NaN for invalid input.
    template<std::floating_point T>
    [[nodiscard]] constexpr T hz_to_bpm(T frequency) noexcept
    {
        return core::detail::is_positive_finite(frequency) ? frequency * T{seconds_per_minute}
                                                     : std::numeric_limits<T>::quiet_NaN();
    }

    /// Compute the duration of a beat at positive finite constant tempo as 60 / BPM.
    /// @param bpm Tempo in beats per minute.
    /// @return Beat duration in seconds, or NaN for invalid input.
    template<std::floating_point T>
    [[nodiscard]] constexpr T bpm_to_beat_duration(T bpm) noexcept
    {
        return core::detail::is_positive_finite(bpm) ? T{seconds_per_minute} / bpm
                                               : std::numeric_limits<T>::quiet_NaN();
    }

    /// Compute tempo from a positive finite beat duration as 60 / seconds.
    /// @param seconds Duration in seconds per beat.
    /// @return Tempo in beats per minute, or NaN for invalid input.
    template<std::floating_point T>
    [[nodiscard]] constexpr T beat_duration_to_bpm(T seconds) noexcept
    {
        return core::detail::is_positive_finite(seconds) ? T{seconds_per_minute} / seconds
                                                   : std::numeric_limits<T>::quiet_NaN();
    }

    /// Convert a signed finite beat offset at constant tempo as 60 * beats / BPM.
    /// @param beats Offset in beats.
    /// @param bpm Positive finite tempo in beats per minute.
    /// @return Offset in seconds, or NaN for invalid input.
    template<std::floating_point T>
    [[nodiscard]] constexpr T beats_to_seconds(T beats, T bpm) noexcept
    {
        if (!core::is_finite(beats) || !core::detail::is_positive_finite(bpm))
            return std::numeric_limits<T>::quiet_NaN();
        return core::detail::scale(beats, T{seconds_per_minute}, bpm);
    }

    /// Convert a signed finite second offset at constant tempo as seconds * BPM / 60.
    /// @param seconds Offset in seconds.
    /// @param bpm Positive finite tempo in beats per minute.
    /// @return Offset in beats, or NaN for invalid input.
    template<std::floating_point T>
    [[nodiscard]] constexpr T seconds_to_beats(T seconds, T bpm) noexcept
    {
        if (!core::is_finite(seconds) || !core::detail::is_positive_finite(bpm))
            return std::numeric_limits<T>::quiet_NaN();
        return core::detail::scale(seconds, bpm, T{seconds_per_minute});
    }

    /// Convert non-negative finite beats at constant tempo to whole samples as 60 * beats * sample_rate / BPM.
    /// @param beats Duration in beats.
    /// @param bpm Positive finite tempo in beats per minute.
    /// @param sample_rate Positive finite sample rate in samples per second.
    /// @param rounding Core quantization, nearest with ties up by default.
    /// @return Whole sample count, or an empty result for invalid input or overflow.
    template<std::floating_point T>
    [[nodiscard]] constexpr std::optional<core::SampleCount> beats_to_samples(
        T beats, T bpm, T sample_rate, core::SampleRounding rounding = core::SampleRounding::nearest) noexcept
    {
        using W = std::common_type_t<T, double>;
        if (!core::detail::is_positive_finite(bpm))
            return std::nullopt;
        return core::detail::duration_to_sample_count(W{beats}, W{sample_rate}, W{seconds_per_minute}, W{bpm},
                                                       rounding);
    }

    /// Convert non-negative finite beats at constant tempo to fractional samples as 60 * beats * sample_rate / BPM.
    /// @param beats Duration in beats.
    /// @param bpm Positive finite tempo in beats per minute.
    /// @param sample_rate Positive finite sample rate in samples per second.
    /// @return Floating-point sample count, or NaN for invalid input.
    template<std::floating_point T>
    [[nodiscard]] constexpr T beats_to_samples(T beats, T bpm, T sample_rate, core::FractionalSamples) noexcept
    {
        if (!core::detail::is_positive_finite(bpm))
            return std::numeric_limits<T>::quiet_NaN();
        return core::detail::duration_to_samples(beats, sample_rate, T{seconds_per_minute}, bpm);
    }

    /// Convert a non-negative finite sample count at constant tempo as samples * BPM / (60 * sample_rate).
    /// @param samples Whole or fractional count in samples.
    /// @param bpm Positive finite tempo in beats per minute.
    /// @param sample_rate Positive finite sample rate in samples per second.
    /// @return Duration in beats, or NaN for invalid input.
    template<core::detail::SampleValue Samples, std::floating_point T>
    [[nodiscard]] constexpr auto samples_to_beats(Samples samples, T bpm, T sample_rate) noexcept
    {
        using R = std::common_type_t<Samples, T>;
        if (!core::detail::is_positive_finite(bpm))
            return std::numeric_limits<R>::quiet_NaN();
        return core::detail::samples_to_duration(static_cast<R>(samples), static_cast<R>(sample_rate),
                                                 static_cast<R>(bpm), R{seconds_per_minute});
    }
}
