#pragma once

#include <hum/dsp/Processor.hpp>

namespace hum::dsp
{
    enum class EnvelopeMode { ad, ar, adsr };
    enum class EnvelopeShape { linear, exponential };

    struct EnvelopeSettings
    {
        EnvelopeMode mode = EnvelopeMode::adsr;
        EnvelopeShape shape = EnvelopeShape::linear;
        core::SampleCount attack = 0;
        core::SampleCount decay = 0;
        core::Sample sustain = 1.0f;
        core::SampleCount release = 0;
    };

    /// Mono envelope replicated across output channels. Durations are in sample frames.
    class Envelope final : public Processor
    {
    public:
        explicit Envelope(EnvelopeSettings settings) noexcept;
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) noexcept override;
        void reset() noexcept override;
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override;

        /// Render and advance one frame using the same gate semantics as process().
        [[nodiscard]] core::Sample next(bool gate) noexcept;

        /// The optional gate opens at finite values above zero. Transitions precede rendering.
        /// A rising edge attacks from the current level. A falling edge releases AR and ADSR.
        /// Each positive-length stage reaches its target after its duration in frame intervals.
        /// Zero-length stages take effect on the edge or boundary frame itself.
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
