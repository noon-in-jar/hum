#pragma once

#include <complex>
#include <cstddef>
#include <span>
#include <vector>

namespace hum::dsp
{
    /// Direction and normalization of a complex Fourier transform.
    enum class FourierDirection
    {
        /// Negative exponential with no scaling.
        forward,
        /// Positive exponential scaled by the reciprocal of the transform length.
        inverse
    };

    /// Compute the quadratic-time reference DFT in natural bin order.
    /// @param input Complex samples in caller-owned storage.
    /// @param output Results in separate caller-owned storage of the same nonzero length.
    /// @param direction Transform direction and normalization.
    /// @return True on success. Invalid lengths, overlap, or direction leave output untouched.
    [[nodiscard]] bool dft(std::span<const std::complex<double>> input,
                           std::span<std::complex<double>> output,
                           FourierDirection direction = FourierDirection::forward) noexcept;

    /// Radix-2 complex FFT with reusable internal scratch and natural bin order.
    /// Use one plan per concurrent transform. Construct and destroy plans on the control path.
    class FftPlan
    {
    public:
        /// Allocate scratch, bit-reversal indices, and twiddle factors.
        /// @param size Nonzero power-of-two transform length.
        /// @throws std::invalid_argument if size is zero or is not a power of two.
        explicit FftPlan(std::size_t size);

        /// Plans own their processing storage.
        FftPlan(const FftPlan&) = delete;
        /// Plans own their processing storage.
        FftPlan& operator=(const FftPlan&) = delete;

        /// Query the transform size.
        /// @return The configured transform length.
        [[nodiscard]] std::size_t size() const noexcept;

        /// Execute without allocation. Input and output may overlap.
        /// @param input Complex samples in caller-owned storage.
        /// @param output Results in caller-owned storage.
        /// @param direction Transform direction and normalization.
        /// @return True on success. Invalid lengths or direction leave output untouched.
        [[nodiscard]] bool transform(std::span<const std::complex<double>> input,
                                     std::span<std::complex<double>> output,
                                     FourierDirection direction = FourierDirection::forward) noexcept;

    private:
        std::vector<std::complex<double>> scratch_;
        std::vector<std::complex<double>> twiddles_;
        std::vector<std::size_t> bit_reversal_;
    };
}
