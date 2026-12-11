#pragma once

#include <hum/dsp/Processor.hpp>
#include <hum/dsp/Random.hpp>

#include <array>
#include <cstdint>

namespace hum::dsp
{
    /// Waveform or noise source emitted by a generator.
    enum class GeneratorShape
    {
        /// Unfiltered pseudorandom noise.
        white_noise,
        /// Noise shaped toward equal power per octave.
        pink_noise,
        /// Leaky integrated noise with emphasis at low frequencies.
        brown_noise,
        /// Emit the configured amplitude once after reset, then silence.
        impulse,
        /// A constant sample equal to the amplitude setting.
        constant
    };

    /// Mono source replicated to every channel. Instances have independent processing state.
    class Generator final : public Processor
    {
    public:
        /// Configure a shape, per-instance noise seed, and finite amplitude multiplier.
        /// @param shape Source to generate.
        /// @param seed Initial state for the per-instance noise sequence.
        /// @param amplitude Finite output multiplier.
        explicit Generator(GeneratorShape shape, std::uint64_t seed = 0,
                           core::Sample amplitude = 1.0f) noexcept;

        /// Validate configuration and restart the generator.
        /// @param spec Sample rate, block capacity, and channel configuration.
        /// @return True when the format and generator settings were accepted.
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) noexcept override;
        /// Restore the seed, clear filter history, and rearm the impulse.
        void reset() noexcept override;
        /// Query modulation inputs.
        /// @return An empty span because the generator has no signal inputs.
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override;
        /// Overwrite a prepared block. The impulse fires on the first frame after reset.
        /// @param context Timing and length of the block.
        /// @param block Destination overwritten on every channel.
        /// @param signals Empty span. The generator has no signal inputs.
        /// @return True when the block was rendered.
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        [[nodiscard]] double next_sample() noexcept;

        GeneratorShape shape_;
        std::uint64_t seed_;
        core::Sample amplitude_;
        Random random_;
        std::optional<core::ProcessingSpec> spec_;
        std::array<double, 6> pink_state_{};
        double previous_white_ = 0.0;
        double brown_state_ = 0.0;
        bool impulse_pending_ = true;
    };
}
