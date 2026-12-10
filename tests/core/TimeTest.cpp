#include <hum/core/Time.hpp>

#include <cmath>
#include <limits>
#include <type_traits>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::core;

    template<typename T>
    class TimeTest : public testing::Test {};
    using Precisions = testing::Types<float, double>;
    TYPED_TEST_SUITE(TimeTest, Precisions);

    TYPED_TEST(TimeTest, ReferenceValuesAndRoundTrips)
    {
        using T = TypeParam;
        constexpr T rate = 48000;
        EXPECT_EQ(seconds_to_samples(T{1}, rate), 48000u);
        EXPECT_EQ(seconds_to_samples(T{0.5}, rate), 24000u);
        EXPECT_EQ(milliseconds_to_samples(T{1}, rate), 48u);
        EXPECT_EQ(milliseconds_to_samples(T{10}, rate), 480u);
        EXPECT_EQ(milliseconds_to_samples(T{100}, rate), 4800u);
        EXPECT_EQ(samples_to_seconds(SampleCount{24000}, rate), T{0.5});
        EXPECT_EQ(samples_to_milliseconds(SampleCount{480}, rate), T{10});
        EXPECT_EQ(milliseconds_to_seconds(T{1000}), T{1});
        EXPECT_EQ(microseconds_to_seconds(T{1000000}), T{1});
        EXPECT_EQ(seconds_to_milliseconds(static_cast<T>(0.001)), T{1});
        EXPECT_EQ(seconds_to_microseconds(static_cast<T>(0.000001)), T{1});

        for (const T duration : {T{-2.125}, T{0}, T{0.125}, T{0.375}, T{1}})
        {
            const T tolerance = T{2} * std::numeric_limits<T>::epsilon() * std::abs(duration);
            EXPECT_NEAR(milliseconds_to_seconds(seconds_to_milliseconds(duration)), duration, tolerance);
            EXPECT_NEAR(microseconds_to_seconds(seconds_to_microseconds(duration)), duration, tolerance);
        }
        for (const SampleCount samples : {0u, 1u, 24000u, 48001u})
        {
            EXPECT_EQ(seconds_to_samples(samples_to_seconds(samples, rate), rate), samples);
            EXPECT_EQ(milliseconds_to_samples(samples_to_milliseconds(samples, rate), rate), samples);
        }
        EXPECT_EQ(seconds_to_samples(T{0.125}, T{4}, FractionalSamples{}), T{0.5});
        EXPECT_EQ(milliseconds_to_samples(T{0.125}, T{4000}, FractionalSamples{}), T{0.5});
        EXPECT_EQ(samples_to_seconds(T{0.5}, T{4}), T{0.125});
        EXPECT_EQ(samples_to_milliseconds(T{0.5}, T{4000}), T{0.125});
    }

    TYPED_TEST(TimeTest, ExplicitRoundingAndUnsignedBoundary)
    {
        using T = TypeParam;
        for (const T duration : {T{12.25}, T{12.5}, T{12.75}})
        {
            const auto nearest = duration < T{12.5} ? 12u : 13u;
            EXPECT_EQ(seconds_to_samples(duration, T{1}), nearest);
            EXPECT_EQ(seconds_to_samples(duration, T{1}, SampleRounding::floor), 12u);
            EXPECT_EQ(seconds_to_samples(duration, T{1}, SampleRounding::ceiling), 13u);
            EXPECT_EQ(seconds_to_samples(duration, T{1}, SampleRounding::nearest), nearest);
            EXPECT_EQ(seconds_to_samples(duration, T{1}, SampleRounding::toward_zero), 12u);
            EXPECT_EQ(milliseconds_to_samples(duration, T{1000}, SampleRounding::floor), 12u);
            EXPECT_EQ(milliseconds_to_samples(duration, T{1000}, SampleRounding::ceiling), 13u);
            EXPECT_EQ(milliseconds_to_samples(duration, T{1000}, SampleRounding::nearest), nearest);
            EXPECT_EQ(milliseconds_to_samples(duration, T{1000}, SampleRounding::toward_zero), 12u);
        }
        EXPECT_FALSE(seconds_to_samples(T{1}, T{1}, static_cast<SampleRounding>(-1)));
        const T limit = std::ldexp(T{1}, 64);
        const T largest_representable = std::nextafter(limit, T{0});
        EXPECT_EQ(seconds_to_samples(largest_representable, T{1}), static_cast<SampleCount>(largest_representable));
        EXPECT_FALSE(seconds_to_samples(limit, T{1}));
        EXPECT_FALSE(milliseconds_to_samples(limit, T{1000}));
        if constexpr (std::same_as<T, float>)
        {
            EXPECT_EQ(seconds_to_samples(4097.0f, 4097.0f), 16785409u);
        }
    }

    TYPED_TEST(TimeTest, DomainsAndExtremeValues)
    {
        using T = TypeParam;
        constexpr T inf = std::numeric_limits<T>::infinity();
        constexpr T nan = std::numeric_limits<T>::quiet_NaN();
        constexpr T maximum = std::numeric_limits<T>::max();
        constexpr T tiny = std::numeric_limits<T>::denorm_min();
        for (const T value : {inf, -inf, nan})
        {
            EXPECT_TRUE(std::isnan(milliseconds_to_seconds(value)));
            EXPECT_TRUE(std::isnan(seconds_to_milliseconds(value)));
            EXPECT_TRUE(std::isnan(microseconds_to_seconds(value)));
            EXPECT_TRUE(std::isnan(seconds_to_microseconds(value)));
        }
        for (const T value : {T{-1}, inf, -inf, nan})
        {
            EXPECT_FALSE(seconds_to_samples(value, T{1}));
            EXPECT_FALSE(milliseconds_to_samples(value, T{1}));
            EXPECT_TRUE(std::isnan(seconds_to_samples(value, T{1}, FractionalSamples{})));
            EXPECT_TRUE(std::isnan(milliseconds_to_samples(value, T{1}, FractionalSamples{})));
            EXPECT_TRUE(std::isnan(samples_to_seconds(value, T{1})));
            EXPECT_TRUE(std::isnan(samples_to_milliseconds(value, T{1})));
        }
        for (const T rate : {T{-1}, -T{0}, T{0}, inf, -inf, nan})
        {
            EXPECT_FALSE(is_valid_sample_rate(rate));
            EXPECT_FALSE(seconds_to_samples(T{0}, rate));
            EXPECT_FALSE(milliseconds_to_samples(T{0}, rate));
            EXPECT_TRUE(std::isnan(samples_to_seconds(1, rate)));
            EXPECT_TRUE(std::isnan(samples_to_milliseconds(1, rate)));
        }
        EXPECT_TRUE(is_valid_sample_rate(tiny));
        EXPECT_TRUE(is_finite(tiny));
        EXPECT_FALSE(is_finite(nan));
        EXPECT_EQ(seconds_to_samples(-T{0}, T{1}), 0u);
        EXPECT_TRUE(std::signbit(seconds_to_samples(-T{0}, T{1}, FractionalSamples{})));
        EXPECT_TRUE(std::signbit(samples_to_seconds(-T{0}, T{1})));
        EXPECT_TRUE(std::signbit(seconds_to_microseconds(-T{0})));
        EXPECT_TRUE(std::isinf(seconds_to_milliseconds(maximum)));
        EXPECT_TRUE(std::isinf(seconds_to_microseconds(maximum)));
        EXPECT_EQ(milliseconds_to_seconds(tiny), T{0});
        EXPECT_EQ(microseconds_to_seconds(tiny), T{0});
        EXPECT_FALSE(seconds_to_samples(maximum, maximum));
        EXPECT_EQ(seconds_to_samples(tiny, tiny, SampleRounding::ceiling), 1u);
        EXPECT_EQ(milliseconds_to_samples(tiny, tiny, SampleRounding::ceiling), 1u);
        EXPECT_EQ(milliseconds_to_samples(maximum, T{1000}, FractionalSamples{}), maximum);
        EXPECT_EQ(samples_to_milliseconds(maximum, maximum), T{1000});
        EXPECT_EQ(samples_to_milliseconds(tiny, tiny), T{1000});
    }

    TEST(CoreRangeTest, ReferencesAndOwnership)
    {
        EXPECT_EQ(normalize_range(5.0, 0.0, 10.0), 0.5);
        EXPECT_EQ(normalize_range(-5.0, -10.0, 0.0), 0.5);
        EXPECT_EQ(denormalize_range(0.5, 0.0, 100.0), 50.0);
        EXPECT_EQ(remap_range(5.0, 0.0, 10.0, -1.0, 1.0), 0.0);
        EXPECT_EQ(remap_range(0.0, 0.0, 10.0, -1.0, 1.0), -1.0);
        EXPECT_EQ(remap_range(10.0, 0.0, 10.0, -1.0, 1.0), 1.0);
        EXPECT_EQ(normalize_range(15.0, 0.0, 10.0), 1.5);
        EXPECT_EQ(normalize_range(-5.0, 0.0, 10.0), -0.5);
    }

    static_assert(seconds_per_minute == 60);
    static_assert(seconds_to_samples(12.5, 1.0) == 13u);
    static_assert(milliseconds_to_samples(1.0, 48000.0, FractionalSamples{}) == 48.0);
    static_assert(samples_to_seconds(48000, 48000.0) == 1.0);
}
