#include <hum/dsp/Oscillator.hpp>

#include <hum/dsp/Constants.hpp>

#include <array>
#include <cmath>
#include <limits>
#include <numeric>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::core;
    using namespace hum::dsp;

    TEST(OscillatorTest, PhaseAccumulatorWrapsAndPreservesStateOnInvalidInput)
    {
        PhaseAccumulator phase;
        EXPECT_EQ(phase.phase(), 0.0);
        ASSERT_TRUE(phase.reset(-1.25));
        EXPECT_EQ(phase.phase(), 0.75);
        ASSERT_TRUE(phase.advance(0.5));
        EXPECT_EQ(phase.phase(), 0.25);
        ASSERT_TRUE(phase.advance(-0.5));
        EXPECT_EQ(phase.phase(), 0.75);
        EXPECT_FALSE(phase.advance(0.5001));
        EXPECT_FALSE(phase.advance(-0.5001));
        EXPECT_FALSE(phase.advance(std::numeric_limits<double>::quiet_NaN()));
        EXPECT_FALSE(phase.reset(std::numeric_limits<double>::infinity()));
        EXPECT_EQ(phase.phase(), 0.75);

        ASSERT_TRUE(phase.reset());
        ASSERT_TRUE(phase.advance(-std::numeric_limits<double>::epsilon() / 4.0));
        EXPECT_EQ(phase.phase(), std::nextafter(1.0, 0.0));
    }

    TEST(OscillatorTest, ReferenceWaveformsAndSampledDc)
    {
        constexpr Sample diagonal = 0.7071067811865475f;
        struct Reference
        {
            Waveform waveform;
            std::array<Sample, 8> values;
            Sample dc;
        };
        constexpr Reference references[] = {
            {Waveform::sine, {0, diagonal, 1, diagonal, 0, -diagonal, -1, -diagonal}, 0},
            {Waveform::triangle, {-1, -0.5f, 0, 0.5f, 1, 0.5f, 0, -0.5f}, 0},
            {Waveform::saw, {-1, -0.75f, -0.5f, -0.25f, 0, 0.25f, 0.5f, 0.75f}, -0.125f},
            {Waveform::square, {1, 1, 1, 1, -1, -1, -1, -1}, 0},
            {Waveform::pulse, {1, 1, -1, -1, -1, -1, -1, -1}, -0.5f}
        };
        constexpr std::array signals{SignalView::scalar(6000), SignalView::scalar(0.25f)};
        for (const auto& reference : references)
        {
            std::array<Sample, 8> samples{};
            auto block = AudioView::create(samples, {}, samples.size(), SampleOrder::planar).value();
            Oscillator oscillator(reference.waveform);
            Processor& processor = oscillator;
            ASSERT_TRUE(processor.prepare({48000, samples.size(), {}}));
            ASSERT_TRUE(processor.process({48000, 0, samples.size()}, block, signals));

            for (std::size_t i = 0; i < samples.size(); ++i)
                EXPECT_NEAR(samples[i], reference.values[i], 1e-7);
            EXPECT_NEAR(std::accumulate(samples.begin(), samples.end(), 0.0) / 8.0, reference.dc, 1e-7);
            EXPECT_EQ(oscillator.phase(), 0.0);
        }
    }

    TEST(OscillatorTest, ModulationAndPhaseResetAreIndependentOfBlockPartition)
    {
        constexpr AudioChannels stereo{ChannelLayout::stereo, 2};
        constexpr SampleCount start = 100;
        constexpr std::array<Sample, 8> frequencies{1, 1, -2, 0, 2, 1, 1, 0};
        constexpr std::array<Sample, 8> resets{-1, -1, -1, 0.5f, -1, 1, -1, -1};
        constexpr std::array<Sample, 8> expected{-1, -0.75f, -0.5f, 0, 0, -1, -0.75f, -0.5f};
        const std::array parameters{
            SignalView::audio(frequencies, start),
            SignalView::scalar(0.5f),
            SignalView::audio(resets, start)
        };

        AudioBuffer whole, split;
        ASSERT_TRUE(whole.prepare(stereo, frequencies.size()));
        ASSERT_TRUE(split.prepare(stereo, frequencies.size(), SampleOrder::interleaved));
        Oscillator first(Waveform::saw), second(Waveform::saw);
        ASSERT_TRUE(first.prepare({8, frequencies.size(), stereo}));
        ASSERT_TRUE(second.prepare({8, 3, stereo}));
        ASSERT_TRUE(first.process({8, start, frequencies.size()}, whole.view(), parameters));

        std::size_t offset = 0;
        for (const std::size_t size : {3u, 0u, 2u, 3u})
        {
            const auto part = split.view().subview(offset, size).value();
            ASSERT_TRUE(second.process({8, start + offset, size}, part, parameters));
            offset += size;
        }
        EXPECT_EQ(first.phase(), 0.25);
        EXPECT_EQ(second.phase(), first.phase());
        for (std::size_t channel = 0; channel < stereo.count; ++channel)
        {
            for (std::size_t i = 0; i < frequencies.size(); ++i)
            {
                EXPECT_EQ(*whole.view().sample(channel, i), expected[i]);
                EXPECT_EQ(*split.view().sample(channel, i), expected[i]);
            }
        }
    }

    TEST(OscillatorTest, NyquistInvalidFrequencyAndZeroFrequency)
    {
        constexpr Sample inf = std::numeric_limits<Sample>::infinity();
        constexpr Sample nan = std::numeric_limits<Sample>::quiet_NaN();
        constexpr std::array<Sample, 7> frequencies{4, -4, 5, -5, inf, nan, 0};
        const std::array signals{SignalView::audio(frequencies, 0)};
        std::array<Sample, frequencies.size()> samples{};
        const auto block = AudioView::create(samples, {}, samples.size(), SampleOrder::interleaved).value();

        Oscillator oscillator(Waveform::square);
        ASSERT_TRUE(oscillator.prepare({8, samples.size(), {}}));
        ASSERT_TRUE(oscillator.process({8, 0, samples.size()}, block, signals));
        const std::array<Sample, 7> expected{1, -1, 0, 0, 0, 0, 1};
        EXPECT_EQ(samples, expected);
        EXPECT_EQ(oscillator.phase(), 0.0);
    }

    TEST(OscillatorTest, SineTracksFrequencyAcrossManyCycles)
    {
        std::array<Sample, 4096> samples{};
        const auto block = AudioView::create(samples, {}, samples.size(), SampleOrder::planar).value();
        constexpr std::array signals{SignalView::scalar(440)};
        Oscillator oscillator;
        ASSERT_TRUE(oscillator.prepare({48000, samples.size(), {}}));
        ASSERT_TRUE(oscillator.process({48000, 0, samples.size()}, block, signals));
        for (std::size_t i = 0; i < samples.size(); ++i)
        {
            const double cycles = static_cast<double>(i) * 440.0 / 48000.0;
            ASSERT_NEAR(samples[i], std::sin(two_pi<double> * cycles), 1e-7);
        }
    }

    TEST(OscillatorTest, PulseWidthDefaultsAndClamps)
    {
        constexpr Sample nan = std::numeric_limits<Sample>::quiet_NaN();
        constexpr std::array<Sample, 5> widths{0, 1, -0.25f, 1.25f, nan};
        const std::array signals{SignalView::scalar(0), SignalView::audio(widths, 0)};
        std::array<Sample, widths.size()> samples{};
        const auto block = AudioView::create(samples, {}, samples.size(), SampleOrder::planar).value();
        Oscillator oscillator(Waveform::pulse);
        ASSERT_TRUE(oscillator.prepare({8, samples.size(), {}}));
        ASSERT_TRUE(oscillator.reset_phase(0.25));
        ASSERT_TRUE(oscillator.process({8, 0, samples.size()}, block, signals));
        const std::array<Sample, 5> expected{-1, 1, -1, 1, 1};
        EXPECT_EQ(samples, expected);
    }

    TEST(OscillatorTest, RejectsInvalidConfigurationAndPreservesPhase)
    {
        std::array<Sample, 2> samples{3, 4};
        const auto block = AudioView::create(samples, {}, samples.size(), SampleOrder::planar).value();
        Oscillator invalid(static_cast<Waveform>(-1));
        EXPECT_FALSE(invalid.prepare({8, 2, {}}));

        Oscillator oscillator(Waveform::saw);
        EXPECT_FALSE(oscillator.process({8, 0, 2}, block));
        ASSERT_TRUE(oscillator.prepare({8, 2, {}}));
        ASSERT_TRUE(oscillator.reset_phase(-0.25));
        EXPECT_FALSE(oscillator.prepare({0, 2, {}}));

        constexpr std::array<Sample, 1> partial{1};
        const std::array signals{SignalView::audio(partial, 3)};
        EXPECT_FALSE(oscillator.process({8, 3, 2}, block, signals));
        EXPECT_FALSE(oscillator.process({4, 3, 2}, block));
        EXPECT_EQ(oscillator.phase(), 0.75);
        EXPECT_EQ(samples[0], 3);
        EXPECT_EQ(samples[1], 4);

        ASSERT_TRUE(oscillator.process({8, 3, 2}, block));
        EXPECT_EQ(samples[0], 0.5f);
        EXPECT_EQ(samples[1], 0.5f);
        oscillator.reset();
        ASSERT_TRUE(oscillator.process({8, 5, 2}, block));
        EXPECT_EQ(samples[0], -1);
        EXPECT_EQ(samples[1], -1);
    }
}
