#pragma once

#include <hum/dsp/Biquad.hpp>
#include <hum/dsp/Envelope.hpp>
#include <hum/dsp/Oscillator.hpp>
#include <hum/dsp/Random.hpp>

#include <array>
#include <cstdint>

namespace hum::dsp
{
    /// Mono voice with one sine per harmonic. The first amplitude is the fundamental.
    class AdditiveVoice
    {
    public:
        /// Maximum number of additive harmonics.
        static constexpr std::size_t max_harmonics = 128;

        /// Copy amplitudes and reset phase. Invalid settings preserve the voice.
        /// @param sample_rate Output frames per second.
        /// @param amplitudes Harmonic amplitudes in ascending order, starting at the fundamental.
        /// @return True when the voice was configured.
        [[nodiscard]] bool prepare(double sample_rate, std::span<const core::Sample> amplitudes) noexcept;
        /// Reset the fundamental phase to zero.
        void reset() noexcept;
        /// Harmonics at or above Nyquist are omitted.
        /// @param hertz Fundamental frequency in hertz.
        [[nodiscard]] core::Sample next(double hertz) noexcept;

    private:
        std::array<core::Sample, max_harmonics> amplitudes_{};
        std::size_t count_ = 0;
        double sample_rate_ = 0.0;
        PhaseAccumulator phase_;
    };

    /// Settings for one sine phase-modulation operator.
    struct FmOperator
    {
        double ratio = 1.0; ///< Positive multiple of the fundamental.
        double index = 1.0; ///< Phase deviation in radians, within [-32, 32].
    };

    /// Sine carrier at the fundamental, modulated by a bank of parallel sine operators.
    class FmVoice
    {
    public:
        /// Maximum number of parallel modulation operators.
        static constexpr std::size_t max_operators = 16;

        /// Copy operator settings and reset all phases. An empty bank produces a sine.
        /// @param sample_rate Output frames per second.
        /// @param operators Modulation settings in bank order.
        /// @return True when the voice was configured.
        [[nodiscard]] bool prepare(double sample_rate, std::span<const FmOperator> operators) noexcept;
        /// Reset carrier and operator phases to zero.
        void reset() noexcept;
        /// Operators at or above Nyquist are omitted and hold phase. Sidebands can alias.
        /// @param hertz Fundamental frequency in hertz.
        [[nodiscard]] core::Sample next(double hertz) noexcept;

    private:
        std::array<FmOperator, max_operators> operators_{};
        std::array<PhaseAccumulator, max_operators> phases_{};
        std::size_t count_ = 0;
        double sample_rate_ = 0.0;
        PhaseAccumulator carrier_;
    };

    /// PolyBLEP oscillator into a fixed biquad, followed by a gate envelope.
    class SubtractiveVoice
    {
    public:
        /// Configure the oscillator, filter, and envelope.
        /// @param sample_rate Output frames per second.
        /// @param waveform Oscillator waveform.
        /// @param filter Design of the fixed biquad.
        /// @param envelope Gate envelope settings.
        /// @return True when the voice was configured.
        [[nodiscard]] bool prepare(double sample_rate, Waveform waveform, BiquadDesign filter,
                                   EnvelopeSettings envelope) noexcept;
        /// Reset the oscillator, filter history, and envelope.
        void reset() noexcept;
        /// Render and advance one frame.
        /// @param hertz Oscillator frequency in hertz.
        /// @param gate Whether the envelope gate is open.
        /// @param pulse_width Positive duty cycle for pulse waveforms.
        /// @return The filtered, envelope-scaled sample.
        [[nodiscard]] core::Sample next(double hertz, bool gate, double pulse_width = 0.5) noexcept;

    private:
        Oscillator oscillator_;
        Envelope envelope_{EnvelopeSettings{}};
        BiquadCoefficients filter_;
        double first_ = 0.0;
        double second_ = 0.0;
    };

    /// Configuration for one filtered white-noise layer.
    struct NoiseLayer
    {
        /// Design of the layer filter.
        BiquadDesign filter;
        /// Linear gain applied to the filtered layer.
        core::Sample gain = 1.0f;
        /// Initial state of the layer noise sequence.
        std::uint64_t seed = 0;
    };

    /// Parallel filtered white-noise layers followed by a gate envelope.
    class NoiseVoice
    {
    public:
        /// Maximum number of parallel noise layers.
        static constexpr std::size_t max_layers = 16;

        /// Configure the noise layers and envelope.
        /// @param sample_rate Output frames per second.
        /// @param layers Filter, gain, and seed for each layer.
        /// @param envelope Gate envelope settings.
        /// @return True when the voice was configured.
        [[nodiscard]] bool prepare(double sample_rate, std::span<const NoiseLayer> layers,
                                   EnvelopeSettings envelope) noexcept;
        /// Reset the envelope, filters, and each layer's seeded sequence.
        void reset() noexcept;
        /// Render and advance one frame.
        /// @param gate Whether the envelope gate is open.
        /// @return The envelope-scaled sum of the filtered layers.
        [[nodiscard]] core::Sample next(bool gate) noexcept;

    private:
        struct Layer
        {
            BiquadCoefficients filter;
            core::Sample gain = 0.0f;
            std::uint64_t seed = 0;
            Random random{0};
            double first = 0.0;
            double second = 0.0;
        };
        std::array<Layer, max_layers> layers_{};
        std::size_t count_ = 0;
        Envelope envelope_{EnvelopeSettings{}};
    };
}
