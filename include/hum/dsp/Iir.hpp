#pragma once

#include <hum/dsp/Biquad.hpp>
#include <hum/dsp/Processor.hpp>

#include <vector>

namespace hum::dsp
{
    /// In-place transposed direct form II IIR, with independent history per channel.
    /// Use one section for a biquad or cascade up to 64 sections for higher-order filters.
    /// Coefficients stay fixed and must be designed for the prepared sample rate.
    class Iir final : public Processor
    {
    public:
        /// Maximum number of sections in a cascade.
        static constexpr std::size_t max_sections = 64;

        /// Copy one normalized section. Throws std::invalid_argument if unstable.
        explicit Iir(BiquadCoefficients section);

        /// Copy a cascade. Throws std::invalid_argument if oversized or unstable.
        /// An empty cascade has unity response.
        explicit Iir(std::span<const BiquadCoefficients> sections);
        Iir(const Iir&) = delete;
        Iir& operator=(const Iir&) = delete;

        /// Allocate per-channel section state and prepare the format.
        /// @param spec Sample rate, block capacity, and channel configuration.
        /// @return True when the format was accepted.
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) override;
        /// Clear the filter history of every channel.
        void reset() noexcept override;
        /// Query modulation inputs.
        /// @return An empty span because the coefficients are fixed.
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override { return {}; }
        /// Apply the cascade to each channel in place.
        /// @param context Timing and length of the block.
        /// @param block Caller-owned audio to filter.
        /// @param signals Empty span. The cascade has no signal inputs.
        /// @return True when the block was processed.
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        struct State
        {
            double first = 0;
            double second = 0;
        };

        std::vector<BiquadCoefficients> sections_;
        std::vector<State> states_;
        std::optional<core::ProcessingSpec> spec_;
    };

    /// Design up to Iir::max_sections EQ bands in cascade order.
    /// Pass the result to Iir for processing and frequency_response() for inspection.
    /// @return The section coefficients, or no value for an invalid sample rate, band, or number of bands.
    /// @param sample_rate Frames per second.
    /// @param bands Band designs in cascade order.
    [[nodiscard]] std::optional<std::vector<BiquadCoefficients>> design_equalizer(
        double sample_rate, std::span<const BiquadDesign> bands);
}
