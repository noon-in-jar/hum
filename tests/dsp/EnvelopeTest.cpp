#include <hum/dsp/Envelope.hpp>

#include <array>
#include <span>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::core;
    using namespace hum::dsp;

    TEST(EnvelopeTest, AdsrReleasesAndRetriggersFromCurrentLevelAcrossBlocks)
    {
        Envelope envelope({EnvelopeMode::adsr, EnvelopeShape::linear, 4, 2, 0.5f, 4});
        constexpr std::array<Sample, 17> gates{1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0};
        const std::array signals{SignalView::audio(gates, 18)};
        std::array<Sample, gates.size()> output{};
        const auto block = AudioView::create(output, {}, output.size(), SampleOrder::planar).value();
        ASSERT_TRUE(envelope.prepare({48000, output.size(), {}}));
        ASSERT_TRUE(envelope.process({48000, 18, 4}, block.subview(0, 4).value(), signals));
        ASSERT_TRUE(envelope.process({48000, 22, 7}, block.subview(4, 7).value(), signals));
        ASSERT_TRUE(envelope.process({48000, 29, 6}, block.subview(11, 6).value(), signals));
        EXPECT_EQ(output, (std::array<Sample, gates.size()>{
            0, 0.25f, 0.5f, 0.375f, 0.25f, 0.4375f, 0.625f, 0.8125f, 1, 0.75f, 0.5f,
            0.5f, 0.375f, 0.25f, 0.125f, 0, 0}));

        const auto split = output;
        envelope.reset();
        ASSERT_TRUE(envelope.process({48000, 18, output.size()}, block, signals));
        EXPECT_EQ(output, split);
    }

    TEST(EnvelopeTest, AdIgnoresFallingEdgeAndRequiresNewRisingEdge)
    {
        Envelope envelope({EnvelopeMode::ad, EnvelopeShape::linear, 0, 2});
        constexpr std::array<Sample, 8> gates{1, 0, 0, 1, 1, 1, 1, 1};
        const std::array signals{SignalView::audio(gates, 0)};
        std::array<Sample, gates.size()> output{};
        const auto block = AudioView::create(output, {}, output.size(), SampleOrder::planar).value();
        ASSERT_TRUE(envelope.prepare({48000, output.size(), {}}));
        ASSERT_TRUE(envelope.process({48000, 0, output.size()}, block, signals));
        EXPECT_EQ(output, (std::array<Sample, gates.size()>{1, 0.5f, 0, 1, 0.5f, 0, 0, 0}));
    }

    TEST(EnvelopeTest, ArUsesExponentialAttackAndHoldsPeakUntilInstantRelease)
    {
        Envelope envelope({EnvelopeMode::ar, EnvelopeShape::exponential, 2, 1, 0.1f, 0});
        std::array<Sample, 5> output{};
        const auto block = AudioView::create(output, {}, output.size(), SampleOrder::planar).value();
        constexpr std::array<Sample, 5> gates{1, 1, 1, 1, 0};
        const std::array signals{SignalView::audio(gates, 0)};
        ASSERT_TRUE(envelope.prepare({48000, output.size(), {}}));
        ASSERT_TRUE(envelope.process({48000, 0, output.size()}, block, signals));
        EXPECT_EQ(output[0], 0);
        EXPECT_NEAR(output[1], 0.924142f, 1e-6f);
        EXPECT_EQ(output[2], 1);
        EXPECT_EQ(output[3], 1);
        EXPECT_EQ(output[4], 0);
    }

    TEST(EnvelopeTest, ZeroLengthStagesSettleOnGateFrame)
    {
        Envelope envelope({EnvelopeMode::adsr, EnvelopeShape::exponential, 0, 0, 0.25f, 0});
        constexpr std::array<Sample, 3> gates{1, 0, 1};
        const std::array signals{SignalView::audio(gates, 0)};
        std::array<Sample, gates.size()> output{};
        const auto block = AudioView::create(output, {}, output.size(), SampleOrder::planar).value();
        ASSERT_TRUE(envelope.prepare({48000, output.size(), {}}));
        EXPECT_FALSE(envelope.process({48000, 1, output.size()}, block, signals));
        ASSERT_TRUE(envelope.process({48000, 0, output.size()}, block, signals));
        EXPECT_EQ(output, (std::array<Sample, gates.size()>{0.25f, 0, 0.25f}));
    }
}
