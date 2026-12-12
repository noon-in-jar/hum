#pragma once

#include <complex>
#include <optional>
#include <span>

namespace hum::dsp
{
    /// Normalized section with denominator 1 + a1*z^-1 + a2*z^-2.
    struct BiquadCoefficients
    {
        /// Current-input feedforward coefficient.
        double b0 = 1;
        /// Feedforward coefficient at one sample of delay.
        double b1 = 0;
        /// Feedforward coefficient at two samples of delay.
        double b2 = 0;
        /// First-order denominator coefficient.
        double a1 = 0;
        /// Second-order denominator coefficient.
        double a2 = 0;

        /// Test for finite coefficients and poles strictly inside the unit circle.
        /// @return True when all coefficients are finite and both poles are inside the unit circle.
        [[nodiscard]] bool stable() const noexcept;
    };

    /// Response shapes supported by the biquad designer.
    enum class BiquadType
    {
        /// Pass frequencies below cutoff.
        low_pass,
        /// Pass frequencies above cutoff.
        high_pass,
        /// Pass a band around the center frequency.
        band_pass,
        /// Reject a band around the center frequency.
        notch,
        /// Boost or cut a band around the center frequency.
        peak,
        /// Boost or cut frequencies below the shelf transition.
        low_shelf,
        /// Boost or cut frequencies above the shelf transition.
        high_shelf,
    };

    /// Parameters for designing one normalized biquad section.
    struct BiquadDesign
    {
        /// Requested response shape.
        BiquadType type = BiquadType::low_pass;
        double frequency = 1000; ///< Cutoff or center frequency in hertz.
        double q = 0.7071067811865476; ///< Ignored by shelves, which use unit slope.
        double gain_db = 0; ///< Used by peak and shelf filters.
    };

    /// Design a normalized section. Finite parameters are clamped to the supported ranges.
    /// @return The normalized section, or no value for an invalid rate, type, or non-finite parameter.
    /// @param sample_rate Frames per second.
    /// @param design Response shape, frequency, Q, and gain.
    [[nodiscard]] std::optional<BiquadCoefficients> design_biquad(
        double sample_rate, BiquadDesign design) noexcept;

    /// Evaluate the complex response of a cascade (empty means unity).
    /// @return The complex response, or no value for invalid sections, an invalid rate,
    /// a frequency outside [0, Nyquist],
    /// or a response that exceeds the representable range.
    /// @param sections Normalized sections in cascade order.
    /// @param sample_rate Frames per second.
    /// @param frequency Evaluation frequency in hertz.
    [[nodiscard]] std::optional<std::complex<double>> frequency_response(
        std::span<const BiquadCoefficients> sections, double sample_rate, double frequency) noexcept;
}
