#pragma once

#include <hum/core/Math.hpp>
#include <hum/core/SampleRate.hpp>
#include <hum/dsp/Constants.hpp>

#include <cmath>
#include <limits>
#include <type_traits>

namespace hum::dsp
{
    /// Core predicate for finite floating-point values.
    using core::is_finite;
    /// Core predicate for finite positive sample rates.
    using core::is_valid_sample_rate;
    /// Core conversion from a range to a normalized coordinate.
    using core::normalize_range;
    /// Core conversion from a normalized coordinate to a range.
    using core::denormalize_range;
    /// Core conversion between ranges.
    using core::remap_range;

    /// Domain selected for frequency validation. Nyquist intervals include both endpoints.
    enum class FrequencyDomain
    {
        /// Any finite signed frequency in hertz.
        mathematical,
        /// Finite frequency at or above zero.
        non_negative,
        /// Finite frequency strictly above zero.
        positive,
        /// Finite frequency in [0, sample_rate / 2].
        non_negative_nyquist,
        /// Finite frequency in [-sample_rate / 2, sample_rate / 2].
        signed_nyquist
    };

    /// Return whether a signed frequency in hertz is mathematically valid (finite).
    /// Select a FrequencyDomain overload for physical or Nyquist-limited frequencies.
    /// @param frequency Frequency in hertz.
    /// @return True if the frequency is finite.
    template<std::floating_point T>
    [[nodiscard]] constexpr bool is_valid_frequency(T frequency) noexcept
    {
        return is_finite(frequency);
    }

    /// Test a frequency against a selected domain. A Nyquist domain requires a valid sample rate.
    /// @param frequency Frequency in hertz.
    /// @param domain Frequency domain to check.
    /// @param sample_rate Rate in samples per second, used only for Nyquist domains.
    /// @return True if the frequency belongs to the domain.
    template<std::floating_point T>
    [[nodiscard]] constexpr bool is_valid_frequency(T frequency, FrequencyDomain domain,
                                                     std::type_identity_t<T> sample_rate = T{0}) noexcept
    {
        if (!is_valid_frequency(frequency))
            return false;

        switch (domain)
        {
        case FrequencyDomain::mathematical:
            return true;
        case FrequencyDomain::non_negative:
            return frequency >= T{0};
        case FrequencyDomain::positive:
            return frequency > T{0};
        case FrequencyDomain::non_negative_nyquist:
            if (frequency < T{0})
                return false;
            [[fallthrough]];
        case FrequencyDomain::signed_nyquist:
        {
            const T magnitude = frequency < T{0} ? -frequency : frequency;
            // Comparing against the complement avoids rounding half a subnormal rate up.
            return is_valid_sample_rate(sample_rate) && magnitude <= sample_rate - magnitude;
        }
        }
        return false;
    }

    /// Return half the sample rate in hertz, or NaN for an invalid sample rate.
    /// @param sample_rate Sample rate in samples per second.
    /// @return Nyquist frequency in hertz.
    template<std::floating_point T>
    [[nodiscard]] constexpr T nyquist_frequency(T sample_rate) noexcept
    {
        return is_valid_sample_rate(sample_rate) ? sample_rate / T{2}
                                                : std::numeric_limits<T>::quiet_NaN();
    }

    namespace detail
    {
        template<std::floating_point T>
        [[nodiscard]] T wrap(T phase, T period) noexcept
        {
            if (!is_finite(phase))
                return std::numeric_limits<T>::quiet_NaN();

            const T remainder = std::fmod(phase, period);
            if (remainder == T{0})
                return T{0};
            if (remainder > T{0})
                return remainder;

            const T wrapped = remainder + period;
            // Small negative remainders can round up to the excluded endpoint.
            return wrapped < period ? wrapped : std::nextafter(period, T{0});
        }
    }

    /// Reduce finite radians modulo one turn into [0, two_pi). Non-finite input returns NaN.
    /// @param radians Angle in radians.
    /// @return Wrapped phase in radians.
    template<std::floating_point T>
    [[nodiscard]] T wrap_phase(T radians) noexcept
    {
        return detail::wrap(radians, two_pi<T>);
    }

    /// Reduce finite cycles modulo one turn into [0, 1). Non-finite input returns NaN.
    /// @param cycles Angle in cycles.
    /// @return Wrapped phase in cycles.
    template<std::floating_point T>
    [[nodiscard]] T wrap_normalized_phase(T cycles) noexcept
    {
        return detail::wrap(cycles, T{1});
    }
}
