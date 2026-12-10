#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace hum::dsp
{
    /// Fixed-rate, mono, band-limited conversion of complete float buffers.
    /// The plan is read-only during processing and can be shared across independent buffers.
    class ResamplerPlan
    {
    public:
        /// Prepare a windowed-sinc filter on the control path.
        /// @param input_rate Positive integer input sample rate in hertz.
        /// @param output_rate Positive integer output sample rate in hertz.
        /// @throws std::invalid_argument if a rate is zero or the ratio is outside [1/16, 16].
        ResamplerPlan(std::uint32_t input_rate, std::uint32_t output_rate);

        /// Plans own their filter tables.
        ResamplerPlan(const ResamplerPlan&) = delete;
        /// Plans own their filter tables.
        ResamplerPlan& operator=(const ResamplerPlan&) = delete;

        /// Calculate the exact ceiling of input length times the output-to-input rate ratio.
        /// @param input_size Number of input samples.
        /// @return Output sample count, or no value if either count exceeds UINT32_MAX.
        [[nodiscard]] std::optional<std::size_t> output_size(std::size_t input_size) const noexcept;

        /// Resample starting at input time zero, extending edge samples as constants.
        /// @param input Finite mono samples in caller-owned storage.
        /// @param output Separate caller-owned storage sized exactly by output_size().
        /// @return True on success. Invalid lengths or overlap leave output untouched.
        [[nodiscard]] bool process(std::span<const float> input, std::span<float> output) const noexcept;

    private:
        std::uint32_t input_rate_;
        std::uint32_t output_rate_;
        int radius_ = 0;
        std::vector<double> coefficients_;
    };
}
