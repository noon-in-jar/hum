#pragma once

#include <hum/dsp/Processor.hpp>

#include <array>

namespace hum::dsp
{
    /// Gain formulas for amplitude and ring modulation.
    enum class AmplitudeModulationMode
    {
        /// Multiply by one plus the scaled modulator.
        amplitude,
        /// Multiply by the scaled modulator.
        ring,
    };

    /// In-place amplitude or ring modulation, with a mono modulator shared across channels.
    class AmplitudeModulation final : public Processor
    {
    public:
        /// Depth is finite and nonnegative. Depth 1 is full modulation for a bipolar unit signal.
        explicit AmplitudeModulation(AmplitudeModulationMode mode, core::Sample depth = 1.0f) noexcept;
        /// Prepare the block format and validate the modulation settings.
        /// @param spec Sample rate, block capacity, and channel configuration.
        /// @return True when the settings were accepted.
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) noexcept override;
        /// Reset processing state. This processor has no sample history.
        void reset() noexcept override;
        /// Query signal inputs.
        /// @return Metadata for the optional modulator.
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override;

        /// The optional modulator defaults to zero. A finite input m gives gain 1 + depth*m
        /// in amplitude mode or depth*m in ring mode. Output saturates at finite Sample limits.
        /// @param context Timing and length of the block.
        /// @param block Audio to modulate in place.
        /// @param signals Optional mono modulator.
        /// @return True when the block was processed.
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        AmplitudeModulationMode mode_;
        core::Sample depth_;
        std::optional<core::ProcessingSpec> spec_;
    };

    /// A weighted connection from a source to a destination.
    struct ModulationRoute
    {
        /// Index into the source views supplied for rendering.
        std::size_t source;
        /// Index of the destination to which the scaled source is added.
        std::size_t destination;
        /// Signed multiplier in destination units per unit of source.
        core::Sample depth;
    };

    /// Fixed-capacity additive routing. Hosts supply source views and render each destination
    /// into its own scratch storage before passing it on to a processor.
    class ModulationMatrix
    {
    public:
        /// Maximum number of addressable sources.
        static constexpr std::size_t max_sources = 32;
        /// Maximum number of addressable destinations.
        static constexpr std::size_t max_destinations = 32;
        /// Maximum number of configured routes.
        static constexpr std::size_t max_routes = 64;

        /// Copy routes. Invalid indices, non-finite depths, or excess routes leave the matrix intact.
        /// @param routes Source and destination indices with signed depths.
        /// @return True when the routing table was replaced.
        [[nodiscard]] bool configure(std::span<const ModulationRoute> routes) noexcept;

        /// Sum base and routed source values, and clamp the result once to [minimum, maximum].
        /// Non-finite signal values contribute zero. Only referenced sources need to cover the block.
        /// Output storage must be separate from all borrowed signal samples.
        /// @param destination Index of the destination to render.
        /// @param context Timing and length of the block.
        /// @param base Base signal before modulation.
        /// @param sources Source views indexed by the configured routes.
        /// @param minimum Lower clamp bound.
        /// @param maximum Upper clamp bound.
        /// @param output Destination with one sample per frame.
        /// @return True when the destination was rendered.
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
    /// @param input Signal to sample.
    /// @param first_frame Absolute frame of the first output sample.
    /// @param period Audio frames between output samples.
    /// @param output Caller-owned storage with one element per output value.
    /// @return A view of the converted output, or no value if conversion fails.
    [[nodiscard]] std::optional<SignalView> convert_signal_rate(
        SignalView input, core::SampleCount first_frame, core::SampleCount period,
        std::span<core::Sample> output) noexcept;
}
