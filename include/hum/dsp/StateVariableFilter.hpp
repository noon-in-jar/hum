#pragma once

#include <hum/dsp/Processor.hpp>

#include <vector>

namespace hum::dsp
{
    enum class StateVariableOutput
    {
        low_pass, high_pass, band_pass, notch
    };

    /// Topology-preserving state-variable filter with independent history per channel.
    /// Band-pass uses the integrator output, with a center gain equal to Q.
    class StateVariableFilter final : public Processor
    {
    public:
        /// Select the in-place output. Throws std::invalid_argument for an invalid mode.
        explicit StateVariableFilter(StateVariableOutput output = StateVariableOutput::low_pass);
        StateVariableFilter(const StateVariableFilter&) = delete;
        StateVariableFilter& operator=(const StateVariableFilter&) = delete;

        [[nodiscard]] bool prepare(core::ProcessingSpec spec) override;
        void reset() noexcept override;

        /// Cutoff in hertz followed by Q. Both accept scalar, control-rate, and audio-rate signals.
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override;
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        struct State
        {
            double band = 0;
            double low = 0;
        };

        StateVariableOutput output_;
        std::vector<State> states_;
        std::optional<core::ProcessingSpec> spec_;
    };
}
