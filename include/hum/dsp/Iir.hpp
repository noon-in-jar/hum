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
        static constexpr std::size_t max_sections = 64;

        /// Copy one normalized section. Throws std::invalid_argument if unstable.
        explicit Iir(BiquadCoefficients section);

        /// Copy a cascade. Throws std::invalid_argument if oversized or unstable.
        /// An empty cascade has unity response.
        explicit Iir(std::span<const BiquadCoefficients> sections);
        Iir(const Iir&) = delete;
        Iir& operator=(const Iir&) = delete;

        [[nodiscard]] bool prepare(core::ProcessingSpec spec) override;
        void reset() noexcept override;
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override { return {}; }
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
    /// Returns no value for an invalid sample rate, band, or number of bands.
    [[nodiscard]] std::optional<std::vector<BiquadCoefficients>> design_equalizer(
        double sample_rate, std::span<const BiquadDesign> bands);
}
