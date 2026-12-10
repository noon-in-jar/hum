#pragma once

#include <concepts>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace hum::core
{
    /// One floating-point amplitude. Nominal full scale is [-1, 1].
    using Sample = float;

    /// Channel interpretation and order.
    enum class ChannelLayout
    {
        /// One mono channel.
        mono,
        /// Two channels in left, right order.
        stereo,
        /// Numbered channels with caller-defined meaning.
        discrete
    };

    /// Channel layout and number of channels per frame.
    struct AudioChannels
    {
        /// Channel interpretation.
        ChannelLayout layout = ChannelLayout::mono;
        /// Number of channels.
        std::size_t count = 1;

        /// Check that the count is consistent with the layout.
        /// @return True for a valid layout and positive count.
        [[nodiscard]] constexpr bool valid() const noexcept
        {
            switch (layout)
            {
            case ChannelLayout::mono: return count == 1;
            case ChannelLayout::stereo: return count == 2;
            case ChannelLayout::discrete: return count != 0;
            }
            return false;
        }

        /// Compare the channel layout and count.
        /// @param other Channel configuration to compare.
        /// @return True when both fields match.
        [[nodiscard]] constexpr bool operator==(const AudioChannels& other) const noexcept = default;
    };

    /// Sample storage order within a single contiguous allocation.
    enum class SampleOrder
    {
        /// Successive samples within each channel plane.
        planar,
        /// Successive channels within each frame.
        interleaved
    };

    /// Borrowed view of possibly padded planar or interleaved samples.
    /// The caller keeps the backing storage alive and stationary for the lifetime of the view.
    template<typename T>
        requires (std::same_as<T, Sample> || std::same_as<T, const Sample>)
    class BasicAudioView
    {
    public:
        /// Validate a view over a single region of caller-owned storage.
        /// @param storage Sample storage including any padding.
        /// @param channels Channel layout and count.
        /// @param frames Number of frames in the view.
        /// @param order Planar or interleaved storage.
        /// @param stride Distance in samples between planes or frames, with zero meaning packed.
        /// @return A view, or no value for an invalid configuration or insufficient storage.
        [[nodiscard]] static constexpr std::optional<BasicAudioView> create(
            std::span<T> storage, AudioChannels channels, std::size_t frames,
            SampleOrder order, std::size_t stride = 0) noexcept
        {
            if (!channels.valid() || (order != SampleOrder::planar && order != SampleOrder::interleaved))
                return std::nullopt;

            const bool planar = order == SampleOrder::planar;
            const auto inner = planar ? frames : channels.count;
            const auto outer = planar ? channels.count : frames;
            if (stride == 0)
                stride = inner;
            if (stride < inner)
                return std::nullopt;

            if (frames != 0)
            {
                if (storage.size() < inner || outer - 1 > (storage.size() - inner) / stride)
                    return std::nullopt;
                storage = storage.first((outer - 1) * stride + inner);
            }
            else
                storage = {};

            return BasicAudioView(storage, channels, frames, planar ? 1 : stride, planar ? stride : 1);
        }

        /// Query the channel layout and count.
        /// @return The channel configuration.
        [[nodiscard]] constexpr AudioChannels channels() const noexcept { return channels_; }

        /// Query the number of frames.
        /// @return The frame count.
        [[nodiscard]] constexpr std::size_t frames() const noexcept { return frames_; }

        /// Query the distance between successive frames.
        /// @return The frame stride in samples.
        [[nodiscard]] constexpr std::size_t frame_stride() const noexcept { return frame_stride_; }

        /// Query the distance between successive channels.
        /// @return The channel stride in samples.
        [[nodiscard]] constexpr std::size_t channel_stride() const noexcept { return channel_stride_; }

        /// Access one sample without extending the storage lifetime.
        /// @param channel Zero-based channel index.
        /// @param frame Zero-based frame index.
        /// @return A sample pointer, or null if either index is out of bounds.
        [[nodiscard]] constexpr T* sample(std::size_t channel, std::size_t frame) const noexcept
        {
            if (channel >= channels_.count || frame >= frames_)
                return nullptr;
            return storage_.data() + channel * channel_stride_ + frame * frame_stride_;
        }

        /// Borrow a range of frames with the original strides.
        /// @param first Zero-based starting frame.
        /// @param count Number of frames to borrow.
        /// @return A view, or no value if the range is out of bounds.
        [[nodiscard]] constexpr std::optional<BasicAudioView> subview(
            std::size_t first, std::size_t count) const noexcept
        {
            if (first > frames_ || count > frames_ - first)
                return std::nullopt;
            const auto storage = count == 0 ? std::span<T>{} : storage_.subspan(first * frame_stride_);
            return BasicAudioView(storage, channels_, count, frame_stride_, channel_stride_);
        }

        /// Borrow the same frames with read-only sample access.
        /// @return A const sample view with the same lifetime and strides.
        [[nodiscard]] constexpr BasicAudioView<const Sample> as_const() const noexcept
        {
            return BasicAudioView<const Sample>(storage_, channels_, frames_, frame_stride_, channel_stride_);
        }

    private:
        friend class BasicAudioView<Sample>;

        constexpr BasicAudioView(std::span<T> storage, AudioChannels channels, std::size_t frames,
                                 std::size_t frame_stride, std::size_t channel_stride) noexcept
            : storage_(storage), channels_(channels), frames_(frames),
              frame_stride_(frame_stride), channel_stride_(channel_stride) {}

        std::span<T> storage_;
        AudioChannels channels_;
        std::size_t frames_;
        std::size_t frame_stride_;
        std::size_t channel_stride_;
    };

    /// Borrowed audio samples with write access.
    using AudioView = BasicAudioView<Sample>;
    /// Borrowed audio samples with read-only access.
    using ConstAudioView = BasicAudioView<const Sample>;

    /// Owns packed audio samples. Prepare or destroy storage on the control path.
    /// Successful preparation and destruction invalidate views. A move transfers the storage
    /// and its views to the destination and leaves the source empty.
    class AudioBuffer
    {
    public:
        /// Start with zero frames and a mono layout.
        AudioBuffer() = default;

        /// Transfer ownership, leaving the source empty.
        /// @param other Source buffer.
        AudioBuffer(AudioBuffer&& other) noexcept;

        /// Replace this storage, invalidating its views, and leave the source empty.
        /// @param other Source buffer.
        /// @return This buffer.
        AudioBuffer& operator=(AudioBuffer&& other) noexcept;

        /// Replace storage with a zero-initialized buffer.
        /// @param channels Channel layout and count.
        /// @param frames Frame capacity.
        /// @param order Packed storage order.
        /// @return True on success. Invalid configuration leaves this buffer untouched.
        /// @throws std::bad_alloc if allocation fails.
        [[nodiscard]] bool prepare(AudioChannels channels, std::size_t frames,
                                   SampleOrder order = SampleOrder::planar);

        /// Borrow all prepared frames, including unused capacity.
        /// @return A writable view of this buffer.
        [[nodiscard]] AudioView view() noexcept;

        /// Borrow all prepared frames, including unused capacity.
        /// @return A read-only view of this buffer.
        [[nodiscard]] ConstAudioView view() const noexcept;

    private:
        std::vector<Sample> samples_;
        AudioChannels channels_{};
        std::size_t frames_ = 0;
        SampleOrder order_ = SampleOrder::planar;
    };
}
