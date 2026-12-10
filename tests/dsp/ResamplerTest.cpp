#include <hum/dsp/Resampler.hpp>

#include <hum/dsp/Constants.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

#include <gtest/gtest.h>

namespace
{
    using hum::dsp::ResamplerPlan;
    using hum::dsp::two_pi;

    TEST(ResamplerTest, ValidatesRatesCountsAndBuffers)
    {
        EXPECT_THROW(ResamplerPlan(0, 48000), std::invalid_argument);
        EXPECT_THROW(ResamplerPlan(48000, 0), std::invalid_argument);
        EXPECT_THROW(ResamplerPlan(17, 1), std::invalid_argument);
        EXPECT_THROW(ResamplerPlan(1, 17), std::invalid_argument);
        EXPECT_NO_THROW(ResamplerPlan(16, 1));
        EXPECT_NO_THROW(ResamplerPlan(1, 16));

        const ResamplerPlan plan(48000, 44100);
        EXPECT_EQ(plan.output_size(0), 0u);
        EXPECT_EQ(plan.output_size(1), 1u);
        EXPECT_EQ(plan.output_size(160), 147u);
        EXPECT_EQ(plan.output_size(161), 148u);
        EXPECT_TRUE(plan.process({}, {}));

        const ResamplerPlan expand(1, 16);
        EXPECT_FALSE(expand.output_size(std::numeric_limits<std::uint32_t>::max()));
        std::array storage{1.0f, 2.0f, 3.0f, 4.0f, 5.0f};
        const auto unchanged = storage;
        EXPECT_FALSE(plan.process(std::span(storage).first<4>(), std::span(storage).last<4>()));
        EXPECT_FALSE(plan.process(std::span(storage).first<4>(), std::span(storage).last<1>()));
        EXPECT_EQ(storage, unchanged);
    }

    TEST(ResamplerTest, IdentityAndConstantExtension)
    {
        const ResamplerPlan identity(48000, 48000);
        const std::array input{1.0f, -0.5f, 0.25f, 0.0f};
        std::array<float, 4> output{};
        ASSERT_TRUE(identity.process(input, output));
        EXPECT_EQ(input, output);

        for (const auto output_rate : {3u, 5u, 13u})
        {
            const ResamplerPlan plan(5, output_rate);
            const std::array singleton{0.375f};
            std::vector<float> result(plan.output_size(singleton.size()).value());
            ASSERT_TRUE(plan.process(singleton, result));
            for (const auto sample : result)
                EXPECT_EQ(sample, singleton.front());

            const std::vector<float> constant(93, -0.75f);
            result.resize(plan.output_size(constant.size()).value());
            ASSERT_TRUE(plan.process(constant, result));
            for (const auto sample : result)
                EXPECT_EQ(sample, constant.front());
        }
    }

    TEST(ResamplerTest, PreservesPassbandAtFractionalPositions)
    {
        constexpr double frequency = 0.075;
        std::vector<float> input(4096);
        for (std::size_t i = 0; i < input.size(); ++i)
            input[i] = static_cast<float>(std::sin(two_pi<double> * frequency * static_cast<double>(i)));

        for (const auto output_rate : {44100u, 72000u})
        {
            const ResamplerPlan plan(48000, output_rate);
            std::vector<float> output(plan.output_size(input.size()).value());
            ASSERT_TRUE(plan.process(input, output));

            for (std::size_t i = 64; i < output.size() - 64; ++i)
            {
                const double position = static_cast<double>(i) * 48000.0 / output_rate;
                const double expected = std::sin(two_pi<double> * frequency * position);
                ASSERT_NEAR(output[i], expected, 3e-4);
            }
        }
    }

    TEST(ResamplerTest, AttenuatesTonesAboveOutputNyquist)
    {
        for (const auto input_rate : {48000u, 192000u})
        {
            constexpr auto output_rate = 12000u;
            const ResamplerPlan plan(input_rate, output_rate);
            const double frequency = 0.7 * static_cast<double>(output_rate) / input_rate;
            std::vector<float> input(8192);
            for (std::size_t i = 0; i < input.size(); ++i)
                input[i] = static_cast<float>(std::sin(two_pi<double> * frequency * static_cast<double>(i)));

            std::vector<float> output(plan.output_size(input.size()).value());
            ASSERT_TRUE(plan.process(input, output));

            double energy = 0.0;
            for (std::size_t i = 40; i < output.size() - 40; ++i)
                energy += static_cast<double>(output[i]) * output[i];
            const double rms = std::sqrt(energy / static_cast<double>(output.size() - 80));
            EXPECT_LT(rms, 1e-3);
        }
    }
}
