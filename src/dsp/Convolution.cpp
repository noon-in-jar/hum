#include <hum/dsp/Convolution.hpp>

#include "ProcessingMath.hpp"

#include <hum/dsp/Fft.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <complex>
#include <stdexcept>

namespace hum::dsp
{
    struct Convolution::FftState
    {
        FftState(std::span<const core::Sample> impulse, std::size_t hop, std::size_t channels)
            : plan(std::bit_ceil(impulse.size() - 1 + hop)),
              work(plan.size()), kernel(plan.size()), pending(hop * channels)
        {
            std::ranges::copy(impulse, work.begin());
            (void)plan.transform(work, kernel);
        }

        FftPlan plan;
        std::vector<std::complex<double>> work;
        std::vector<std::complex<double>> kernel;
        std::vector<double> pending;
    };

    Convolution::Convolution(std::span<const core::Sample> impulse, std::size_t fft_hop)
        : hop_(fft_hop)
    {
        if (impulse.empty() || impulse.size() > max_impulse_size || hop_ > max_hop_size
            || !std::ranges::all_of(impulse, [](float tap) { return std::isfinite(tap); }))
            throw std::invalid_argument("Invalid convolution impulse or hop");
        impulse_.assign(impulse.begin(), impulse.end());
    }

    Convolution::~Convolution() = default;

    bool Convolution::prepare(core::ProcessingSpec spec)
    {
        const auto stride = impulse_.size() + (hop_ == 0 ? 0 : hop_ - 1);
        if (!spec.valid() || stride > history_.max_size() / spec.channels.count)
            return false;

        std::vector<double> history(stride * spec.channels.count);
        auto fft = hop_ == 0 ? nullptr : std::make_unique<FftState>(impulse_, hop_, spec.channels.count);
        history_.swap(history);
        fft_.swap(fft);
        spec_ = spec;
        cursor_ = 0;
        return true;
    }

    void Convolution::reset() noexcept
    {
        std::ranges::fill(history_, 0.0);
        if (fft_)
            std::ranges::fill(fft_->pending, 0.0);
        cursor_ = 0;
    }

    bool Convolution::process(core::ProcessingContext context, core::AudioView block,
                              std::span<const SignalView> signals) noexcept
    {
        if (!spec_ || !spec_->accepts(context, block) || !signals.empty())
            return false;

        if (fft_)
            process_fft(block);
        else
            process_direct(block);
        return true;
    }

    void Convolution::process_direct(core::AudioView block) noexcept
    {
        const auto length = impulse_.size();
        for (std::size_t frame = 0; frame < block.frames(); ++frame)
        {
            for (std::size_t channel = 0; channel < block.channels().count; ++channel)
            {
                auto* history = history_.data() + channel * length;
                auto& sample = *block.sample(channel, frame);
                history[cursor_] = detail::clean_sample(sample);
                double output = 0;
                auto index = cursor_;
                for (const auto tap : impulse_)
                {
                    output += tap * history[index];
                    index = index == 0 ? length - 1 : index - 1;
                }
                sample = detail::clean_sample(output);
            }
            if (++cursor_ == length)
                cursor_ = 0;
        }
    }

    void Convolution::process_fft(core::AudioView block) noexcept
    {
        auto& fft = *fft_;
        const auto overlap = impulse_.size() - 1;
        const auto stride = overlap + hop_;
        for (std::size_t frame = 0; frame < block.frames(); ++frame)
        {
            const bool hop_complete = cursor_ + 1 == hop_;
            for (std::size_t channel = 0; channel < block.channels().count; ++channel)
            {
                auto* history = history_.data() + channel * stride;
                auto* pending = fft.pending.data() + channel * hop_;
                auto& sample = *block.sample(channel, frame);
                history[overlap + cursor_] = detail::clean_sample(sample);
                sample = detail::clean_sample(pending[cursor_]);
                if (!hop_complete)
                    continue;

                std::copy_n(history, stride, fft.work.begin());
                std::fill(fft.work.begin() + stride, fft.work.end(), std::complex<double>{});
                (void)fft.plan.transform(fft.work, fft.work);
                for (std::size_t bin = 0; bin < fft.work.size(); ++bin)
                    fft.work[bin] *= fft.kernel[bin];
                (void)fft.plan.transform(fft.work, fft.work, FourierDirection::inverse);
                for (std::size_t i = 0; i < hop_; ++i)
                    pending[i] = fft.work[overlap + i].real();

                // Preserve the last impulse.size() - 1 input samples for the next hop.
                std::copy_n(history + hop_, overlap, history);
            }
            cursor_ = hop_complete ? 0 : cursor_ + 1;
        }
    }
}
