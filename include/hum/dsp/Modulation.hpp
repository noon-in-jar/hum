#pragma once

#include <hum/dsp/Processor.hpp>

#include <array>

namespace hum::dsp
{
    enum class AmplitudeModulationMode { amplitude, ring };

    /// In-place amplitude or ring modulation, with a mono modulator shared across channels.
    class AmplitudeModulation final : public Processor
    {
    public:
        /// Depth is finite and nonnegative. Depth 1 is full modulation for a bipolar unit signal.
        explicit AmplitudeModulation(AmplitudeModulationMode mode, core::Sample depth = 1.0f) noexcept;
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) noexcept override;
        void reset() noexcept override;
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override;

        /// The optional modulator defaults to zero. A finite input m gives gain 1 + depth*m
        /// in amplitude mode or depth*m in ring mode. Output saturates at finite Sample limits.
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        AmplitudeModulationMode mode_;
        core::Sample depth_;
        std::optional<core::ProcessingSpec> spec_;
    };

    struct ModulationRoute
    {
        std::size_t source;
        std::size_t destination;
        /// Signed multiplier in destination units per unit of source.
        core::Sample depth;
    };

    /// Fixed-capacity additive routing. Hosts supply source views and render each destination
    /// into its own scratch storage before passing it on to a processor.
    class ModulationMatrix
    {
    public:
        static constexpr std::size_t max_sources = 32;
        static constexpr std::size_t max_destinations = 32;
        static constexpr std::size_t max_routes = 64;

        /// Copy routes. Invalid indices, non-finite depths, or excess routes leave the matrix intact.
        [[nodiscard]] bool configure(std::span<const ModulationRoute> routes) noexcept;

        /// Sum base and routed source values, and clamp the result once to [minimum, maximum].
        /// Non-finite signal values contribute zero. Only referenced sources need to cover the block.
        /// Output storage must be separate from all borrowed signal samples.
        [[nodiscard]] bool render(std::size_t destination, core::ProcessingContext context, SignalView base,
                                  std::span<const SignalView> sources, core::Sample minimum,
                                  core::Sample maximum, std::span<core::Sample> output) const noexcept;

    private:
        std::array<ModulationRoute, max_routes> routes_{};
        std::size_t route_count_ = 0;
    };

    /// Sample at first_frame + i*period, without filtering. A period of one produces audio
    /// rate output. Longer periods produce held control output. The host aligns the tick grid
    /// across calls and keeps input and output storage separate.
    [[nodiscard]] std::optional<SignalView> convert_signal_rate(
        SignalView input, core::SampleCount first_frame, core::SampleCount period,
        std::span<core::Sample> output) noexcept;
}
