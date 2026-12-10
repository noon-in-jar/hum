#include <hum/dsp/Gain.hpp>
#include <hum/dsp/Processor.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::core;
    using namespace hum::dsp;

    TEST(ProcessorTest, SignalRatesUseAbsoluteFramePositions)
    {
        constexpr std::array<Sample, 3> values{1, 2, 3};
        constexpr auto scalar = SignalView::scalar(0.5f);
        EXPECT_EQ(scalar.rate(), SignalRate::scalar);
        EXPECT_EQ(scalar.value_at(99), 0.5f);

        EXPECT_FALSE(SignalView::control(values, 40, 0));
        const auto control = SignalView::control(values, 40, 3).value();
        EXPECT_EQ(control.rate(), SignalRate::control);
        EXPECT_FALSE(control.value_at(39));
        EXPECT_EQ(control.value_at(42), 1.0f);
        EXPECT_EQ(control.value_at(43), 2.0f);
        EXPECT_EQ(control.value_at(48), 3.0f);
        EXPECT_FALSE(control.value_at(49));
        EXPECT_TRUE(control.covers({48000, 42, 7}));
        EXPECT_FALSE(control.covers({48000, 42, 8}));

        const auto audio = SignalView::audio(values, 40);
        EXPECT_EQ(audio.rate(), SignalRate::audio);
        EXPECT_EQ(audio.value_at(41), 2.0f);
        EXPECT_FALSE(audio.value_at(43));
        EXPECT_TRUE(audio.covers({48000, 999, 0}));
    }

    TEST(ProcessorTest, GainRejectsInvalidPreparationAndBlocksBeforeWriting)
    {
        constexpr AudioChannels stereo{ChannelLayout::stereo, 2};
        AudioBuffer buffer;
        ASSERT_TRUE(buffer.prepare(stereo, 4));
        auto block = buffer.view();
        *block.sample(0, 0) = 0.125f;
        *block.sample(1, 3) = 0.25f;
        Gain gain;
        Processor& processor = gain;

        EXPECT_FALSE(processor.process({48000, 4, 4}, block));
        EXPECT_FALSE(processor.prepare({48000, 0, stereo}));
        EXPECT_FALSE(processor.prepare({48000, 4, {ChannelLayout::mono, 2}}));
        EXPECT_FALSE(processor.prepare({0, 4, stereo}));
        ASSERT_TRUE(processor.prepare({48000, 4, stereo}));
        EXPECT_FALSE(processor.prepare({48000, 0, stereo}));

        const auto parameters = processor.parameters();
        ASSERT_EQ(parameters.size(), 1u);
        EXPECT_EQ(parameters[0].id, "gain");
        EXPECT_EQ(parameters[0].unit, "linear");
        EXPECT_EQ(parameters[0].minimum, 0);
        EXPECT_EQ(parameters[0].maximum, 4);
        EXPECT_EQ(parameters[0].default_value, 1);

        constexpr std::array<Sample, 3> short_signal{2, 2, 2};
        const std::array incomplete{SignalView::audio(short_signal, 4)};
        constexpr std::array signals{SignalView::scalar(2), SignalView::scalar(1)};
        EXPECT_FALSE(processor.process({48000, 4, 4}, block, incomplete));
        EXPECT_FALSE(processor.process({48000, 4, 4}, block, signals));
        EXPECT_FALSE(processor.process({44100, 4, 4}, block));
        EXPECT_FALSE(processor.process({48000, 4, 3}, block));
        AudioBuffer mono;
        ASSERT_TRUE(mono.prepare({}, 4));
        EXPECT_FALSE(processor.process({48000, 4, 4}, mono.view()));
        EXPECT_EQ(*block.sample(0, 0), 0.125f);
        EXPECT_EQ(*block.sample(1, 3), 0.25f);

        ASSERT_TRUE(processor.process({48000, 4, 4}, block, std::span(signals).first<1>()));
        EXPECT_EQ(*block.sample(1, 3), 0.5f);
        processor.reset();
        ASSERT_TRUE(processor.process({48000, 10, 4}, block));
        EXPECT_EQ(*block.sample(1, 3), 0.5f);
        EXPECT_TRUE(processor.process({48000, 14, 0}, block.subview(4, 0).value()));
    }

    TEST(ProcessorTest, EquivalentRendersAcrossPartitionsAndStorageOrders)
    {
        constexpr AudioChannels stereo{ChannelLayout::stereo, 2};
        constexpr std::size_t frames = 29;
        constexpr SampleCount start = 107;
        std::array<Sample, frames> values{};
        for (std::size_t i = 0; i < frames; ++i)
            values[i] = static_cast<Sample>(i % 7) / 5.0f;

        const std::array signals{
            SignalView::scalar(0.37f),
            SignalView::control(values, start, 3).value(),
            SignalView::audio(values, start)
        };
        for (const auto signal : signals)
        {
            AudioBuffer planar, interleaved;
            ASSERT_TRUE(planar.prepare(stereo, frames));
            ASSERT_TRUE(interleaved.prepare(stereo, frames, SampleOrder::interleaved));
            for (std::size_t i = 0; i < frames; ++i)
            {
                *planar.view().sample(0, i) = *interleaved.view().sample(0, i) = values[i];
                *planar.view().sample(1, i) = *interleaved.view().sample(1, i) = -0.375f;
            }

            Gain whole, partitioned;
            ASSERT_TRUE(whole.prepare({48000, frames, stereo}));
            ASSERT_TRUE(partitioned.prepare({48000, 7, stereo}));
            const std::span parameter(&signal, 1);
            ASSERT_TRUE(whole.process({48000, start, frames}, planar.view(), parameter));

            std::size_t offset = 0;
            for (const std::size_t count : {3u, 7u, 0u, 1u, 7u, 6u, 5u})
            {
                const auto part = interleaved.view().subview(offset, count);
                ASSERT_TRUE(part);
                ASSERT_TRUE(partitioned.process({48000, start + offset, count}, *part, parameter));
                offset += count;
            }
            ASSERT_EQ(offset, frames);

            constexpr auto epsilon = std::numeric_limits<Sample>::epsilon();
            for (std::size_t channel = 0; channel < stereo.count; ++channel)
            {
                for (std::size_t i = 0; i < frames; ++i)
                {
                    const auto expected = *planar.view().sample(channel, i);
                    const auto actual = *interleaved.view().sample(channel, i);
                    EXPECT_TRUE(std::isfinite(actual));
                    EXPECT_NEAR(actual, expected, 4 * epsilon * std::max(1.0f, std::abs(expected)));
                    const auto input = channel == 0 ? values[i] : -0.375f;
                    EXPECT_FLOAT_EQ(actual, input * signal.value_at(start + i).value());
                }
            }
        }
    }

    TEST(ProcessorTest, GainProducesFiniteNormalSamplesOrPositiveZero)
    {
        constexpr auto max = std::numeric_limits<Sample>::max();
        constexpr auto min = std::numeric_limits<Sample>::min();
        constexpr auto tiny = std::numeric_limits<Sample>::denorm_min();
        constexpr auto inf = std::numeric_limits<Sample>::infinity();
        constexpr auto nan = std::numeric_limits<Sample>::quiet_NaN();

        std::array<Sample, 10> samples{max, -max, tiny, -tiny, min, inf, nan, 1, 1, 1};
        constexpr std::array<Sample, 10> gains{4, 4, 4, 4, 0.5f, 1, 1, nan, -1, inf};
        const std::array parameter{SignalView::audio(gains, 0)};
        Gain processor;
        ASSERT_TRUE(processor.prepare({48000, samples.size(), {}}));
        auto block = AudioView::create(samples, {}, samples.size(), SampleOrder::planar).value();
        ASSERT_TRUE(processor.process({48000, 0, samples.size()}, block, parameter));
        EXPECT_EQ(samples[0], max);
        EXPECT_EQ(samples[1], -max);
        for (std::size_t i = 2; i < samples.size(); ++i)
        {
            EXPECT_EQ(samples[i], 0);
            EXPECT_FALSE(std::signbit(samples[i]));
        }
    }
}
