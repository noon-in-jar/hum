#pragma once

#include <hum/core/AudioBuffer.hpp>
#include <hum/dsp/Fft.hpp>

namespace hum::dsp
{
    enum class SpectrumWindow
    {
        rectangular, hann, hamming, blackman
    };

    struct SpectrumBin
    {
        double magnitude; ///< One-sided, coherent-gain-corrected linear peak amplitude.
        double phase; ///< Phase in radians relative to the first sample, in [-pi, pi].
    };

    /// One-sided spectrum of a single real block. Use one analyzer per concurrent call.
    class SpectrumAnalyzer
    {
    public:
        static constexpr std::size_t max_size = 65536;

        /// Prepare a periodic window and FFT on the control path.
        /// Throws std::invalid_argument unless size is a power of two in [2, max_size]
        /// and the window is supported.
        explicit SpectrumAnalyzer(std::size_t size, SpectrumWindow window = SpectrumWindow::hann);

        [[nodiscard]] std::size_t size() const noexcept { return plan_.size(); }
        [[nodiscard]] std::size_t bin_count() const noexcept { return size() / 2 + 1; }

        /// Analyze exactly size() mono samples into exactly bin_count() bins.
        /// Non-finite samples become silence. A size mismatch leaves output untouched.
        [[nodiscard]] bool analyze(std::span<const core::Sample> input,
                                   std::span<SpectrumBin> output) noexcept;

    private:
        FftPlan plan_;
        std::vector<std::complex<double>> work_;
        std::vector<double> window_;
        double window_sum_ = 0;
    };
}
