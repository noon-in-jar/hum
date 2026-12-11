#include <hum/dsp/Biquad.hpp>

#include "ProcessingMath.hpp"

#include <hum/core/SampleRate.hpp>
#include <hum/dsp/Constants.hpp>

#include <algorithm>
#include <cmath>

namespace hum::dsp
{
    bool BiquadCoefficients::stable() const noexcept
    {
        // Jury stability conditions for a real, normalized quadratic.
        return std::isfinite(b0) && std::isfinite(b1) && std::isfinite(b2)
            && std::abs(a2) < 1 && std::abs(a1) < 1 + a2;
    }

    std::optional<BiquadCoefficients> design_biquad(double sample_rate, BiquadDesign design) noexcept
    {
        if (!core::is_valid_sample_rate(sample_rate) || !std::isfinite(design.frequency)
            || !std::isfinite(design.q) || !std::isfinite(design.gain_db))
            return std::nullopt;

        const double half_angle = pi<double> * detail::cutoff_ratio(design.frequency, sample_rate);
        const double sine_half = std::sin(half_angle);
        const double cosine_half = std::cos(half_angle);
        const double sine = 2 * sine_half * cosine_half;
        const double cosine = std::cos(2 * half_angle);
        const double alpha = sine / (2 * std::clamp(design.q, 0.1, 32.0));
        const double amplitude = std::pow(10.0, std::clamp(design.gain_db, -36.0, 36.0) / 40);
        double a0 = 1 + alpha;
        BiquadCoefficients section{0, 0, 0, -2 * cosine, 1 - alpha};

        switch (design.type)
        {
        case BiquadType::low_pass:
            section.b0 = section.b2 = sine_half * sine_half;
            section.b1 = 2 * section.b0;
            break;
        case BiquadType::high_pass:
            section.b0 = section.b2 = cosine_half * cosine_half;
            section.b1 = -2 * section.b0;
            break;
        case BiquadType::band_pass:
            section.b0 = alpha;
            section.b2 = -alpha;
            break;
        case BiquadType::notch:
            section.b0 = section.b2 = 1;
            section.b1 = -2 * cosine;
            break;
        case BiquadType::peak:
            a0 = 1 + alpha / amplitude;
            section = {1 + alpha * amplitude, -2 * cosine, 1 - alpha * amplitude,
                       -2 * cosine, 1 - alpha / amplitude};
            break;
        case BiquadType::low_shelf:
        case BiquadType::high_shelf:
        {
            const double sum = amplitude + 1;
            const double difference = amplitude - 1;
            const double slope = std::sqrt(2 * amplitude) * sine;
            if (design.type == BiquadType::low_shelf)
            {
                a0 = sum + difference * cosine + slope;
                section = {amplitude * (sum - difference * cosine + slope),
                           2 * amplitude * (difference - sum * cosine),
                           amplitude * (sum - difference * cosine - slope),
                           -2 * (difference + sum * cosine), sum + difference * cosine - slope};
            }
            else
            {
                a0 = sum - difference * cosine + slope;
                section = {amplitude * (sum + difference * cosine + slope),
                           -2 * amplitude * (difference + sum * cosine),
                           amplitude * (sum + difference * cosine - slope),
                           2 * (difference - sum * cosine), sum - difference * cosine - slope};
            }
            break;
        }
        default:
            return std::nullopt;
        }
        section = {section.b0 / a0, section.b1 / a0, section.b2 / a0, section.a1 / a0, section.a2 / a0};
        if (!section.stable())
            return std::nullopt;
        return section;
    }

    std::optional<std::complex<double>> frequency_response(
        std::span<const BiquadCoefficients> sections, double sample_rate, double frequency) noexcept
    {
        if (!core::is_valid_sample_rate(sample_rate) || !std::isfinite(frequency)
            || frequency < 0 || frequency / sample_rate > 0.5)
            return std::nullopt;

        const auto inverse_z = std::polar(1.0, -two_pi<double> * (frequency / sample_rate));
        std::complex<double> response{1};
        for (const auto& section : sections)
        {
            if (!section.stable())
                return std::nullopt;
            response *= (section.b0 + inverse_z * (section.b1 + inverse_z * section.b2))
                / (1.0 + inverse_z * (section.a1 + inverse_z * section.a2));
        }
        if (!std::isfinite(response.real()) || !std::isfinite(response.imag()))
            return std::nullopt;
        return response;
    }
}
