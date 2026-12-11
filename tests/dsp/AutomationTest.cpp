#include <hum/dsp/Automation.hpp>

#include <array>
#include <cmath>
#include <limits>
#include <span>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::core;
    using namespace hum::dsp;

    TEST(AutomationTest, RampsHoldEndpointsAndRejectInvalidDomains)
    {
        const auto linear = Ramp::create(10, 14, -2, 2);
        ASSERT_TRUE(linear);
        EXPECT_EQ(linear->value_at(9), -2);
        EXPECT_EQ(linear->value_at(10), -2);
        EXPECT_EQ(linear->value_at(12), 0);
        EXPECT_EQ(linear->value_at(14), 2);
        EXPECT_EQ(linear->value_at(15), 2);

        const auto exponential = Ramp::create(10, 14, -1, -16, RampShape::exponential);
        ASSERT_TRUE(exponential);
        EXPECT_EQ(exponential->value_at(10), -1);
        EXPECT_FLOAT_EQ(exponential->value_at(12), -4);
        EXPECT_EQ(exponential->value_at(14), -16);
        EXPECT_FALSE(Ramp::create(10, 14, -1, 1, RampShape::exponential));
        EXPECT_FALSE(Ramp::create(10, 14, 0, 1, RampShape::exponential));

        const auto step = Ramp::create(10, 10, 1, 2);
        ASSERT_TRUE(step);
        EXPECT_EQ(step->value_at(9), 1);
        EXPECT_EQ(step->value_at(10), 2);
    }

    TEST(AutomationTest, BreakpointCurveIsContinuousAndIndependentOfBlockSegmentation)
    {
        constexpr SampleCount start = (SampleCount{1} << 63);
        constexpr std::array points{Breakpoint{start + 1, 0}, Breakpoint{start + 3, 1, RampShape::exponential},
                                    Breakpoint{start + 7, 16}};
        BreakpointCurve curve;
        ASSERT_TRUE(curve.configure(points));
        constexpr std::array invalid{Breakpoint{start, 1}, Breakpoint{start, 2}};
        EXPECT_FALSE(curve.configure(invalid));
        std::array<Sample, 9> output{}, split{};
        ASSERT_TRUE(curve.render({48000, start, 9}, output));
        ASSERT_TRUE(curve.render({48000, start, 3}, std::span(split).first(3)));
        ASSERT_TRUE(curve.render({48000, start + 3, 6}, std::span(split).subspan(3)));
        EXPECT_EQ(output, split);
        EXPECT_EQ(output, (std::array<Sample, 9>{0, 0, 0.5f, 1, 2, 4, 8, 16, 16}));
    }

    TEST(AutomationTest, SmootherPreservesHistoryAcrossBlocksAndHoldsOnInvalidInput)
    {
        OnePoleSmoother smoother;
        ASSERT_TRUE(smoother.prepare(4, 1));
        const auto signal = SignalView::scalar(1);
        std::array<Sample, 8> output{}, split{};
        ASSERT_TRUE(smoother.render({4, 10, 8}, signal, output));
        EXPECT_NEAR(output[3], 1 - std::exp(-1.0), 1e-7);
        smoother.reset();
        ASSERT_TRUE(smoother.render({4, 10, 3}, signal, std::span(split).first(3)));
        ASSERT_TRUE(smoother.render({4, 13, 5}, signal, std::span(split).subspan(3)));
        EXPECT_EQ(output, split);

        std::array<Sample, 1> next{};
        ASSERT_TRUE(smoother.render({4, 18, 1}, SignalView::scalar(std::numeric_limits<Sample>::infinity()), next));
        EXPECT_EQ(next[0], output.back());
        ASSERT_TRUE(smoother.prepare(4, 0));
        ASSERT_TRUE(smoother.render({4, 0, 1}, signal, next));
        EXPECT_EQ(next[0], 1);
    }
}
