#pragma once

#include <hum/dsp/Biquad.hpp>

#include <cmath>

namespace hum::dsp::detail
{
    [[nodiscard]] inline double biquad_step(const BiquadCoefficients& c, double input,
                                            double& first, double& second) noexcept
    {
        const double output = c.b0 * input + first;
        first = c.b1 * input - c.a1 * output + second;
        second = c.b2 * input - c.a2 * output;
        if (!std::isfinite(output) || !std::isfinite(first) || !std::isfinite(second))
        {
            first = second = 0.0;
            return 0.0;
        }
        return output;
    }
}
