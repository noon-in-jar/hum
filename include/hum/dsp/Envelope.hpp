#pragma once

#include <hum/dsp/Processor.hpp>

namespace hum::dsp
{
    /// Stage sequences for the envelope.
    enum class EnvelopeMode
    {
        /// Attack, then decay to silence.
        ad,
        /// Attack while gated and release when the gate closes.
        ar,
        /// Attack, decay to sustain, and release when the gate closes.
        adsr,
    };
    /// Interpolation shape for timed envelope stages.
    enum class EnvelopeShape
    {
        /// Interpolate each stage with a constant slope.
        linear,
        /// Use the envelope’s curved stage interpolation.
        exponential,
    };

    /// Stage sequence, interpolation shape, durations, and sustain level.
    struct EnvelopeSettings
    {
        /// Stage sequence followed on gate transitions.
        EnvelopeMode mode = EnvelopeMode::adsr;
        /// Interpolation shape for attack, decay, and release.
        EnvelopeShape shape = EnvelopeShape::linear;
        /// Attack duration in sample frames.
        core::SampleCount attack = 0;
        /// Decay duration in sample frames.
        core::SampleCount decay = 0;
        /// Sustain amplitude used by ADSR.
        core::Sample sustain = 1.0f;
        /// Release duration in sample frames.
        core::SampleCount release = 0;
    };

    /// Mono envelope replicated across output channels. Durations are in sample frames.
    class Envelope final : public Processor
    {
    public:
        explicit Envelope(EnvelopeSettings settings) noexcept;
        /// Prepare the block format and reset the envelope.
        /// @param spec Sample rate, block capacity, and channel configuration.
        /// @return True when the format and envelope settings were accepted.
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) noexcept override;
        /// Return to the idle stage with the gate closed.
        void reset() noexcept override;
        /// Query signal inputs.
        /// @return Metadata for the optional gate signal.
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override;

        /// Render and advance one frame using the same gate semantics as process().
        /// @param gate Whether the gate is open for this frame.
        [[nodiscard]] core::Sample next(bool gate) noexcept;

        /// The optional gate opens at finite values above zero. Transitions precede rendering.
        /// A rising edge attacks from the current level. A falling edge releases AR and ADSR.
        /// Each positive-length stage reaches its target after its duration in frame intervals.
        /// Zero-length stages take effect on the edge or boundary frame itself.
        /// @param context Timing and length of the block.
        /// @param block Destination overwritten on every channel.
        /// @param signals Optional gate signal.
        /// @return True when the block was rendered.
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        enum class Stage { idle, attack, decay, sustain, release };
        void enter(Stage stage, core::SampleCount duration, double target) noexcept;
        void settle() noexcept;
        void advance() noexcept;

        EnvelopeSettings settings_;
        std::optional<core::ProcessingSpec> spec_;
        Stage stage_ = Stage::idle;
        bool gate_open_ = false;
        core::SampleCount elapsed_ = 0;
        core::SampleCount duration_ = 0;
        double level_ = 0.0;
        double start_ = 0.0;
        double target_ = 0.0;
    };
}
