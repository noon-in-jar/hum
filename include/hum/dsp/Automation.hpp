#pragma once

#include <hum/dsp/Processor.hpp>

#include <array>

namespace hum::dsp
{
    /// Interpolation between ramp endpoints.
    enum class RampShape
    {
        /// Interpolate with a constant slope.
        linear,
        /// Interpolate with a constant ratio.
        exponential,
    };

    /// An absolute-time ramp that holds its endpoints outside its interval.
    class Ramp
    {
    public:
        /// Exponential endpoints must be nonzero and have the same sign.
        /// Equal positions are allowed and step to the end value at that position.
        /// @param shape Interpolation between endpoint values.
        /// @return The ramp, or no value for invalid endpoints or shape.
        [[nodiscard]] static std::optional<Ramp> create(core::SampleCount first, core::SampleCount last,
                                                        core::Sample start, core::Sample end,
                                                        RampShape shape = RampShape::linear) noexcept;
        /// Evaluate the ramp at an absolute frame.
        /// @param frame Absolute sample frame.
        /// @return The interpolated or held endpoint value.
        [[nodiscard]] core::Sample value_at(core::SampleCount frame) const noexcept;
        /// Write the ramp over an absolute-time block.
        /// @param context Block time and frame count.
        /// @param output Destination with one sample per frame.
        /// @return True when the output was written.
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

    /// An automation value at an absolute sample frame.
    struct Breakpoint
    {
        /// Absolute sample frame of the breakpoint.
        core::SampleCount frame;
        /// Value at the breakpoint.
        core::Sample value;
        /// Shape of the segment that starts at this point. Ignored for the final point.
        RampShape shape = RampShape::linear;
    };

    /// An owned, bounded curve with strictly increasing breakpoint frames.
    /// Before configuration this curve returns zero.
    class BreakpointCurve
    {
    public:
        /// Maximum number of breakpoints in one curve.
        static constexpr std::size_t capacity = 64;
        /// Copy and validate points. Invalid input preserves the previous curve.
        /// @param points Breakpoints in strictly increasing frame order.
        /// @return True when the curve was replaced.
        [[nodiscard]] bool configure(std::span<const Breakpoint> points) noexcept;
        /// Evaluate the curve at an absolute frame.
        /// @param frame Absolute sample frame.
        /// @return The interpolated or held value, or zero before configuration.
        [[nodiscard]] core::Sample value_at(core::SampleCount frame) const noexcept;
        /// Write the curve over an absolute-time block.
        /// @param context Block time and frame count.
        /// @param output Destination with one sample per frame.
        /// @return True when the output was written.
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
        /// Configure and initialize the smoother.
        /// @param sample_rate Frames per second.
        /// @param time_constant Smoothing time in seconds. Zero bypasses smoothing.
        /// @param initial Starting sample value.
        /// @return True when the settings were accepted.
        [[nodiscard]] bool prepare(double sample_rate, double time_constant,
                                   core::Sample initial = 0.0f) noexcept;
        /// Restore the prepared initial value.
        void reset() noexcept;
        /// Consume one target per frame. Non-finite targets hold the current value.
        /// Input storage must be separate from output. Rejected blocks preserve history.
        /// @param context Timing and length of the block.
        /// @param target Target signal sampled once per frame.
        /// @param output Destination with one sample per frame.
        /// @return True when the block was rendered.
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
