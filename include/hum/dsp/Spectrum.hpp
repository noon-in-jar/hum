#pragma once

#include <hum/core/AudioBuffer.hpp>
#include <hum/dsp/Fft.hpp>

namespace hum::dsp
{
    /// Periodic window shapes for spectrum analysis.
    enum class SpectrumWindow
    {
        /// Uniform weights over the block.
        rectangular,
        /// Periodic Hann window.
        hann,
        /// Periodic Hamming window.
        hamming,
        /// Periodic Blackman window.
        blackman,
    };

    /// Magnitude and phase of a one-sided FFT bin.
    struct SpectrumBin
    {
        double magnitude; ///< One-sided, coherent-gain-corrected linear peak amplitude.
        double phase; ///< Phase in radians relative to the first sample, in [-pi, pi].
    };

    /// One-sided spectrum of a single real block. Use one analyzer per concurrent call.
    class SpectrumAnalyzer
    {
    public:
        /// Maximum supported FFT size in samples.
        static constexpr std::size_t max_size = 65536;

        /// Prepare a periodic window and FFT on the control path.
        /// Throws std::invalid_argument unless size is a power of two in [2, max_size]
        /// and the window is supported.
        /// @param size Number of mono input samples per analysis.
        /// @param window Periodic window applied before the FFT.
        explicit SpectrumAnalyzer(std::size_t size, SpectrumWindow window = SpectrumWindow::hann);

        /// Query the FFT length.
        /// @return Required mono input sample count.
        [[nodiscard]] std::size_t size() const noexcept { return plan_.size(); }
        /// Query the spectrum length.
        /// @return Number of bins from DC through Nyquist, inclusive.
        [[nodiscard]] std::size_t bin_count() const noexcept { return size() / 2 + 1; }

        /// Analyze exactly size() mono samples into exactly bin_count() bins.
        /// Non-finite samples become silence. A size mismatch leaves output untouched.
        /// @param input Mono block containing exactly size() samples.
        /// @param output Destination containing exactly bin_count() entries.
        /// @return True when the spectrum was written.
        [[nodiscard]] bool analyze(std::span<const core::Sample> input,
                                   std::span<SpectrumBin> output) noexcept;

    private:
        FftPlan plan_;
        std::vector<std::complex<double>> work_;
        std::vector<double> window_;
        double window_sum_ = 0;
    };
}
