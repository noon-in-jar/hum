#pragma once

#include <hum/dsp/Processor.hpp>

#include <vector>

namespace hum::dsp
{
    /// Response selected from the state-variable filter.
    enum class StateVariableOutput
    {
        /// Low-pass integrator output.
        low_pass,
        /// High-pass output.
        high_pass,
        /// Band-pass integrator output.
        band_pass,
        /// Sum of the high-pass and low-pass outputs.
        notch,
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

        /// Allocate per-channel history and prepare the block format.
        /// @param spec Sample rate, block capacity, and channel configuration.
        /// @return True when the format was accepted.
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) override;
        /// Clear all channel integrator history.
        void reset() noexcept override;

        /// Cutoff in hertz followed by Q. Both accept scalar, control-rate, and audio-rate signals.
        /// @return Metadata for cutoff and Q in that order.
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override;
        /// Apply the selected response in place.
        /// @param context Timing and length of the block.
        /// @param block Caller-owned audio to filter.
        /// @param signals Optional cutoff and Q signals in that order.
        /// @return True when the block was processed.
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
