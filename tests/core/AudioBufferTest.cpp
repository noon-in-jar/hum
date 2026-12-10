#include <hum/core/AudioBuffer.hpp>
#include <hum/core/ProcessingContext.hpp>

#include <array>
#include <limits>
#include <utility>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::core;
    constexpr AudioChannels stereo{ChannelLayout::stereo, 2};

    TEST(AudioBufferTest, EmptyAndInvalidViews)
    {
        const auto empty = AudioView::create({}, stereo, 0, SampleOrder::planar);
        ASSERT_TRUE(empty);
        EXPECT_EQ(empty->frames(), 0u);
        EXPECT_EQ(empty->channels(), stereo);
        EXPECT_EQ(empty->sample(0, 0), nullptr);
        EXPECT_TRUE(empty->subview(0, 0));
        EXPECT_FALSE(empty->subview(1, 0));

        std::array<Sample, 8> storage{};
        constexpr auto max = std::numeric_limits<std::size_t>::max();
        EXPECT_FALSE(AudioView::create(storage, {ChannelLayout::stereo, 1}, 4, SampleOrder::planar));
        EXPECT_FALSE(AudioView::create(storage, {ChannelLayout::discrete, 0}, 4, SampleOrder::planar));
        EXPECT_FALSE(AudioView::create(storage, stereo, 4, static_cast<SampleOrder>(2)));
        EXPECT_FALSE(AudioView::create(storage, stereo, 4, SampleOrder::planar, 3));
        EXPECT_FALSE(AudioView::create(storage, stereo, 4, SampleOrder::interleaved, 1));
        EXPECT_FALSE(AudioView::create(storage, stereo, max, SampleOrder::interleaved));
        EXPECT_FALSE(AudioView::create(storage, stereo, 2, SampleOrder::interleaved, max));
        EXPECT_FALSE(AudioView::create(storage, {ChannelLayout::discrete, max}, 1, SampleOrder::planar));
    }

    TEST(AudioBufferTest, PaddedStorageAndNestedSubviews)
    {
        std::array<Sample, 11> planar{1, 2, 3, 4, -1, -1, -1, 5, 6, 7, 8};
        const auto view = AudioView::create(planar, stereo, 4, SampleOrder::planar, 7);
        ASSERT_TRUE(view);
        EXPECT_EQ(view->frame_stride(), 1u);
        EXPECT_EQ(view->channel_stride(), 7u);
        EXPECT_EQ(view->sample(2, 0), nullptr);
        EXPECT_EQ(view->sample(1, 4), nullptr);
        EXPECT_FALSE(view->subview(3, 2));
        EXPECT_FALSE(view->subview(1, std::numeric_limits<std::size_t>::max()));
        EXPECT_TRUE(view->subview(4, 0));
        const auto tail = view->subview(1, 3).value().subview(1, 2).value();
        EXPECT_EQ(*tail.sample(0, 0), 3.0f);
        EXPECT_EQ(*tail.as_const().sample(1, 1), 8.0f);
        *tail.sample(1, 0) = 17.0f;
        EXPECT_EQ(planar[9], 17.0f);
        EXPECT_EQ(planar[6], -1.0f);

        const std::array<Sample, 8> interleaved{1, 2, -1, 3, 4, -1, 5, 6};
        const auto interleaved_view = ConstAudioView::create(interleaved, stereo, 3, SampleOrder::interleaved, 3);
        ASSERT_TRUE(interleaved_view);
        EXPECT_EQ(interleaved_view->frame_stride(), 3u);
        EXPECT_EQ(interleaved_view->channel_stride(), 1u);
        EXPECT_EQ(*interleaved_view->subview(1, 2)->sample(1, 1), 6.0f);
    }

    TEST(AudioBufferTest, PreparationAndMovePreserveTheContract)
    {
        AudioBuffer buffer;
        EXPECT_EQ(buffer.view().frames(), 0u);
        ASSERT_TRUE(buffer.prepare({}, 5));
        EXPECT_EQ(buffer.view().channels(), AudioChannels{});
        EXPECT_EQ(*buffer.view().sample(0, 4), 0.0f);

        ASSERT_TRUE(buffer.prepare(stereo, 7, SampleOrder::interleaved));
        auto partial = buffer.view().subview(2, 3).value();
        *partial.sample(1, 2) = 0.75f;
        EXPECT_FALSE(buffer.prepare(stereo, std::numeric_limits<std::size_t>::max()));
        EXPECT_EQ(*partial.sample(1, 2), 0.75f);
        EXPECT_EQ(buffer.view().frames(), 7u);

        AudioBuffer destination(std::move(buffer));
        EXPECT_EQ(buffer.view().frames(), 0u);
        EXPECT_EQ(*std::as_const(destination).view().sample(1, 4), 0.75f);
        EXPECT_EQ(partial.sample(1, 2), destination.view().sample(1, 4));

        ASSERT_TRUE(buffer.prepare({}, 2));
        buffer = std::move(destination);
        EXPECT_EQ(destination.view().frames(), 0u);
        EXPECT_EQ(partial.sample(1, 2), buffer.view().sample(1, 4));
    }

    TEST(ProcessingContextTest, ValidatesTheTimeRangeAndPreparedFormat)
    {
        constexpr auto end = std::numeric_limits<SampleCount>::max();
        EXPECT_TRUE((ProcessingContext{48000, end - 1, 1}.valid()));
        EXPECT_TRUE((ProcessingContext{48000, end, 0}.valid()));
        EXPECT_FALSE((ProcessingContext{48000, end, 1}.valid()));
        EXPECT_FALSE((ProcessingContext{0, 0, 0}.valid()));
        EXPECT_FALSE((ProcessingContext{std::numeric_limits<double>::infinity(), 0, 0}.valid()));
        EXPECT_FALSE((ProcessingSpec{48000, 0, stereo}.valid()));
        EXPECT_FALSE((ProcessingSpec{48000, std::numeric_limits<std::size_t>::max(), stereo}.valid()));

        AudioBuffer buffer;
        ASSERT_TRUE(buffer.prepare(stereo, 8));
        const ProcessingSpec spec{48000, 4, stereo};
        EXPECT_TRUE(spec.accepts({48000, 19, 3}, buffer.view().subview(0, 3).value()));
        EXPECT_FALSE(spec.accepts({44100, 19, 3}, buffer.view().subview(0, 3).value()));
        EXPECT_FALSE(spec.accepts({48000, 19, 4}, buffer.view().subview(0, 3).value()));
        EXPECT_FALSE(spec.accepts({48000, 19, 8}, buffer.view()));
    }
}
