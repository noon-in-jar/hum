#include <hum/dsp/Spectrum.hpp>

#include "ProcessingMath.hpp"

#include <hum/dsp/Windows.hpp>

#include <bit>
#include <stdexcept>

namespace hum::dsp
{
    namespace
    {
        std::size_t validate_size(std::size_t size, SpectrumWindow window)
        {
            if (size < 2 || size > SpectrumAnalyzer::max_size || !std::has_single_bit(size))
                throw std::invalid_argument("Invalid spectrum size");

            switch (window)
            {
            case SpectrumWindow::rectangular:
            case SpectrumWindow::hann:
            case SpectrumWindow::hamming:
            case SpectrumWindow::blackman:
                return size;
            }
            throw std::invalid_argument("Invalid spectrum window");
        }
    }

    SpectrumAnalyzer::SpectrumAnalyzer(std::size_t size, SpectrumWindow window)
        : plan_(validate_size(size, window)), work_(size), window_(size, 1)
    {
        for (std::size_t i = 0; i < size; ++i)
        {
            // Drop the repeated endpoint of a symmetric window to make it periodic.
            switch (window)
            {
            case SpectrumWindow::rectangular: break;
            case SpectrumWindow::hann: window_[i] = hann_window(i, size + 1); break;
            case SpectrumWindow::hamming: window_[i] = hamming_window(i, size + 1); break;
            case SpectrumWindow::blackman: window_[i] = blackman_window(i, size + 1); break;
            }
            window_sum_ += window_[i];
        }
    }

    bool SpectrumAnalyzer::analyze(std::span<const core::Sample> input,
                                   std::span<SpectrumBin> output) noexcept
    {
        if (input.size() != size() || output.size() != bin_count())
            return false;

        for (std::size_t i = 0; i < size(); ++i)
            work_[i] = detail::clean_sample(input[i]) * window_[i];
        (void)plan_.transform(work_, work_);
        for (std::size_t bin = 0; bin < bin_count(); ++bin)
        {
            const double scale = bin == 0 || bin == size() / 2 ? 1 : 2;
            output[bin] = {std::abs(work_[bin]) * scale / window_sum_, std::arg(work_[bin])};
        }
        return true;
    }
}
