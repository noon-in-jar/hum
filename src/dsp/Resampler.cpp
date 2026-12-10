#include <hum/dsp/Constants.hpp>
#include <hum/dsp/Resampler.hpp>

#include "BufferOverlap.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace hum::dsp
{
    namespace
    {
        constexpr std::size_t phase_count = 256;
        constexpr double base_radius = 32.0;
        constexpr double cutoff_fraction = 0.9;

        [[nodiscard]] double windowed_sinc(double offset, double radius, double cutoff) noexcept
        {
            if (std::abs(offset) >= radius)
                return 0.0;

            const double angle = pi<double> * cutoff * offset;
            const double sinc = angle == 0.0 ? 1.0 : std::sin(angle) / angle;
            const double cosine = std::cos(half_pi<double> * offset / radius);
            const double squared = cosine * cosine;
            // Continuous, centered form of the symmetric Blackman window.
            return cutoff * sinc * squared * (0.36 + 0.64 * squared);
        }
    }

    ResamplerPlan::ResamplerPlan(std::uint32_t input_rate, std::uint32_t output_rate)
        : input_rate_(input_rate), output_rate_(output_rate)
    {
        if (input_rate == 0 || output_rate == 0 || input_rate > std::uint64_t{16} * output_rate
            || output_rate > std::uint64_t{16} * input_rate)
            throw std::invalid_argument("Resampler requires positive rates with a ratio in [1/16, 16]");

        if (input_rate == output_rate)
            return;

        const double scale = std::min(1.0, static_cast<double>(output_rate) / input_rate);
        radius_ = static_cast<int>(std::ceil(base_radius / scale));
        const auto taps = static_cast<std::size_t>(2 * radius_);
        coefficients_.resize((phase_count + 1) * taps);

        for (std::size_t phase = 0; phase <= phase_count; ++phase)
        {
            const double fraction = static_cast<double>(phase) / static_cast<double>(phase_count);
            const auto row = std::span<double>(coefficients_).subspan(phase * taps, taps);
            double sum = 0.0;
            for (std::size_t tap = 0; tap < taps; ++tap)
            {
                const double offset = static_cast<double>(tap) - radius_ + 1.0 - fraction;
                row[tap] = windowed_sinc(offset, radius_, cutoff_fraction * scale);
                sum += row[tap];
            }

            // Normalize every phase so constant input has unit gain.
            for (double& coefficient : row)
                coefficient /= sum;
        }
    }

    std::optional<std::size_t> ResamplerPlan::output_size(std::size_t input_size) const noexcept
    {
        constexpr auto max_count = std::numeric_limits<std::uint32_t>::max();
        if (input_size > max_count)
            return std::nullopt;

        const auto numerator = static_cast<std::uint64_t>(input_size) * output_rate_;
        const auto count = numerator / input_rate_ + (numerator % input_rate_ != 0 ? 1u : 0u);
        if (count > max_count || count > std::numeric_limits<std::size_t>::max())
            return std::nullopt;
        return static_cast<std::size_t>(count);
    }

    bool ResamplerPlan::process(std::span<const float> input, std::span<float> output) const noexcept
    {
        const auto count = output_size(input.size());
        if (!count || output.size() != *count || detail::buffers_overlap(input, output))
            return false;
        if (input.empty())
            return true;
        if (input_rate_ == output_rate_)
        {
            std::copy(input.begin(), input.end(), output.begin());
            return true;
        }

        const auto taps = static_cast<std::size_t>(2 * radius_);
        const auto last = static_cast<std::int64_t>(input.size() - 1);
        constexpr double max_sample = std::numeric_limits<float>::max();
        for (std::size_t i = 0; i < output.size(); ++i)
        {
            // Derive both sample and phase indices from the exact rational time.
            const auto time = static_cast<std::uint64_t>(i) * input_rate_;
            const auto center = static_cast<std::int64_t>(time / output_rate_);
            const auto phase = (time % output_rate_) * phase_count;
            const auto row = static_cast<std::size_t>(phase / output_rate_) * taps;
            const double mix = static_cast<double>(phase % output_rate_) / output_rate_;

            const auto first = center - radius_ + 1;
            double sum = 0.0;
            for (std::size_t tap = 0; tap < taps; ++tap)
            {
                const auto index = std::clamp(first + static_cast<std::int64_t>(tap), std::int64_t{0}, last);
                const double weight = std::lerp(coefficients_[row + tap], coefficients_[row + taps + tap], mix);
                sum += weight * input[static_cast<std::size_t>(index)];
            }
            output[i] = static_cast<float>(std::clamp(sum, -max_sample, max_sample));
        }
        return true;
    }
}
