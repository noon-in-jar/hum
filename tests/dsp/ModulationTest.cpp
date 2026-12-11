#include <hum/dsp/Constants.hpp>
#include <hum/dsp/Modulation.hpp>
#include <hum/dsp/Oscillator.hpp>

#include <array>
#include <cmath>
#include <limits>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::core;
    using namespace hum::dsp;

    TEST(ModulationTest, AmAndRingProduceReferenceSidebands)
    {
        constexpr std::size_t count = 64;
        std::array<Sample, count> carrier{}, modulator{};
        const auto block = AudioView::create(carrier, {}, count, SampleOrder::planar).value();
        for (std::size_t i = 0; i < count; ++i)
            modulator[i] = static_cast<Sample>(std::cos(two_pi<double> * 3 * static_cast<double>(i) / count));
        const std::array signals{SignalView::audio(modulator, 0)};
        const auto bin = [&carrier](double frequency) {
            double coefficient = 0.0;
            for (std::size_t i = 0; i < count; ++i)
                coefficient += carrier[i] * std::cos(two_pi<double> * frequency * static_cast<double>(i) / count);
            return 2 * coefficient / count;
        };

        for (auto mode : {AmplitudeModulationMode::amplitude, AmplitudeModulationMode::ring})
        {
            for (std::size_t i = 0; i < count; ++i)
                carrier[i] = static_cast<Sample>(std::cos(two_pi<double> * 12 * static_cast<double>(i) / count));

            AmplitudeModulation modulation(mode, 0.5f);
            ASSERT_TRUE(modulation.prepare({64, count, {}}));
            ASSERT_TRUE(modulation.process({64, 0, count}, block, signals));
            EXPECT_NEAR(bin(9), 0.25, 1e-7);
            EXPECT_NEAR(bin(12), mode == AmplitudeModulationMode::amplitude ? 1 : 0, 1e-7);
            EXPECT_NEAR(bin(15), 0.25, 1e-7);
            EXPECT_NEAR(bin(3), 0, 1e-7);
        }
    }

    TEST(ModulationTest, FmIntegratesIncomingFrequencyWhilePmOffsetsOnlyTheLookup)
    {
        constexpr std::array<Sample, 4> fm{1, 2, -1, 0};
        constexpr std::array<Sample, 4> pm{0, 0.25f, 0, -0.25f};
        std::array<Sample, 4> output{};
        const auto block = AudioView::create(output, {}, 4, SampleOrder::planar).value();
        Oscillator oscillator;
        ASSERT_TRUE(oscillator.prepare({8, 4, {}}));
        const std::array frequency{SignalView::audio(fm, 20)};
        ASSERT_TRUE(oscillator.process({8, 20, 4}, block, frequency));
        EXPECT_NEAR(output[0], 0, 1e-7);
        EXPECT_NEAR(output[1], std::sqrt(0.5), 1e-7);
        EXPECT_NEAR(output[2], std::sqrt(0.5), 1e-7);
        EXPECT_NEAR(output[3], 1, 1e-7);
        EXPECT_EQ(oscillator.phase(), 0.25);

        oscillator.reset();
        const std::array phase{SignalView::scalar(1), SignalView::scalar(0.5f),
                               SignalView::scalar(-1), SignalView::audio(pm, 20)};
        ASSERT_TRUE(oscillator.process({8, 20, 2}, block.subview(0, 2).value(), phase));
        ASSERT_TRUE(oscillator.process({8, 22, 2}, block.subview(2, 2).value(), phase));
        EXPECT_NEAR(output[0], 0, 1e-7);
        EXPECT_NEAR(output[1], std::sqrt(0.5), 1e-7);
        EXPECT_NEAR(output[2], 1, 1e-7);
        EXPECT_NEAR(output[3], std::sqrt(0.5), 1e-7);
        EXPECT_EQ(oscillator.phase(), 0.5);
    }

    TEST(ModulationTest, MatrixSumsBeforeClippingAndConvertsRatesOnAbsoluteGrid)
    {
        constexpr std::array<Sample, 6> input{2, 77, -2, 77, 3, 77};
        std::array<Sample, 3> controls{};
        const auto control = convert_signal_rate(SignalView::audio(input, 10), 10, 2, controls);
        ASSERT_TRUE(control);
        EXPECT_EQ(control->rate(), SignalRate::control);
        EXPECT_EQ(controls, (std::array<Sample, 3>{2, -2, 3}));
        std::array<Sample, 4> audio{};
        const auto expanded = convert_signal_rate(*control, 11, 1, audio);
        ASSERT_TRUE(expanded);
        EXPECT_EQ(expanded->rate(), SignalRate::audio);
        EXPECT_EQ(audio, (std::array<Sample, 4>{2, -2, -2, 3}));

        ModulationMatrix matrix;
        constexpr std::array routes{ModulationRoute{0, 1, 2}, ModulationRoute{1, 1, -1},
                                    ModulationRoute{31, 2, 1}};
        ASSERT_TRUE(matrix.configure(routes));
        constexpr std::array invalid{ModulationRoute{ModulationMatrix::max_sources, 1, 2}};
        EXPECT_FALSE(matrix.configure(invalid));
        const std::array sources{*control, SignalView::scalar(3)};
        const auto base = SignalView::scalar(1);
        ASSERT_TRUE(matrix.render(1, {48, 11, 4}, base, sources, -3, 3, audio));
        EXPECT_EQ(audio, (std::array<Sample, 4>{2, -3, -3, 3}));
        EXPECT_FALSE(matrix.render(2, {48, 11, 4}, base, sources, -3, 3, audio));
        EXPECT_FALSE(matrix.render(1, {48, 14, 4}, base, sources, -3, 3, audio));
        EXPECT_EQ(audio, (std::array<Sample, 4>{2, -3, -3, 3}));
        EXPECT_FALSE(convert_signal_rate(*control, 15, 2, controls));
        EXPECT_EQ(controls, (std::array<Sample, 3>{2, -2, 3}));
    }

    TEST(ModulationTest, AmplitudeSaturatesOnlyAtFiniteSampleLimits)
    {
        constexpr auto max = std::numeric_limits<Sample>::max();
        std::array<Sample, 3> samples{max, -max, 2};
        const auto block = AudioView::create(samples, {}, 3, SampleOrder::planar).value();
        AmplitudeModulation modulation(AmplitudeModulationMode::amplitude);
        ASSERT_TRUE(modulation.prepare({48, 3, {}}));
        constexpr std::array signals{SignalView::scalar(1)};
        ASSERT_TRUE(modulation.process({48, 0, 3}, block, signals));
        EXPECT_EQ(samples, (std::array<Sample, 3>{max, -max, 4}));
    }
}
