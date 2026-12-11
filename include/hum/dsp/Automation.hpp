#pragma once

#include <hum/dsp/Processor.hpp>

#include <array>

namespace hum::dsp
{
    enum class RampShape { linear, exponential };

    /// An absolute-time ramp that holds its endpoints outside its interval.
    class Ramp
    {
    public:
        /// Exponential endpoints must be nonzero and have the same sign.
        /// Equal positions are allowed and step to the end value at that position.
        [[nodiscard]] static std::optional<Ramp> create(core::SampleCount first, core::SampleCount last,
                                                        core::Sample start, core::Sample end,
                                                        RampShape shape = RampShape::linear) noexcept;
        [[nodiscard]] core::Sample value_at(core::SampleCount frame) const noexcept;
        [[nodiscard]] bool render(core::ProcessingContext context, std::span<core::Sample> output) const noexcept;

    private:
        core::SampleCount first_{};
        core::SampleCount last_{};
        core::Sample start_{};
        core::Sample end_{};
        RampShape shape_{};
        double log_start_{};
        double log_end_{};
    };

    struct Breakpoint
    {
        core::SampleCount frame;
        core::Sample value;
        /// Shape of the segment that starts at this point. Ignored for the final point.
        RampShape shape = RampShape::linear;
    };

    /// An owned, bounded curve with strictly increasing breakpoint frames.
    /// Before configuration this curve returns zero.
    class BreakpointCurve
    {
    public:
        static constexpr std::size_t capacity = 64;
        /// Copy and validate points. Invalid input preserves the previous curve.
        [[nodiscard]] bool configure(std::span<const Breakpoint> points) noexcept;
        [[nodiscard]] core::Sample value_at(core::SampleCount frame) const noexcept;
        [[nodiscard]] bool render(core::ProcessingContext context, std::span<core::Sample> output) const noexcept;

    private:
        std::array<Ramp, capacity - 1> segments_{};
        std::array<core::SampleCount, capacity - 1> ends_{};
        std::size_t count_ = 0;
        core::Sample final_value_ = 0.0f;
    };

    /// One-pole smoother. The time constant is in seconds and zero bypasses smoothing.
    class OnePoleSmoother
    {
    public:
        [[nodiscard]] bool prepare(double sample_rate, double time_constant,
                                   core::Sample initial = 0.0f) noexcept;
        /// Restore the prepared initial value.
        void reset() noexcept;
        /// Consume one target per frame. Non-finite targets hold the current value.
        /// Input storage must be separate from output. Rejected blocks preserve history.
        [[nodiscard]] bool render(core::ProcessingContext context, SignalView target,
                                  std::span<core::Sample> output) noexcept;

    private:
        double sample_rate_ = 0.0;
        double blend_ = 0.0;
        double retained_ = 0.0;
        double state_ = 0.0;
        core::Sample initial_ = 0.0f;
    };
}
