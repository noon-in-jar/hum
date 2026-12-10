#pragma once

#include <hum/core/AudioBuffer.hpp>
#include <hum/core/SampleRate.hpp>
#include <hum/core/Time.hpp>

#include <cstddef>
#include <limits>

namespace hum::core
{
    /// Timing of one block on the sample-frame timeline.
    struct ProcessingContext
    {
        /// Sample rate in frames per second.
        double sample_rate;
        /// Absolute index of the first frame, counted per channel.
        SampleCount sample_position;
        /// Number of frames in this block.
        std::size_t frames;

        /// Validate the rate and the exclusive end position.
        /// @return True when the rate is positive and the end position is representable.
        [[nodiscard]] constexpr bool valid() const noexcept
        {
            return is_valid_sample_rate(sample_rate)
                && frames <= std::numeric_limits<SampleCount>::max() - sample_position;
        }
    };

    /// Control-path configuration for an in-place processor.
    struct ProcessingSpec
    {
        /// Sample rate in frames per second.
        double sample_rate;
        /// Largest block the processor must handle.
        std::size_t max_frames;
        /// Expected channel layout and count.
        AudioChannels channels;

        /// Validate the preparation settings.
        /// @return True for a positive finite rate, valid channels, and a representable block capacity.
        [[nodiscard]] constexpr bool valid() const noexcept
        {
            return is_valid_sample_rate(sample_rate) && max_frames != 0 && channels.valid()
                && max_frames <= std::numeric_limits<std::size_t>::max() / sizeof(Sample) / channels.count;
        }

        /// Test a block against this configuration.
        /// @param context Timing and length of the block.
        /// @param block Writable view of the same block.
        /// @return True when rate, layout, lengths and timing all match.
        [[nodiscard]] constexpr bool accepts(ProcessingContext context, AudioView block) const noexcept
        {
            return valid() && context.valid() && context.sample_rate == sample_rate
                && context.frames <= max_frames && context.frames == block.frames()
                && block.channels() == channels;
        }
    };
}
