#pragma once

#include <hum/dsp/Processor.hpp>

#include <memory>
#include <vector>

namespace hum::dsp
{
    /// Causal multichannel convolution with a shared impulse response and separate channel history.
    /// The direct mode is a streaming FIR. FFT mode uses fixed-hop overlap-save.
    class Convolution final : public Processor
    {
    public:
        static constexpr std::size_t max_impulse_size = 65536;
        static constexpr std::size_t max_hop_size = 65536;

        /// Copy the impulse on the control path. Zero hop selects direct convolution.
        /// Throws std::invalid_argument for empty, oversized, or non-finite impulses,
        /// or for a hop above max_hop_size.
        explicit Convolution(std::span<const core::Sample> impulse, std::size_t fft_hop = 0);
        ~Convolution() override;
        Convolution(const Convolution&) = delete;
        Convolution& operator=(const Convolution&) = delete;

        /// Algorithmic delay in frames, excluding delays inherent in the impulse.
        [[nodiscard]] std::size_t latency() const noexcept { return hop_; }

        [[nodiscard]] bool prepare(core::ProcessingSpec spec) override;
        void reset() noexcept override;
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override { return {}; }
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        struct FftState;
        void process_direct(core::AudioView block) noexcept;
        void process_fft(core::AudioView block) noexcept;

        std::vector<core::Sample> impulse_;
        std::size_t hop_;
        std::size_t cursor_ = 0;
        std::vector<double> history_;
        std::unique_ptr<FftState> fft_;
        std::optional<core::ProcessingSpec> spec_;
    };
}
