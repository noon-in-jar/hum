#include <hum/dsp/Constants.hpp>
#include <hum/dsp/Fft.hpp>

#include "BufferOverlap.hpp"

#include <bit>
#include <stdexcept>

namespace hum::dsp
{
    namespace
    {
        [[nodiscard]] bool valid_direction(FourierDirection direction) noexcept
        {
            return direction == FourierDirection::forward || direction == FourierDirection::inverse;
        }
    }

    bool dft(std::span<const std::complex<double>> input,
             std::span<std::complex<double>> output, FourierDirection direction) noexcept
    {
        const auto size = input.size();
        if (size == 0 || output.size() != size || !valid_direction(direction)
            || detail::buffers_overlap(input, output))
            return false;

        const bool inverse = direction == FourierDirection::inverse;
        const double count = static_cast<double>(size);
        const double angle_step = (inverse ? two_pi<double> : -two_pi<double>) / count;
        for (std::size_t bin = 0; bin < size; ++bin)
        {
            std::complex<double> sum{};
            std::size_t phase_index = 0;
            for (const auto sample : input)
            {
                sum += sample * std::polar(1.0, angle_step * static_cast<double>(phase_index));
                // Keep the angle bounded to one turn without multiplying two indices.
                phase_index += bin;
                if (phase_index >= size)
                    phase_index -= size;
            }
            output[bin] = inverse ? sum / count : sum;
        }
        return true;
    }

    FftPlan::FftPlan(std::size_t size)
    {
        if (!std::has_single_bit(size))
            throw std::invalid_argument("FFT size must be a nonzero power of two");

        scratch_.resize(size);
        twiddles_.resize(size / 2);
        bit_reversal_.resize(size);

        const double angle_step = -two_pi<double> / static_cast<double>(size);
        for (std::size_t i = 0; i < twiddles_.size(); ++i)
            twiddles_[i] = std::polar(1.0, angle_step * static_cast<double>(i));

        for (std::size_t i = 1; i < size; ++i)
            bit_reversal_[i] = (bit_reversal_[i / 2] / 2) + (i % 2) * (size / 2);
    }

    std::size_t FftPlan::size() const noexcept
    {
        return scratch_.size();
    }

    bool FftPlan::transform(std::span<const std::complex<double>> input,
                            std::span<std::complex<double>> output,
                            FourierDirection direction) noexcept
    {
        const auto count = size();
        if (input.size() != count || output.size() != count || !valid_direction(direction))
            return false;

        for (std::size_t i = 0; i < count; ++i)
            scratch_[i] = input[bit_reversal_[i]];

        const bool inverse = direction == FourierDirection::inverse;
        for (std::size_t half = 1; half < count; half *= 2)
        {
            const auto width = 2 * half;
            const auto stride = count / width;
            for (std::size_t block = 0; block < count; block += width)
            {
                for (std::size_t i = 0; i < half; ++i)
                {
                    const auto twiddle = twiddles_[i * stride];
                    const auto even = scratch_[block + i];
                    const auto odd = scratch_[block + i + half] * (inverse ? std::conj(twiddle) : twiddle);
                    scratch_[block + i] = even + odd;
                    scratch_[block + i + half] = even - odd;
                }
            }
        }

        const double scale = inverse ? 1.0 / static_cast<double>(count) : 1.0;
        for (std::size_t i = 0; i < count; ++i)
            output[i] = scratch_[i] * scale;
        return true;
    }
}
