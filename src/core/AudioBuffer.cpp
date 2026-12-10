#include <hum/core/AudioBuffer.hpp>

#include <utility>

namespace hum::core
{
    AudioBuffer::AudioBuffer(AudioBuffer&& other) noexcept
    {
        *this = std::move(other);
    }

    AudioBuffer& AudioBuffer::operator=(AudioBuffer&& other) noexcept
    {
        if (this != &other)
        {
            samples_ = std::move(other.samples_);
            channels_ = std::exchange(other.channels_, AudioChannels{});
            frames_ = std::exchange(other.frames_, 0);
            order_ = std::exchange(other.order_, SampleOrder::planar);
        }
        return *this;
    }

    bool AudioBuffer::prepare(AudioChannels channels, std::size_t frames, SampleOrder order)
    {
        if (!channels.valid() || (order != SampleOrder::planar && order != SampleOrder::interleaved)
            || frames > samples_.max_size() / channels.count)
            return false;

        std::vector<Sample> replacement(frames * channels.count);
        samples_.swap(replacement);
        channels_ = channels;
        frames_ = frames;
        order_ = order;
        return true;
    }

    AudioView AudioBuffer::view() noexcept
    {
        return *AudioView::create(samples_, channels_, frames_, order_);
    }

    ConstAudioView AudioBuffer::view() const noexcept
    {
        return *ConstAudioView::create(samples_, channels_, frames_, order_);
    }
}
