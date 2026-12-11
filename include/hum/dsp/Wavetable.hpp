#pragma once

#include <hum/dsp/Oscillator.hpp>

#include <memory>
#include <vector>

namespace hum::dsp
{
    /// Immutable, owned samples of one period, excluding the duplicate endpoint.
    class Wavetable final
    {
    public:
        /// Copy at least two finite samples on the control path.
        /// Returns null for invalid samples and can throw on allocation failure.
        [[nodiscard]] static std::shared_ptr<const Wavetable> create(std::span<const core::Sample> samples);

        /// Linearly interpolate at a phase in cycles, wrapping across the last sample.
        /// Non-finite phase returns zero.
        [[nodiscard]] core::Sample lookup(double cycles) const noexcept;

    private:
        explicit Wavetable(std::span<const core::Sample> samples);
        const std::vector<core::Sample> samples_;
    };

    /// Stateful wavetable source. Construct and destroy it on the control path.
    /// With fixed tables, interpolation alone cannot prevent aliasing.
    class WavetableOscillator final : public Processor
    {
    public:
        /// Retain the immutable table for the oscillator's lifetime.
        explicit WavetableOscillator(std::shared_ptr<const Wavetable> table) noexcept;

        [[nodiscard]] bool prepare(core::ProcessingSpec spec) noexcept override;
        void reset() noexcept override;
        [[nodiscard]] bool reset_phase(double cycles) noexcept;
        [[nodiscard]] double phase() const noexcept;
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override;

        /// Overwrite all channels using an optional signed frequency in hertz (default zero).
        /// Non-finite or out-of-Nyquist values emit silence and hold phase.
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        std::shared_ptr<const Wavetable> table_;
        PhaseAccumulator phase_;
        std::optional<core::ProcessingSpec> spec_;
    };
}
