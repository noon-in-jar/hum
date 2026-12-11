#pragma once

#include <complex>
#include <optional>
#include <span>

namespace hum::dsp
{
    /// Normalized section with denominator 1 + a1*z^-1 + a2*z^-2.
    struct BiquadCoefficients
    {
        double b0 = 1;
        double b1 = 0;
        double b2 = 0;
        double a1 = 0;
        double a2 = 0;

        /// Test for finite coefficients and poles strictly inside the unit circle.
        [[nodiscard]] bool stable() const noexcept;
    };

    enum class BiquadType
    {
        low_pass, high_pass, band_pass, notch, peak, low_shelf, high_shelf
    };

    struct BiquadDesign
    {
        BiquadType type = BiquadType::low_pass;
        double frequency = 1000; ///< Cutoff or center frequency in hertz.
        double q = 0.7071067811865476; ///< Ignored by shelves, which use unit slope.
        double gain_db = 0; ///< Used by peak and shelf filters.
    };

    /// Design a normalized section. Finite parameters are clamped to the supported ranges.
    /// Returns no value for an invalid rate, type, or non-finite parameter.
    [[nodiscard]] std::optional<BiquadCoefficients> design_biquad(
        double sample_rate, BiquadDesign design) noexcept;

    /// Evaluate the complex response of a cascade (empty means unity).
    /// Returns no value for invalid sections, rate, frequency outside [0, Nyquist],
    /// or a response that exceeds the representable range.
    [[nodiscard]] std::optional<std::complex<double>> frequency_response(
        std::span<const BiquadCoefficients> sections, double sample_rate, double frequency) noexcept;
}
