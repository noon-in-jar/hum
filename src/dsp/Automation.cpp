#include <hum/dsp/Automation.hpp>

#include <algorithm>
#include <cmath>

namespace hum::dsp
{
    namespace
    {
        template<typename Curve>
        bool render_curve(const Curve& curve, core::ProcessingContext context,
                          std::span<core::Sample> output) noexcept
        {
            if (!context.valid() || output.size() != context.frames)
                return false;

            for (std::size_t i = 0; i < output.size(); ++i)
                output[i] = curve.value_at(context.sample_position + i);
            return true;
        }
    }

    std::optional<Ramp> Ramp::create(core::SampleCount first, core::SampleCount last,
                                    core::Sample start, core::Sample end, RampShape shape) noexcept
    {
        if (first > last || !core::is_finite(start) || !core::is_finite(end)
            || (shape != RampShape::linear && shape != RampShape::exponential))
            return std::nullopt;

        Ramp ramp;
        ramp.first_ = first;
        ramp.last_ = last;
        ramp.start_ = start;
        ramp.end_ = end;
        ramp.shape_ = shape;
        if (shape == RampShape::exponential)
        {
            if (start == 0.0f || end == 0.0f || std::signbit(start) != std::signbit(end))
                return std::nullopt;
            ramp.log_start_ = std::log(std::abs(static_cast<double>(start)));
            ramp.log_end_ = std::log(std::abs(static_cast<double>(end)));
        }
        return ramp;
    }

    core::Sample Ramp::value_at(core::SampleCount frame) const noexcept
    {
        if (frame >= last_)
            return end_;
        if (frame <= first_)
            return start_;

        const double position = static_cast<double>(frame - first_) / static_cast<double>(last_ - first_);
        if (shape_ == RampShape::linear)
            return static_cast<core::Sample>(std::lerp<double>(start_, end_, position));

        const double value = std::copysign(std::exp(std::lerp(log_start_, log_end_, position)), start_);
        const double low = std::min(start_, end_);
        const double high = std::max(start_, end_);
        return static_cast<core::Sample>(std::clamp(value, low, high));
    }

    bool Ramp::render(core::ProcessingContext context, std::span<core::Sample> output) const noexcept
    {
        return render_curve(*this, context, output);
    }

    bool BreakpointCurve::configure(std::span<const Breakpoint> points) noexcept
    {
        if (points.empty() || points.size() > capacity || !core::is_finite(points.back().value))
            return false;

        BreakpointCurve next;
        next.count_ = points.size() - 1;
        next.final_value_ = points.back().value;
        for (std::size_t i = 0; i < next.count_; ++i)
        {
            const auto& from = points[i];
            const auto& to = points[i + 1];
            if (from.frame >= to.frame)
                return false;
            const auto ramp = Ramp::create(from.frame, to.frame, from.value, to.value, from.shape);
            if (!ramp)
                return false;
            next.segments_[i] = *ramp;
            next.ends_[i] = to.frame;
        }
        *this = next;
        return true;
    }

    core::Sample BreakpointCurve::value_at(core::SampleCount frame) const noexcept
    {
        const auto end = ends_.begin() + static_cast<std::ptrdiff_t>(count_);
        const auto segment = std::upper_bound(ends_.begin(), end, frame);
        if (segment == end)
            return final_value_;
        return segments_[static_cast<std::size_t>(segment - ends_.begin())].value_at(frame);
    }

    bool BreakpointCurve::render(core::ProcessingContext context, std::span<core::Sample> output) const noexcept
    {
        return render_curve(*this, context, output);
    }

    bool OnePoleSmoother::prepare(double sample_rate, double time_constant, core::Sample initial) noexcept
    {
        if (!core::is_valid_sample_rate(sample_rate) || !core::is_finite(time_constant)
            || time_constant < 0.0 || !core::is_finite(initial))
            return false;

        const double samples = sample_rate * time_constant;
        if (samples == 0.0)
        {
            blend_ = 1.0;
            retained_ = 0.0;
        }
        else
        {
            const double inverse_samples = core::is_finite(samples)
                ? 1.0 / samples : (1.0 / sample_rate) / time_constant;
            blend_ = -std::expm1(-inverse_samples);
            retained_ = std::exp(-inverse_samples);
        }
        sample_rate_ = sample_rate;
        initial_ = initial;
        reset();
        return true;
    }

    void OnePoleSmoother::reset() noexcept
    {
        state_ = initial_;
    }

    bool OnePoleSmoother::render(core::ProcessingContext context, SignalView target,
                                std::span<core::Sample> output) noexcept
    {
        if (context.sample_rate != sample_rate_ || output.size() != context.frames || !target.covers(context))
            return false;

        for (std::size_t i = 0; i < output.size(); ++i)
        {
            const double value = *target.value_at(context.sample_position + i);
            if (core::is_finite(value))
            {
                if (blend_ <= 0.5)
                    state_ += blend_ * (value - state_);
                else
                    state_ = value + retained_ * (state_ - value);
            }
            output[i] = static_cast<core::Sample>(state_);
        }
        return true;
    }
}
