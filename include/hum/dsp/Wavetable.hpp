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
        /// Can throw on allocation failure.
        /// @param samples A period of samples excluding the duplicate endpoint.
        /// @return The immutable table, or null for invalid samples.
        [[nodiscard]] static std::shared_ptr<const Wavetable> create(std::span<const core::Sample> samples);

        /// Linearly interpolate at a phase in cycles, wrapping across the last sample.
        /// Non-finite phase returns zero.
        /// @param cycles Lookup phase in cycles.
        [[nodiscard]] core::Sample lookup(double cycles) const noexcept;

    private:
        explicit Wavetable(std::span<const core::Sample> samples);
        const std::vector<core::Sample> samples_;
    };

    /// Immutable octave-spaced levels made by truncating the spectrum of one period.
    class BandLimitedWavetable
    {
    public:
        /// Maximum number of samples in the input period.
        static constexpr std::size_t max_table_size = 65536;

        /// Prepare a power-of-two period of 2 to max_table_size samples in [-1, 1].
        /// This control-path call can allocate.
        /// @param samples A power-of-two period of samples excluding the duplicate endpoint.
        /// @return The prepared table, or null for invalid input.
        [[nodiscard]] static std::shared_ptr<const BandLimitedWavetable> create(
            std::span<const core::Sample> samples);

        /// Read at a phase in cycles and signed frequency in cycles per output sample.
        /// Invalid arguments produce silence. Adjacent levels crossfade near their cutoffs.
        /// @param cycles Lookup phase in cycles.
        /// @param increment Signed cycles per output sample.
        [[nodiscard]] core::Sample lookup(double cycles, double increment) const noexcept;

    private:
        struct Level
        {
            std::size_t harmonics;
            std::shared_ptr<const Wavetable> table;
        };
        explicit BandLimitedWavetable(std::vector<Level> levels);
        const std::vector<Level> levels_;
    };

    /// Stateful wavetable source. Construct and destroy it on the control path.
    /// With fixed tables, interpolation alone cannot prevent aliasing.
    class WavetableOscillator final : public Processor
    {
    public:
        /// Retain the immutable table for the oscillator's lifetime.
        explicit WavetableOscillator(std::shared_ptr<const Wavetable> table) noexcept;

        /// Construct an oscillator that selects levels according to its render frequency.
        /// @param table Shared table of frequency-dependent levels retained by the oscillator.
        [[nodiscard]] static WavetableOscillator band_limited(
            std::shared_ptr<const BandLimitedWavetable> table) noexcept;

        /// Prepare the block format and reset the oscillator phase.
        /// @param spec Sample rate, block capacity, and channel configuration.
        /// @return True when the table and format were accepted.
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) noexcept override;
        /// Reset the oscillator phase to zero.
        void reset() noexcept override;
        /// Set the phase for the next frame.
        /// @param cycles Phase in cycles, wrapped modulo one cycle.
        /// @return True when the phase was changed.
        [[nodiscard]] bool reset_phase(double cycles) noexcept;
        /// Query the phase before the next frame.
        /// @return Normalized phase in [0, 1).
        [[nodiscard]] double phase() const noexcept;
        /// Query signal inputs.
        /// @return Metadata for the frequency in hertz.
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override;

        /// Overwrite all channels using an optional signed frequency in hertz (default zero).
        /// Non-finite or out-of-Nyquist values emit silence and hold phase.
        /// @param context Timing and length of the block.
        /// @param block Destination overwritten on every channel.
        /// @param signals Optional signed frequency signal in hertz.
        /// @return True when the block was rendered.
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        std::shared_ptr<const Wavetable> table_;
        std::shared_ptr<const BandLimitedWavetable> levels_;
        PhaseAccumulator phase_;
        std::optional<core::ProcessingSpec> spec_;
    };
}
