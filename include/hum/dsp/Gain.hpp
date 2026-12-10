#pragma once

#include <hum/dsp/Processor.hpp>

#include <optional>

namespace hum::dsp
{
    /// Multiply each channel by the same scalar, control-rate, or audio-rate gain.
    /// Accepts any valid channel layout. Non-finite samples or gains become silence.
    class Gain final : public Processor
    {
    public:
        /// Prepare the expected block format.
        /// @param spec Requested sample rate, block capacity, and channel configuration.
        /// @return True for a valid configuration. Failure preserves the previous preparation.
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) noexcept override;

        /// Reset processing history. Gain has no history and retains its prepared format.
        void reset() noexcept override;

        /// Discover the linear gain parameter.
        /// @return Metadata for gain in [0, 4], with a default of 1.
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override;

        /// Apply linear gain to each frame. Finite gains are clamped to [0, 4].
        /// @param context Timing of the block.
        /// @param block Caller-owned samples to transform in place.
        /// @param signals Zero or one gain signal, separate from the writable block.
        /// @return True on success. Rejected blocks leave samples unchanged.
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        std::optional<core::ProcessingSpec> spec_;
    };
}
