#pragma once

#include <hum/core/ProcessingContext.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace hum::dsp
{
    /// Timing of parameter values on the sample-frame timeline.
    enum class SignalRate
    {
        /// One value at every position.
        scalar,
        /// One held value per fixed interval.
        control,
        /// One value per sample frame.
        audio
    };

    /// Read-only parameter values. The caller keeps borrowed storage alive and unchanged.
    class SignalView
    {
    public:
        /// Use a scalar value across the entire timeline.
        /// @param value Parameter value.
        /// @return A view that stores the value by copy.
        [[nodiscard]] static constexpr SignalView scalar(core::Sample value) noexcept
        {
            return SignalView(SignalRate::scalar, value, {}, 0, 1);
        }

        /// Hold each control value for a fixed number of frames.
        /// @param values Borrowed values in chronological order.
        /// @param first_frame Absolute frame at which the first value becomes active.
        /// @param period Positive number of frames per value.
        /// @return A view, or no value for a zero period.
        [[nodiscard]] static constexpr std::optional<SignalView> control(
            std::span<const core::Sample> values, core::SampleCount first_frame,
            core::SampleCount period) noexcept
        {
            if (period == 0)
                return std::nullopt;
            return SignalView(SignalRate::control, 0, values, first_frame, period);
        }

        /// Use one borrowed value per frame.
        /// @param values Borrowed values in chronological order.
        /// @param first_frame Absolute frame of the first value.
        /// @return An audio-rate view.
        [[nodiscard]] static constexpr SignalView audio(std::span<const core::Sample> values,
                                                         core::SampleCount first_frame) noexcept
        {
            return SignalView(SignalRate::audio, 0, values, first_frame, 1);
        }

        /// Query the signal rate.
        /// @return The rate assigned when creating the view.
        [[nodiscard]] constexpr SignalRate rate() const noexcept { return rate_; }

        /// Read the value at an absolute position.
        /// @param frame Absolute frame index.
        /// @return The value, or no value outside the signal's coverage.
        [[nodiscard]] constexpr std::optional<core::Sample> value_at(core::SampleCount frame) const noexcept
        {
            if (rate_ == SignalRate::scalar)
                return value_;
            if (frame < first_frame_)
                return std::nullopt;
            const auto index = (frame - first_frame_) / period_;
            if (index >= values_.size())
                return std::nullopt;
            return values_[static_cast<std::size_t>(index)];
        }

        /// Determine whether every frame in a block has a value.
        /// @param context Timing and length of the block.
        /// @return True for a valid empty block or if all frames are covered.
        [[nodiscard]] constexpr bool covers(core::ProcessingContext context) const noexcept
        {
            return context.valid() && (context.frames == 0
                || (value_at(context.sample_position).has_value()
                    && value_at(context.sample_position + context.frames - 1).has_value()));
        }

    private:
        constexpr SignalView(SignalRate rate, core::Sample value, std::span<const core::Sample> values,
                             core::SampleCount first_frame, core::SampleCount period) noexcept
            : rate_(rate), value_(value), values_(values), first_frame_(first_frame), period_(period) {}

        SignalRate rate_;
        core::Sample value_;
        std::span<const core::Sample> values_;
        core::SampleCount first_frame_;
        core::SampleCount period_;
    };

    /// Parameter identity, unit, and bounded value domain.
    struct ParameterInfo
    {
        /// Stable parameter identifier.
        std::string_view id;
        /// Unit of the parameter value.
        std::string_view unit;
        /// Inclusive lower bound.
        core::Sample minimum;
        /// Inclusive upper bound.
        core::Sample maximum;
        /// Value used when the caller omits this parameter.
        core::Sample default_value;
    };

    /// Interface for an in-place, format-preserving DSP processor.
    /// Hosts serialize preparation, reset, and processing on each instance.
    class Processor
    {
    public:
        /// Destroy the processor and release its resources on the control path.
        virtual ~Processor() = default;

        /// Prepare resources and reset processing history on the control path.
        /// @param spec Requested sample rate, block capacity, and channel configuration.
        /// @return True on success. A rejected request leaves any previous preparation intact.
        [[nodiscard]] virtual bool prepare(core::ProcessingSpec spec) = 0;

        /// Clear processing history without discarding preparation or allocating.
        virtual void reset() noexcept = 0;

        /// Discover the parameter order used by process().
        /// @return Metadata that stays valid until the processor is destroyed.
        [[nodiscard]] virtual std::span<const ParameterInfo> parameters() const noexcept = 0;

        /// Process one block without allocation, locking, I/O, or exceptions.
        /// @param context Timing of the block.
        /// @param block Caller-owned samples to transform in place.
        /// @param signals Parameters in metadata order, with defaults for omitted trailing entries.
        /// Borrowed signal samples must stay separate from the writable block.
        /// @return True on success. Rejected blocks leave samples and processing history unchanged.
        [[nodiscard]] virtual bool process(core::ProcessingContext context, core::AudioView block,
                                           std::span<const SignalView> signals = {}) noexcept = 0;
    };
}
