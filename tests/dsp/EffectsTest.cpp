#include <hum/dsp/Constants.hpp>
#include <hum/dsp/Effects.hpp>

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <limits>

namespace
{
    using namespace hum::core;
    using namespace hum::dsp;

    constexpr AudioChannels stereo{ChannelLayout::stereo, 2};

    TEST(Effects, FractionalHistoryWrapsAndRejectsOversizedPreparation)
    {
        DelayLine line;
        ASSERT_TRUE(line.prepare(2));
        line.push(1);
        EXPECT_FLOAT_EQ(line.read(1.5), 0.5f);
        line.push(3);
        EXPECT_FLOAT_EQ(line.read(2), 1);
        EXPECT_FALSE(line.prepare(DelayLine::max_delay_frames + 1));
        EXPECT_EQ(line.capacity(), 2u);
        line.push(5);
        EXPECT_FLOAT_EQ(line.read(1.5), 4);
        line.reset();
        EXPECT_FLOAT_EQ(line.read(2), 0);
    }

    TEST(Effects, EchoImpulseAndPingPongFeedback)
    {
        Delay delay({0.0025, 0, 0, 0, 1, false});
        AudioBuffer buffer;
        ASSERT_TRUE(buffer.prepare({}, 8));
        ASSERT_TRUE(delay.prepare({1000, 8, {}}));
        *buffer.view().sample(0, 0) = 1;
        ASSERT_TRUE(delay.process({1000, 0, 8}, buffer.view()));
        EXPECT_FLOAT_EQ(*buffer.view().sample(0, 1), 0);
        EXPECT_FLOAT_EQ(*buffer.view().sample(0, 2), 0.5f);
        EXPECT_FLOAT_EQ(*buffer.view().sample(0, 3), 0.5f);
        EXPECT_FLOAT_EQ(*buffer.view().sample(0, 4), 0);

        Delay echo({0.002, 0, 0, 0.5, 1, true});
        ASSERT_TRUE(buffer.prepare(stereo, 8, SampleOrder::interleaved));
        ASSERT_TRUE(echo.prepare({1000, 8, stereo}));
        EXPECT_FALSE(echo.prepare({1000, 8, {}}));
        *buffer.view().sample(0, 0) = 1;
        ASSERT_TRUE(echo.process({1000, 0, 8}, buffer.view()));
        EXPECT_FLOAT_EQ(*buffer.view().sample(0, 2), 1);
        EXPECT_FLOAT_EQ(*buffer.view().sample(1, 2), 0);
        EXPECT_FLOAT_EQ(*buffer.view().sample(1, 4), 0.5f);
        EXPECT_FLOAT_EQ(*buffer.view().sample(0, 6), 0.25f);
    }

    TEST(Effects, ModulationAndPitchAreContinuousAcrossBlockBoundaries)
    {
        Delay chorus(DelaySettings::chorus());
        Delay flanger(DelaySettings::flanger());
        Phaser phaser;
        PitchShift pitch(1.5, 256);
        for (auto* processor : std::array<Processor*, 4>{&chorus, &flanger, &phaser, &pitch})
        {
            constexpr std::size_t frames = 4096;
            AudioBuffer whole;
            AudioBuffer split;
            ASSERT_TRUE(whole.prepare(stereo, frames));
            ASSERT_TRUE(split.prepare(stereo, frames, SampleOrder::interleaved));
            ASSERT_TRUE(processor->prepare({8000, frames, stereo}));
            for (std::size_t frame = 0; frame < frames; ++frame)
                for (std::size_t channel = 0; channel < 2; ++channel)
                {
                    const auto value = static_cast<Sample>(std::sin(static_cast<double>(frame) * 0.07));
                    *whole.view().sample(channel, frame) = value;
                    *split.view().sample(channel, frame) = value;
                }
            ASSERT_TRUE(processor->process({8000, 0, frames}, whole.view()));
            processor->reset();
            for (std::size_t offset = 0; offset < frames; offset += 64)
                ASSERT_TRUE(processor->process({8000, offset, 64}, *split.view().subview(offset, 64)));
            for (std::size_t frame = 0; frame < frames; ++frame)
                for (std::size_t channel = 0; channel < 2; ++channel)
                {
                    const auto actual = *split.view().sample(channel, frame);
                    EXPECT_TRUE(std::isfinite(actual));
                    EXPECT_EQ(actual, *whole.view().sample(channel, frame));
                    if (frame > 0)
                    {
                        EXPECT_LT(std::abs(actual - *split.view().sample(channel, frame - 1)), 0.25f);
                    }
                }
        }
    }

    TEST(Effects, PhaserPreservesImpulseEnergyAtConstantCutoff)
    {
        Phaser phaser({1000, 1000, 0, 1});
        AudioBuffer buffer;
        ASSERT_TRUE(buffer.prepare({}, 1024));
        ASSERT_TRUE(phaser.prepare({8000, 1024, {}}));
        *buffer.view().sample(0, 0) = 1;
        ASSERT_TRUE(phaser.process({8000, 0, 1024}, buffer.view()));
        double energy = 0;
        for (std::size_t frame = 0; frame < 1024; ++frame)
        {
            const double value = *buffer.view().sample(0, frame);
            energy += value * value;
        }
        EXPECT_NEAR(energy, 1, 1e-6);
    }

    TEST(Effects, ReverbDecayTimeStereoAndReset)
    {
        Reverb reverb({0.297, 0, 1});
        AudioBuffer buffer;
        ASSERT_TRUE(buffer.prepare(stereo, 2000));
        ASSERT_TRUE(reverb.prepare({1000, 2000, stereo}));
        *buffer.view().sample(0, 0) = 1;
        ASSERT_TRUE(reverb.process({1000, 0, 2000}, buffer.view()));
        const auto first = *buffer.view().sample(0, 30);
        EXPECT_FLOAT_EQ(first, 0.1875f);
        EXPECT_FLOAT_EQ(*buffer.view().sample(1, 30), 0);
        EXPECT_FLOAT_EQ(*buffer.view().sample(1, 31), 0.0625f);
        // This tap has no coincident arrivals at frame 330.
        EXPECT_NEAR(*buffer.view().sample(0, 330) / first, 0.001, 0.00008);
        for (std::size_t frame = 1500; frame < 2000; ++frame)
            EXPECT_LT(std::abs(*buffer.view().sample(0, frame)), 1e-12f);

        reverb.reset();
        ASSERT_TRUE(buffer.prepare(stereo, 2000));
        ASSERT_TRUE(reverb.process({1000, 2000, 2000}, buffer.view()));
        for (std::size_t frame = 0; frame < 2000; ++frame)
            for (std::size_t channel = 0; channel < 2; ++channel)
                EXPECT_FLOAT_EQ(*buffer.view().sample(channel, frame), 0);
    }

    TEST(Effects, DampedReverbIsStableAtMaximumDecay)
    {
        Reverb reverb({20, 0.99, 1});
        AudioBuffer buffer;
        ASSERT_TRUE(buffer.prepare({}, 48000));
        ASSERT_TRUE(reverb.prepare({1000, 48000, {}}));
        *buffer.view().sample(0, 0) = 1;
        ASSERT_TRUE(reverb.process({1000, 0, 48000}, buffer.view()));
        for (std::size_t frame = 0; frame < 48000; ++frame)
        {
            const auto value = *buffer.view().sample(0, frame);
            EXPECT_GE(value, 0);
            EXPECT_LE(value, 1);
            if (frame > 40000)
            {
                EXPECT_LT(value, 1e-6);
            }
        }
    }

    TEST(Effects, EnvelopeAttackAndReleaseTimeConstants)
    {
        EnvelopeFollower follower;
        ASSERT_TRUE(follower.prepare(1000, 0.01, 0.02));
        Sample level = 0;
        for (int frame = 0; frame < 10; ++frame)
            level = follower.process(-1);
        EXPECT_NEAR(level, 1 - std::exp(-1.0), 1e-6);
        for (int frame = 0; frame < 20; ++frame)
            level = follower.process(0);
        EXPECT_NEAR(level, (1 - std::exp(-1.0)) * std::exp(-1.0), 1e-6);
    }

    TEST(Effects, DynamicsStaticCurvesAndLinkedPeakLimit)
    {
        AudioBuffer buffer;
        ASSERT_TRUE(buffer.prepare(stereo, 2));
        Dynamics compressor({DynamicsMode::compressor, -20, 2, 0, 0});
        Dynamics limiter({DynamicsMode::limiter, -20, 1, 1, 0.1});
        Dynamics gate({DynamicsMode::gate, -20, 1, 0, 0});
        const auto run = [&](Dynamics& dynamics)
        {
            ASSERT_TRUE(dynamics.prepare({48000, 2, stereo}));
            *buffer.view().sample(0, 0) = -1;
            *buffer.view().sample(1, 0) = 0.5f;
            *buffer.view().sample(0, 1) = 0.05f;
            ASSERT_TRUE(dynamics.process({48000, 0, 2}, buffer.view()));
        };
        run(compressor);
        EXPECT_NEAR(*buffer.view().sample(0, 0), -std::sqrt(0.1), 1e-6);
        EXPECT_FLOAT_EQ(*buffer.view().sample(0, 1), 0.05f);
        run(limiter);
        EXPECT_FLOAT_EQ(*buffer.view().sample(0, 0), -0.1f);
        EXPECT_FLOAT_EQ(*buffer.view().sample(1, 0), 0.05f);
        run(gate);
        EXPECT_FLOAT_EQ(*buffer.view().sample(0, 0), -1);
        EXPECT_FLOAT_EQ(*buffer.view().sample(0, 1), 0);
    }

    TEST(Effects, NonlinearTransferAndHold)
    {
        AudioBuffer buffer;
        ASSERT_TRUE(buffer.prepare({}, 4));
        const auto view = buffer.view();
        constexpr std::array<Sample, 3> curve{-1, 0, 0.5f};
        Waveshaper shape(curve, 2);
        ASSERT_TRUE(shape.prepare({48000, 4, {}}));
        *view.sample(0, 0) = -2;
        *view.sample(0, 1) = 0.25f;
        *view.sample(0, 2) = 0.75f;
        ASSERT_TRUE(shape.process({48000, 0, 4}, view));
        EXPECT_FLOAT_EQ(*view.sample(0, 0), -1);
        EXPECT_FLOAT_EQ(*view.sample(0, 1), 0.25f);
        EXPECT_FLOAT_EQ(*view.sample(0, 2), 0.5f);

        Waveshaper saturation(2);
        ASSERT_TRUE(saturation.prepare({48000, 4, {}}));
        ASSERT_TRUE(saturation.process({48000, 0, 4}, view));
        EXPECT_NEAR(*view.sample(0, 1), std::tanh(0.5), 1e-6);

        Bitcrusher crusher(3, 2);
        ASSERT_TRUE(crusher.prepare({48000, 4, {}}));
        *view.sample(0, 0) = 0.4f;
        *view.sample(0, 1) = 0.9f;
        *view.sample(0, 2) = -1.5f;
        ASSERT_TRUE(crusher.process({48000, 0, 1}, *view.subview(0, 1)));
        ASSERT_TRUE(crusher.process({48000, 1, 3}, *view.subview(1, 3)));
        EXPECT_FLOAT_EQ(*view.sample(0, 0), 1.0f / 3);
        EXPECT_FLOAT_EQ(*view.sample(0, 1), 1.0f / 3);
        EXPECT_FLOAT_EQ(*view.sample(0, 2), -1);
        EXPECT_FLOAT_EQ(*view.sample(0, 3), -1);
    }

    TEST(Effects, PitchMeasuresRatiosAndVariableImpulseLatency)
    {
        constexpr std::size_t frames = 4096;
        AudioBuffer buffer;
        ASSERT_TRUE(buffer.prepare({}, frames));
        for (double ratio : {0.5, 1.5, 2.0})
        {
            PitchShift pitch(ratio, 256);
            ASSERT_TRUE(pitch.prepare({8000, frames, {}}));
            for (std::size_t frame = 0; frame < frames; ++frame)
                *buffer.view().sample(0, frame) = static_cast<Sample>(std::sin(two_pi<double>
                    * static_cast<double>(frame) / 16));
            ASSERT_TRUE(pitch.process({8000, 0, frames}, buffer.view()));
            std::size_t rising_crossings = 0;
            for (std::size_t frame = 257; frame <= 4000; ++frame)
                if (*buffer.view().sample(0, frame - 1) <= 0 && *buffer.view().sample(0, frame) > 0)
                    ++rising_crossings;
            EXPECT_NEAR(static_cast<double>(rising_crossings), 3744 * ratio / 16, 1);
        }

        PitchShift pitch(2, 258);
        ASSERT_TRUE(pitch.prepare({8000, frames, {}}));
        EXPECT_EQ(pitch.latency(), 130u);
        ASSERT_TRUE(buffer.prepare({}, frames));
        *buffer.view().sample(0, 0) = 1;
        ASSERT_TRUE(pitch.process({8000, 0, frames}, buffer.view()));
        for (std::size_t frame = 0; frame < 65; ++frame)
            EXPECT_EQ(*buffer.view().sample(0, frame), 0);
        EXPECT_GT(*buffer.view().sample(0, 65), 0.4f);
    }

    TEST(Effects, RejectsInvalidConfigurationAndKeepsOutputFinite)
    {
        const auto infinity = std::numeric_limits<Sample>::infinity();
        const auto nan = std::numeric_limits<Sample>::quiet_NaN();
        constexpr ProcessingSpec spec{48000, 256, stereo};
        EXPECT_FALSE(Delay({10, 0, 0, 0, 1, false}).prepare(spec));
        EXPECT_FALSE(Phaser({200, 30000, 0.5, 1}).prepare(spec));
        EXPECT_FALSE(Reverb({1, 1, 1}).prepare(spec));
        EXPECT_FALSE(Dynamics({DynamicsMode::compressor, nan, 4, 0, 0}).prepare(spec));
        EXPECT_FALSE(Waveshaper(infinity).prepare(spec));
        EXPECT_FALSE(Bitcrusher(0).prepare(spec));
        EXPECT_FALSE(PitchShift(0).prepare(spec));
        EXPECT_FALSE(StereoMix({nan, 0, 0, 1}).prepare(spec));

        AudioBuffer buffer;
        ASSERT_TRUE(buffer.prepare(stereo, 256));
        Delay delay;
        Phaser phaser;
        Reverb reverb;
        Dynamics dynamics;
        Waveshaper shape;
        Bitcrusher crusher;
        PitchShift shift(2, 32);
        StereoMix mix({4, 4, -4, -4});
        constexpr std::array signal{SignalView::scalar(1)};
        for (auto* processor : std::array<Processor*, 8>{
                 &delay, &phaser, &reverb, &dynamics, &shape, &crusher, &shift, &mix})
        {
            ASSERT_TRUE(processor->prepare(spec));
            for (std::size_t frame = 0; frame < 256; ++frame)
            {
                *buffer.view().sample(0, frame) = frame % 2 == 0 ? nan : infinity;
                *buffer.view().sample(1, frame) = std::numeric_limits<Sample>::max();
            }
            EXPECT_FALSE(processor->process({48000, 0, 256}, buffer.view(), signal));
            EXPECT_TRUE(std::isnan(*buffer.view().sample(0, 0)));
            ASSERT_TRUE(processor->process({48000, 0, 256}, buffer.view()));
            for (std::size_t frame = 0; frame < 256; ++frame)
                for (std::size_t channel = 0; channel < 2; ++channel)
                    EXPECT_TRUE(std::isfinite(*buffer.view().sample(channel, frame)));
        }
    }

    TEST(Effects, IdentityEqualPowerPanBalanceAndMatrix)
    {
        AudioBuffer buffer;
        ASSERT_TRUE(buffer.prepare(stereo, 1));
        const auto view = buffer.view();
        PitchShift pitch;
        ASSERT_TRUE(pitch.prepare({48000, 1, stereo}));
        EXPECT_EQ(pitch.latency(), 0u);
        *view.sample(0, 0) = 0.5f;
        *view.sample(1, 0) = -0.25f;
        ASSERT_TRUE(pitch.process({48000, 0, 1}, view));
        StereoMix identity;
        ASSERT_TRUE(identity.prepare({48000, 1, stereo}));
        ASSERT_TRUE(identity.process({48000, 0, 1}, view));
        EXPECT_FLOAT_EQ(*view.sample(0, 0), 0.5f);
        EXPECT_FLOAT_EQ(*view.sample(1, 0), -0.25f);

        for (double position : {-1.0, -0.5, 0.0, 0.5, 1.0})
        {
            StereoMix pan(StereoMatrix::pan(position));
            ASSERT_TRUE(pan.prepare({48000, 1, stereo}));
            *view.sample(0, 0) = *view.sample(1, 0) = 1;
            ASSERT_TRUE(pan.process({48000, 0, 1}, view));
            const double left = *view.sample(0, 0);
            const double right = *view.sample(1, 0);
            EXPECT_NEAR(left * left + right * right, 1, 1e-6);
            if (position == -1)
            {
                EXPECT_EQ(right, 0);
            }
            if (position == 1)
            {
                EXPECT_EQ(left, 0);
            }
        }

        StereoMix balance(StereoMatrix::balance(-0.5));
        ASSERT_TRUE(balance.prepare({48000, 1, stereo}));
        *view.sample(0, 0) = *view.sample(1, 0) = 1;
        ASSERT_TRUE(balance.process({48000, 0, 1}, view));
        EXPECT_FLOAT_EQ(*view.sample(0, 0), 1);
        EXPECT_FLOAT_EQ(*view.sample(1, 0), 0.5f);

        StereoMix swap({0, 1, 1, 0});
        ASSERT_TRUE(swap.prepare({48000, 1, stereo}));
        ASSERT_TRUE(swap.process({48000, 0, 1}, view));
        EXPECT_FLOAT_EQ(*view.sample(0, 0), 0.5f);
        EXPECT_FLOAT_EQ(*view.sample(1, 0), 1);
    }
}
