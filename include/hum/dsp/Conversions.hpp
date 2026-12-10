#pragma once

#include <hum/dsp/Math.hpp>

#include <cmath>
#include <limits>

namespace hum::dsp
{
    /// Convert finite signed hertz to radians per second by multiplying by two_pi.
    /// Non-finite input returns NaN.
    /// @param frequency Frequency in hertz.
    /// @return Angular frequency in radians per second.
    template<std::floating_point T>
    [[nodiscard]] constexpr T hz_to_radians_per_second(T frequency) noexcept
    {
        return is_valid_frequency(frequency) ? frequency * two_pi<T>
                                             : std::numeric_limits<T>::quiet_NaN();
    }

    /// Convert finite signed radians per second to hertz by dividing by two_pi.
    /// Non-finite input returns NaN.
    /// @param radians_per_second Angular frequency in radians per second.
    /// @return Frequency in hertz.
    template<std::floating_point T>
    [[nodiscard]] constexpr T radians_per_second_to_hz(T radians_per_second) noexcept
    {
        return is_finite(radians_per_second) ? radians_per_second / two_pi<T>
                                            : std::numeric_limits<T>::quiet_NaN();
    }

    /// Convert finite signed hertz to radians per sample as two_pi * frequency / sample_rate.
    /// A non-positive or non-finite sample rate, or non-finite frequency, returns NaN.
    /// @param frequency Frequency in hertz.
    /// @param sample_rate Sample rate in samples per second.
    /// @return Angular frequency in radians per sample.
    template<std::floating_point T>
    [[nodiscard]] T hz_to_radians_per_sample(T frequency, T sample_rate) noexcept
    {
        if (!is_valid_frequency(frequency) || !is_valid_sample_rate(sample_rate))
            return std::numeric_limits<T>::quiet_NaN();

        // Combine significands first so only the final result can overflow or underflow.
        int frequency_exponent{};
        int rate_exponent{};
        const T frequency_fraction = std::frexp(frequency, &frequency_exponent);
        const T rate_fraction = std::frexp(sample_rate, &rate_exponent);
        return std::ldexp(frequency_fraction * (two_pi<T> / rate_fraction), frequency_exponent - rate_exponent);
    }

    /// Convert finite signed radians per sample to hertz as radians * sample_rate / two_pi.
    /// A non-positive or non-finite sample rate, or non-finite angle, returns NaN.
    /// @param radians_per_sample Angular frequency in radians per sample.
    /// @param sample_rate Sample rate in samples per second.
    /// @return Frequency in hertz.
    template<std::floating_point T>
    [[nodiscard]] T radians_per_sample_to_hz(T radians_per_sample, T sample_rate) noexcept
    {
        if (!is_finite(radians_per_sample) || !is_valid_sample_rate(sample_rate))
            return std::numeric_limits<T>::quiet_NaN();

        int rate_exponent{};
        const T rate_fraction = std::frexp(sample_rate, &rate_exponent);
        int angle_exponent{};
        const T angle_fraction = std::frexp(radians_per_sample, &angle_exponent);
        return std::ldexp((angle_fraction * rate_fraction) / two_pi<T>, angle_exponent + rate_exponent);
    }

    /// Divide finite signed hertz by the sample rate to get cycles per sample.
    /// Nyquist is 0.5. Invalid frequency or sample rate returns NaN.
    /// @param frequency Frequency in hertz.
    /// @param sample_rate Sample rate in samples per second.
    /// @return Normalized frequency in cycles per sample.
    template<std::floating_point T>
    [[nodiscard]] constexpr T hz_to_normalized_frequency(T frequency, T sample_rate) noexcept
    {
        return is_valid_frequency(frequency) && is_valid_sample_rate(sample_rate)
            ? frequency / sample_rate : std::numeric_limits<T>::quiet_NaN();
    }

    /// Multiply finite signed cycles per sample by the sample rate to get hertz.
    /// A non-finite frequency or an invalid sample rate returns NaN.
    /// @param cycles_per_sample Normalized frequency in cycles per sample.
    /// @param sample_rate Sample rate in samples per second.
    /// @return Frequency in hertz.
    template<std::floating_point T>
    [[nodiscard]] constexpr T normalized_frequency_to_hz(T cycles_per_sample, T sample_rate) noexcept
    {
        return is_finite(cycles_per_sample) && is_valid_sample_rate(sample_rate)
            ? cycles_per_sample * sample_rate : std::numeric_limits<T>::quiet_NaN();
    }

    /// Return the reciprocal of a strictly positive, finite frequency in hertz, in seconds.
    /// Invalid input returns NaN.
    /// @param frequency Frequency in hertz.
    /// @return Period in seconds.
    template<std::floating_point T>
    [[nodiscard]] constexpr T hz_to_period(T frequency) noexcept
    {
        return is_valid_frequency(frequency, FrequencyDomain::positive)
            ? T{1} / frequency : std::numeric_limits<T>::quiet_NaN();
    }

    /// Return the reciprocal of a strictly positive, finite period in seconds, in hertz.
    /// Invalid input returns NaN.
    /// @param period Period in seconds.
    /// @return Frequency in hertz.
    template<std::floating_point T>
    [[nodiscard]] constexpr T period_to_hz(T period) noexcept
    {
        return period > T{0} && is_finite(period) ? T{1} / period
                                                : std::numeric_limits<T>::quiet_NaN();
    }

    /// Convert amplitude dB to a relative magnitude as 10^(decibels / 20).
    /// Negative infinity gives zero, positive infinity gives infinity, and NaN gives NaN.
    /// @param decibels Relative level in decibels.
    /// @return Relative amplitude magnitude.
    template<std::floating_point T>
    [[nodiscard]] T decibels_to_amplitude(T decibels) noexcept
    {
        return std::pow(T{10}, decibels / T{20});
    }

    /// Convert a non-negative relative magnitude to amplitude dB as 20 * log10(amplitude).
    /// Either zero gives negative infinity, positive infinity gives infinity, and invalid input gives NaN.
    /// @param amplitude Non-negative relative amplitude magnitude.
    /// @return Relative level in decibels.
    template<std::floating_point T>
    [[nodiscard]] T amplitude_to_decibels(T amplitude) noexcept
    {
        if (amplitude == T{0})
            return -std::numeric_limits<T>::infinity();
        return amplitude > T{0} ? T{20} * std::log10(amplitude)
                                : std::numeric_limits<T>::quiet_NaN();
    }

    /// Convert power dB to a relative power ratio as 10^(decibels / 10).
    /// Negative infinity gives zero, positive infinity gives infinity, and NaN gives NaN.
    /// @param decibels Relative level in decibels.
    /// @return Relative power ratio.
    template<std::floating_point T>
    [[nodiscard]] T decibels_to_power(T decibels) noexcept
    {
        return std::pow(T{10}, decibels / T{10});
    }

    /// Convert a non-negative relative power ratio to power dB as 10 * log10(power).
    /// Either zero gives negative infinity, positive infinity gives infinity, and invalid input gives NaN.
    /// @param power Non-negative relative power ratio.
    /// @return Relative level in decibels.
    template<std::floating_point T>
    [[nodiscard]] T power_to_decibels(T power) noexcept
    {
        if (power == T{0})
            return -std::numeric_limits<T>::infinity();
        return power > T{0} ? T{10} * std::log10(power) : std::numeric_limits<T>::quiet_NaN();
    }

    /// Square a non-negative relative magnitude to obtain a power ratio.
    /// Either zero gives positive zero, positive infinity gives infinity, and invalid input gives NaN.
    /// @param amplitude Non-negative relative amplitude magnitude.
    /// @return Relative power ratio.
    template<std::floating_point T>
    [[nodiscard]] constexpr T amplitude_to_power(T amplitude) noexcept
    {
        return amplitude >= T{0} ? amplitude * amplitude : std::numeric_limits<T>::quiet_NaN();
    }

    /// Take the square root of a non-negative power ratio to obtain a relative magnitude.
    /// Either zero gives positive zero, positive infinity gives infinity, and invalid input gives NaN.
    /// @param power Non-negative relative power ratio.
    /// @return Relative amplitude magnitude.
    template<std::floating_point T>
    [[nodiscard]] T power_to_amplitude(T power) noexcept
    {
        if (power == T{0})
            return T{0};
        return power > T{0} ? std::sqrt(power) : std::numeric_limits<T>::quiet_NaN();
    }

    /// Convert a finite, possibly fractional MIDI note to hertz using twelve-tone equal temperament.
    /// Computes reference_frequency * 2^((note - 69) / 12). The A4 reference must be
    /// positive and finite. Invalid input returns NaN. The result can overflow or underflow.
    /// @param note Finite MIDI note number, including fractional notes.
    /// @param reference_frequency Positive finite A4 reference frequency in hertz.
    /// @return Frequency in hertz.
    [[nodiscard]] float midi_note_to_hz(float note, float reference_frequency = default_a4_frequency) noexcept;

    /// Convert a finite, possibly fractional MIDI note to hertz using twelve-tone equal temperament.
    /// Computes reference_frequency * 2^((note - 69) / 12). The A4 reference must be
    /// positive and finite. Invalid input returns NaN. The result can overflow or underflow.
    /// @param note Finite MIDI note number, including fractional notes.
    /// @param reference_frequency Positive finite A4 reference frequency in hertz.
    /// @return Frequency in hertz.
    [[nodiscard]] double midi_note_to_hz(double note, double reference_frequency = default_a4_frequency) noexcept;

    /// Convert hertz to a fractional MIDI note as 69 + 12 * log2(frequency / reference_frequency).
    /// Both frequencies must be positive and finite. Invalid input returns NaN.
    /// @param frequency Frequency in hertz.
    /// @param reference_frequency Positive finite A4 reference frequency in hertz.
    /// @return Fractional MIDI note number.
    [[nodiscard]] float hz_to_midi_note(float frequency, float reference_frequency = default_a4_frequency) noexcept;

    /// Convert hertz to a fractional MIDI note as 69 + 12 * log2(frequency / reference_frequency).
    /// Both frequencies must be positive and finite. Invalid input returns NaN.
    /// @param frequency Frequency in hertz.
    /// @param reference_frequency Positive finite A4 reference frequency in hertz.
    /// @return Fractional MIDI note number.
    [[nodiscard]] double hz_to_midi_note(double frequency, double reference_frequency = default_a4_frequency) noexcept;

    /// Raise two to a finite octave interval to obtain a frequency ratio. Non-finite input returns NaN.
    /// @param octaves Pitch interval in octaves.
    /// @return Frequency ratio.
    template<std::floating_point T>
    [[nodiscard]] T octaves_to_ratio(T octaves) noexcept
    {
        return is_finite(octaves) ? std::exp2(octaves) : std::numeric_limits<T>::quiet_NaN();
    }

    /// Take log2 of a strictly positive, finite frequency ratio to obtain octaves.
    /// Invalid ratios return NaN.
    /// @param ratio Positive finite frequency ratio.
    /// @return Pitch interval in octaves.
    template<std::floating_point T>
    [[nodiscard]] T ratio_to_octaves(T ratio) noexcept
    {
        return ratio > T{0} && is_finite(ratio) ? std::log2(ratio) : std::numeric_limits<T>::quiet_NaN();
    }

    /// Convert finite semitones to octaves by dividing by 12. Non-finite input returns NaN.
    /// @param semitones Pitch interval in semitones.
    /// @return Pitch interval in octaves.
    template<std::floating_point T>
    [[nodiscard]] constexpr T semitones_to_octaves(T semitones) noexcept
    {
        return is_finite(semitones) ? semitones / T{semitones_per_octave}
                                   : std::numeric_limits<T>::quiet_NaN();
    }

    /// Convert finite octaves to semitones by multiplying by 12. Non-finite input returns NaN.
    /// @param octaves Pitch interval in octaves.
    /// @return Pitch interval in semitones.
    template<std::floating_point T>
    [[nodiscard]] constexpr T octaves_to_semitones(T octaves) noexcept
    {
        return is_finite(octaves) ? octaves * T{semitones_per_octave}
                                 : std::numeric_limits<T>::quiet_NaN();
    }

    /// Convert finite semitones to a frequency ratio as 2^(semitones / 12). Non-finite input returns NaN.
    /// @param semitones Pitch interval in semitones.
    /// @return Frequency ratio.
    template<std::floating_point T>
    [[nodiscard]] T semitones_to_ratio(T semitones) noexcept
    {
        return octaves_to_ratio(semitones_to_octaves(semitones));
    }

    /// Convert a strictly positive, finite frequency ratio to semitones as 12 * log2(ratio).
    /// Invalid ratios return NaN.
    /// @param ratio Positive finite frequency ratio.
    /// @return Pitch interval in semitones.
    template<std::floating_point T>
    [[nodiscard]] T ratio_to_semitones(T ratio) noexcept
    {
        return octaves_to_semitones(ratio_to_octaves(ratio));
    }

    /// Convert finite cents to a frequency ratio as 2^(cents / 1200). Non-finite input returns NaN.
    /// @param cents Pitch interval in cents.
    /// @return Frequency ratio.
    template<std::floating_point T>
    [[nodiscard]] T cents_to_ratio(T cents) noexcept
    {
        return octaves_to_ratio(cents / T{cents_per_octave});
    }

    /// Convert a strictly positive, finite frequency ratio to cents as 1200 * log2(ratio).
    /// Invalid ratios return NaN.
    /// @param ratio Positive finite frequency ratio.
    /// @return Pitch interval in cents.
    template<std::floating_point T>
    [[nodiscard]] T ratio_to_cents(T ratio) noexcept
    {
        return T{cents_per_octave} * ratio_to_octaves(ratio);
    }

    /// Convert finite semitones to cents by multiplying by 100. Non-finite input returns NaN.
    /// @param semitones Pitch interval in semitones.
    /// @return Pitch interval in cents.
    template<std::floating_point T>
    [[nodiscard]] constexpr T semitones_to_cents(T semitones) noexcept
    {
        return is_finite(semitones) ? semitones * T{cents_per_semitone}
                                   : std::numeric_limits<T>::quiet_NaN();
    }

    /// Convert finite cents to semitones by dividing by 100. Non-finite input returns NaN.
    /// @param cents Pitch interval in cents.
    /// @return Pitch interval in semitones.
    template<std::floating_point T>
    [[nodiscard]] constexpr T cents_to_semitones(T cents) noexcept
    {
        return is_finite(cents) ? cents / T{cents_per_semitone} : std::numeric_limits<T>::quiet_NaN();
    }

    /// Multiply finite degrees by pi / 180 to obtain radians without wrapping. Non-finite input returns NaN.
    /// @param degrees Angle in degrees.
    /// @return Angle in radians.
    template<std::floating_point T>
    [[nodiscard]] constexpr T degrees_to_radians(T degrees) noexcept
    {
        return is_finite(degrees) ? degrees * (pi<T> / T{180}) : std::numeric_limits<T>::quiet_NaN();
    }

    /// Multiply finite radians by 180 / pi to obtain degrees without wrapping. Non-finite input returns NaN.
    /// @param radians Angle in radians.
    /// @return Angle in degrees.
    template<std::floating_point T>
    [[nodiscard]] constexpr T radians_to_degrees(T radians) noexcept
    {
        return is_finite(radians) ? radians * (T{180} / pi<T>) : std::numeric_limits<T>::quiet_NaN();
    }

    /// Multiply finite cycles by two_pi to obtain radians without wrapping. Non-finite input returns NaN.
    /// @param cycles Angle in cycles.
    /// @return Angle in radians.
    template<std::floating_point T>
    [[nodiscard]] constexpr T cycles_to_radians(T cycles) noexcept
    {
        return hz_to_radians_per_second(cycles);
    }

    /// Divide finite radians by two_pi to obtain cycles without wrapping. Non-finite input returns NaN.
    /// @param radians Angle in radians.
    /// @return Angle in cycles.
    template<std::floating_point T>
    [[nodiscard]] constexpr T radians_to_cycles(T radians) noexcept
    {
        return radians_per_second_to_hz(radians);
    }

    /// Multiply finite cycles by 360 to obtain degrees without wrapping. Non-finite input returns NaN.
    /// @param cycles Angle in cycles.
    /// @return Angle in degrees.
    template<std::floating_point T>
    [[nodiscard]] constexpr T cycles_to_degrees(T cycles) noexcept
    {
        return is_finite(cycles) ? cycles * T{360} : std::numeric_limits<T>::quiet_NaN();
    }

    /// Divide finite degrees by 360 to obtain cycles without wrapping. Non-finite input returns NaN.
    /// @param degrees Angle in degrees.
    /// @return Angle in cycles.
    template<std::floating_point T>
    [[nodiscard]] constexpr T degrees_to_cycles(T degrees) noexcept
    {
        return is_finite(degrees) ? degrees / T{360} : std::numeric_limits<T>::quiet_NaN();
    }
}
