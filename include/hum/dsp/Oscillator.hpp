#pragma once

#include <hum/dsp/Processor.hpp>

#include <optional>
#include <span>

namespace hum::dsp
{
    /// Double-precision phase in cycles, maintained in [0, 1).
    class PhaseAccumulator
    {
    public:
        /// Query the current phase.
        /// @return Normalized phase in [0, 1).
        [[nodiscard]] double phase() const noexcept;

        /// Set the phase, wrapping finite values modulo one cycle.
        /// @param cycles Phase in cycles.
        /// @return True on success. A non-finite value leaves the phase unchanged.
        [[nodiscard]] bool reset(double cycles = 0.0) noexcept;

        /// Add a signed phase increment and wrap the result.
        /// @param cycles Increment in cycles in the closed interval [-0.5, 0.5].
        /// @return True on success. Invalid increments leave the phase unchanged.
        [[nodiscard]] bool advance(double cycles) noexcept;

    private:
        double phase_ = 0.0;
    };

    /// Basic waveform shapes.
    enum class Waveform
    {
        /// Sine starting at a rising zero crossing.
        sine,
        /// Triangle starting at its minimum and peaking at half a cycle.
        triangle,
        /// Rising saw starting at its minimum.
        saw,
        /// Square with a positive first half and negative second half.
        square,
        /// Square-like wave with an adjustable positive duty cycle.
        pulse
    };

    /// Select how discontinuities in saw, square and pulse are rendered.
    enum class BandLimiting
    {
        /// Render discontinuities directly.
        naive,
        /// Apply polynomial corrections near waveform discontinuities.
        poly_blep
    };

    /// Stateful oscillator that writes the same waveform to each output channel.
    /// Each frame evaluates phase after any reset and then advances by frequency / sample rate.
    class Oscillator final : public Processor
    {
    public:
        /// Select the waveform shape for this instance.
        /// @param waveform Shape used for all renders.
        explicit Oscillator(Waveform waveform = Waveform::sine) noexcept;

        /// Select the waveform shape and discontinuity treatment.
        explicit Oscillator(Waveform waveform, BandLimiting band_limiting) noexcept;

        /// Validate the shape and prepare the block format, starting at phase zero.
        /// @param spec Requested sample rate, block capacity, and channel configuration.
        /// @return True on success. Invalid configuration preserves the previous preparation.
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) noexcept override;

        /// Reset phase to zero while retaining the prepared format.
        void reset() noexcept override;

        /// Set the phase for the next frame, between calls to process.
        /// @param cycles Phase in cycles, wrapped modulo one cycle.
        /// @return True on success. A non-finite value leaves the phase unchanged.
        [[nodiscard]] bool reset_phase(double cycles) noexcept;

        /// Query the phase before the next frame.
        /// @return Normalized phase in [0, 1).
        [[nodiscard]] double phase() const noexcept;

        /// Discover the frequency, pulse width, phase reset, and phase offset parameters.
        /// @return Metadata in the order expected by process.
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override;

        /// Render and advance one frame. Invalid frequency emits silence and holds phase.
        /// @param hertz Signed oscillator frequency in hertz.
        /// @param pulse_width Positive duty cycle for pulse waveforms.
        /// @param phase_offset Lookup phase offset in cycles.
        [[nodiscard]] core::Sample next(double hertz, double pulse_width = 0.5,
                                        double phase_offset = 0.0) noexcept;

        /// Render into a prepared block without allocation.
        /// @param context Timing and length of the block.
        /// @param block Caller-owned output block, with any previous samples overwritten.
        /// @param signals Optional frequency in hertz, pulse width, phase reset, and phase offset in cycles.
        /// The phase offset affects waveform lookup only. Non-finite offsets are treated as zero.
        /// Signal storage must be separate from the writable block.
        /// @return True on success. Rejected blocks leave samples and phase unchanged.
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        Waveform waveform_;
        BandLimiting band_limiting_;
        PhaseAccumulator phase_;
        std::optional<core::ProcessingSpec> spec_;
    };
}
