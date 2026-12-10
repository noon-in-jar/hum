#include <hum/dsp/Fft.hpp>

#include <hum/dsp/Constants.hpp>
#include <hum/dsp/Random.hpp>

#include <array>
#include <complex>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::dsp;
    using Complex = std::complex<double>;

    TEST(FftTest, ReferenceDftHandlesNonPowerOfTwo)
    {
        const std::array input{Complex{}, Complex{1}, Complex{}};
        std::array<Complex, 3> output{};
        ASSERT_TRUE(dft(input, output));
        for (std::size_t bin = 0; bin < output.size(); ++bin)
        {
            const auto expected = std::polar(1.0, -two_pi<double> * static_cast<double>(bin) / 3.0);
            EXPECT_LE(std::abs(output[bin] - expected), 1e-14);
        }

        std::array<Complex, 3> recovered{};
        ASSERT_TRUE(dft(output, recovered, FourierDirection::inverse));
        for (std::size_t i = 0; i < input.size(); ++i)
            EXPECT_LE(std::abs(recovered[i] - input[i]), 1e-14);
    }

    TEST(FftTest, MatchesDftAndReusesScratchForRoundTrips)
    {
        Random random(42);
        for (const std::size_t n : {1u, 2u, 8u, 64u, 256u})
        {
            FftPlan plan(n);
            ASSERT_EQ(plan.size(), n);
            std::vector<Complex> input(n), expected(n), actual(n);
            for (auto& sample : input)
                sample = Complex{random.next_signed_float(), random.next_signed_float()};

            ASSERT_TRUE(dft(input, expected));
            ASSERT_TRUE(plan.transform(input, actual));
            for (std::size_t i = 0; i < n; ++i)
                EXPECT_LE(std::abs(actual[i] - expected[i]), 2e-12);

            ASSERT_TRUE(plan.transform(actual, actual, FourierDirection::inverse));
            for (std::size_t i = 0; i < n; ++i)
                EXPECT_LE(std::abs(actual[i] - input[i]), 2e-13);
        }
    }

    TEST(FftTest, NaturalBinOrderAndPartiallyOverlappingFftBuffers)
    {
        std::array<Complex, 17> storage{};
        const auto input = std::span(storage).first<16>();
        const auto output = std::span(storage).last<16>();
        constexpr std::size_t tone_bin = 3;
        for (std::size_t i = 0; i < input.size(); ++i)
        {
            const double phase = two_pi<double> * static_cast<double>(tone_bin * i) / 16.0;
            input[i] = std::polar(1.0, phase);
        }

        FftPlan plan(input.size());
        ASSERT_TRUE(plan.transform(input, output));
        for (std::size_t i = 0; i < output.size(); ++i)
            EXPECT_LE(std::abs(output[i] - Complex{i == tone_bin ? 16.0 : 0.0}), 1e-13);
    }

    TEST(FftTest, RejectsInvalidConfigurationAndLeavesBuffersUntouched)
    {
        EXPECT_THROW(FftPlan(0), std::invalid_argument);
        EXPECT_THROW(FftPlan(3), std::invalid_argument);
        FftPlan plan(2);
        std::array input{Complex{1}, Complex{2}};
        std::array output{Complex{3}, Complex{4}};
        const auto unchanged = output;

        EXPECT_FALSE(plan.transform(std::span(input).first<1>(), output));
        EXPECT_FALSE(plan.transform(input, std::span(output).first<1>()));
        EXPECT_FALSE(plan.transform(input, output, static_cast<FourierDirection>(2)));
        EXPECT_FALSE(dft({}, {}));
        EXPECT_FALSE(dft(input, std::span(output).first<1>()));
        EXPECT_FALSE(dft(input, output, static_cast<FourierDirection>(2)));
        EXPECT_FALSE(dft(output, output));
        EXPECT_EQ(output, unchanged);
    }
}
