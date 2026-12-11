#pragma once

#include <hum/dsp/Processor.hpp>
#include <hum/dsp/Random.hpp>

#include <array>
#include <cstdint>

namespace hum::dsp
{
    enum class GeneratorShape
    {
        white_noise,
        pink_noise,
        brown_noise,
        impulse,
        constant
    };

    /// Mono source replicated to every channel. Instances have independent processing state.
    class Generator final : public Processor
    {
    public:
        /// Configure a shape, per-instance noise seed, and finite amplitude multiplier.
        explicit Generator(GeneratorShape shape, std::uint64_t seed = 0,
                           core::Sample amplitude = 1.0f) noexcept;

        /// Validate configuration and restart the generator.
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) noexcept override;
        /// Restore the seed, clear filter history, and rearm the impulse.
        void reset() noexcept override;
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override;
        /// Overwrite a prepared block. The impulse fires on the first frame after reset.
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
