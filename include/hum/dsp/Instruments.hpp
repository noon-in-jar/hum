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
        static constexpr std::size_t max_harmonics = 128;

        /// Copy amplitudes and reset phase. Invalid settings preserve the voice.
        [[nodiscard]] bool prepare(double sample_rate, std::span<const core::Sample> amplitudes) noexcept;
        void reset() noexcept;
        /// Harmonics at or above Nyquist are omitted.
        [[nodiscard]] core::Sample next(double hertz) noexcept;

    private:
        std::array<core::Sample, max_harmonics> amplitudes_{};
        std::size_t count_ = 0;
        double sample_rate_ = 0.0;
        PhaseAccumulator phase_;
    };

    struct FmOperator
    {
        double ratio = 1.0; ///< Positive multiple of the fundamental.
        double index = 1.0; ///< Phase deviation in radians, within [-32, 32].
    };

    /// Sine carrier at the fundamental, modulated by a bank of parallel sine operators.
    class FmVoice
    {
    public:
        static constexpr std::size_t max_operators = 16;

        /// Copy operator settings and reset all phases. An empty bank produces a sine.
        [[nodiscard]] bool prepare(double sample_rate, std::span<const FmOperator> operators) noexcept;
        void reset() noexcept;
        /// Operators at or above Nyquist are omitted and hold phase. Sidebands can alias.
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
        [[nodiscard]] bool prepare(double sample_rate, Waveform waveform, BiquadDesign filter,
                                   EnvelopeSettings envelope) noexcept;
        void reset() noexcept;
        [[nodiscard]] core::Sample next(double hertz, bool gate, double pulse_width = 0.5) noexcept;

    private:
        Oscillator oscillator_;
        Envelope envelope_{EnvelopeSettings{}};
        BiquadCoefficients filter_;
        double first_ = 0.0;
        double second_ = 0.0;
    };

    struct NoiseLayer
    {
        BiquadDesign filter;
        core::Sample gain = 1.0f;
        std::uint64_t seed = 0;
    };

    /// Parallel filtered white-noise layers followed by a gate envelope.
    class NoiseVoice
    {
    public:
        static constexpr std::size_t max_layers = 16;

        [[nodiscard]] bool prepare(double sample_rate, std::span<const NoiseLayer> layers,
                                   EnvelopeSettings envelope) noexcept;
        /// Reset the envelope, filters, and each layer's seeded sequence.
        void reset() noexcept;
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
