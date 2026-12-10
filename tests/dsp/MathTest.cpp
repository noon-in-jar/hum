#include <hum/dsp/Math.hpp>

#include <cmath>
#include <limits>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::dsp;

    template<typename T>
    class MathTest : public testing::Test {};
    using Precisions = testing::Types<float, double>;
    TYPED_TEST_SUITE(MathTest, Precisions);

    TYPED_TEST(MathTest, FrequencyAndSampleRateDomains)
    {
        using T = TypeParam;
        constexpr T inf = std::numeric_limits<T>::infinity();
        constexpr T nan = std::numeric_limits<T>::quiet_NaN();

        for (const T value : {T{-48000}, -T{0}, T{0}, T{48000}, std::numeric_limits<T>::denorm_min()})
        {
            EXPECT_TRUE(is_finite(value));
            EXPECT_TRUE(is_valid_frequency(value));
        }
        for (const T value : {inf, -inf, nan})
        {
            EXPECT_FALSE(is_finite(value));
            EXPECT_FALSE(is_valid_frequency(value));
        }
        for (const T rate : {T{-1}, -T{0}, T{0}, inf, -inf, nan})
        {
            EXPECT_FALSE(is_valid_sample_rate(rate));
            EXPECT_TRUE(std::isnan(nyquist_frequency(rate)));
        }
        EXPECT_TRUE(is_valid_sample_rate(T{48000}));
        EXPECT_TRUE(is_valid_sample_rate(std::numeric_limits<T>::denorm_min()));
        EXPECT_EQ(nyquist_frequency(T{48000}), T{24000});
    }

    TYPED_TEST(MathTest, ExplicitFrequencyDomains)
    {
        using T = TypeParam;
        using Domain = FrequencyDomain;
        constexpr T rate = 48000;
        EXPECT_TRUE(is_valid_frequency(T{-1}, Domain::mathematical));
        EXPECT_FALSE(is_valid_frequency(T{-1}, Domain::non_negative));
        EXPECT_TRUE(is_valid_frequency(-T{0}, Domain::non_negative));
        EXPECT_FALSE(is_valid_frequency(-T{0}, Domain::positive));
        EXPECT_TRUE(is_valid_frequency(T{1}, Domain::positive));
        EXPECT_TRUE(is_valid_frequency(T{24000}, Domain::non_negative_nyquist, rate));
        EXPECT_FALSE(is_valid_frequency(T{-24000}, Domain::non_negative_nyquist, rate));
        EXPECT_TRUE(is_valid_frequency(T{-24000}, Domain::signed_nyquist, rate));
        EXPECT_TRUE(is_valid_frequency(T{24000}, Domain::signed_nyquist, rate));
        const T above_nyquist = std::nextafter(T{24000}, rate);
        EXPECT_FALSE(is_valid_frequency(above_nyquist, Domain::non_negative_nyquist, rate));
        EXPECT_FALSE(is_valid_frequency(-above_nyquist, Domain::signed_nyquist, rate));
        EXPECT_FALSE(is_valid_frequency(T{0}, Domain::signed_nyquist));
        EXPECT_FALSE(is_valid_frequency(T{0}, Domain::signed_nyquist, T{-1}));
        EXPECT_FALSE(is_valid_frequency(std::numeric_limits<T>::infinity(), Domain::mathematical));
        EXPECT_FALSE(is_valid_frequency(std::numeric_limits<T>::quiet_NaN(), Domain::positive));
        const T tiny = std::numeric_limits<T>::denorm_min();
        EXPECT_TRUE(is_valid_frequency(tiny, Domain::signed_nyquist, T{3} * tiny));
        EXPECT_FALSE(is_valid_frequency(T{2} * tiny, Domain::signed_nyquist, T{3} * tiny));
    }

    TYPED_TEST(MathTest, PhaseWrapping)
    {
        using T = TypeParam;
        const T period = two_pi<T>;
        const T tiny = std::numeric_limits<T>::denorm_min();
        EXPECT_EQ(wrap_phase(-pi<T>), pi<T>);
        EXPECT_EQ(wrap_phase(period), T{0});
        EXPECT_FALSE(std::signbit(wrap_phase(-period)));
        EXPECT_FALSE(std::signbit(wrap_phase(-T{0})));
        EXPECT_EQ(wrap_normalized_phase(T{-0.25}), T{0.75});
        EXPECT_EQ(wrap_normalized_phase(T{1.25}), T{0.25});
        EXPECT_FALSE(std::signbit(wrap_normalized_phase(-T{0})));
        EXPECT_FALSE(std::signbit(wrap_normalized_phase(T{-2})));
        EXPECT_EQ(wrap_phase(-tiny), std::nextafter(period, T{0}));
        EXPECT_EQ(wrap_normalized_phase(-tiny), std::nextafter(T{1}, T{0}));
        EXPECT_EQ(wrap_phase(std::nextafter(period, T{0})), std::nextafter(period, T{0}));
        EXPECT_EQ(wrap_phase(std::nextafter(period, period + T{1})), std::nextafter(period, period + T{1}) - period);
        EXPECT_EQ(wrap_normalized_phase(std::nextafter(T{1}, T{2})), std::numeric_limits<T>::epsilon());
        for (const T phase : {std::numeric_limits<T>::max(), -std::numeric_limits<T>::max(), tiny})
        {
            EXPECT_GE(wrap_phase(phase), T{0});
            EXPECT_LT(wrap_phase(phase), period);
            EXPECT_GE(wrap_normalized_phase(phase), T{0});
            EXPECT_LT(wrap_normalized_phase(phase), T{1});
        }
        for (const T invalid : {std::numeric_limits<T>::infinity(), -std::numeric_limits<T>::infinity(),
                                std::numeric_limits<T>::quiet_NaN()})
        {
            EXPECT_TRUE(std::isnan(wrap_phase(invalid)));
            EXPECT_TRUE(std::isnan(wrap_normalized_phase(invalid)));
        }
    }

    TYPED_TEST(MathTest, RangeMappingAndExtrapolation)
    {
        using T = TypeParam;
        for (const T value : {T{-6}, T{-4}, T{0}, T{4}, T{6}})
        {
            const T normalized = (value + T{4}) / T{8};
            EXPECT_EQ(normalize_range(value, T{-4}, T{4}), normalized);
            EXPECT_EQ(normalize_range(value, T{4}, T{-4}), T{1} - normalized);
            EXPECT_EQ(denormalize_range(normalized, T{-4}, T{4}), value);
            EXPECT_EQ(denormalize_range(T{1} - normalized, T{4}, T{-4}), value);
            EXPECT_EQ(remap_range(value, T{-4}, T{4}, T{16}, T{8}), T{16} - T{8} * normalized);
        }
        EXPECT_EQ(remap_range(T{0}, T{1}, T{-1}, T{4}, T{8}), T{6});
        EXPECT_EQ(denormalize_range(T{2}, T{3}, T{3}), T{3});
        EXPECT_EQ(remap_range(T{2}, T{0}, T{1}, T{3}, T{3}), T{3});
    }

    TYPED_TEST(MathTest, RangeDomainsAndExtremes)
    {
        using T = TypeParam;
        constexpr T inf = std::numeric_limits<T>::infinity();
        constexpr T nan = std::numeric_limits<T>::quiet_NaN();
        constexpr T max = std::numeric_limits<T>::max();
        constexpr T tiny = std::numeric_limits<T>::denorm_min();
        for (const T invalid : {inf, -inf, nan})
        {
            EXPECT_TRUE(std::isnan(normalize_range(invalid, T{0}, T{1})));
            EXPECT_TRUE(std::isnan(normalize_range(T{0}, invalid, T{1})));
            EXPECT_TRUE(std::isnan(normalize_range(T{0}, T{1}, invalid)));
            EXPECT_TRUE(std::isnan(denormalize_range(invalid, T{0}, T{1})));
            EXPECT_TRUE(std::isnan(denormalize_range(T{0}, invalid, T{1})));
            EXPECT_TRUE(std::isnan(denormalize_range(T{0}, T{1}, invalid)));
            EXPECT_TRUE(std::isnan(remap_range(T{0}, T{0}, T{1}, invalid, T{1})));
            EXPECT_TRUE(std::isnan(remap_range(T{0}, T{0}, T{1}, T{1}, invalid)));
            EXPECT_TRUE(std::isnan(remap_range(invalid, T{0}, T{1}, T{1}, T{1})));
        }
        EXPECT_TRUE(std::isnan(normalize_range(T{0}, T{0}, -T{0})));
        EXPECT_TRUE(std::isnan(remap_range(T{0}, T{1}, T{1}, T{0}, T{1})));
        EXPECT_EQ(normalize_range(T{0}, -max, max), T{0.5});
        EXPECT_EQ(normalize_range(max, -max, max), T{1});
        EXPECT_EQ(normalize_range(max, -max, T{0}), T{2});
        EXPECT_EQ(denormalize_range(T{0.5}, -max, max), T{0});
        EXPECT_TRUE(is_finite(denormalize_range(T{2}, max, max / T{4})));
        EXPECT_EQ(remap_range(T{0}, -max, max, max, -max), T{0});
        EXPECT_TRUE(std::isinf(normalize_range(max, T{0}, tiny)));
        EXPECT_TRUE(std::isinf(remap_range(max, T{0}, tiny, T{1}, T{0})));
        EXPECT_LT(remap_range(max, T{0}, tiny, T{1}, T{0}), T{0});
        EXPECT_EQ(remap_range(max, T{0}, tiny, T{3}, T{3}), T{3});
        EXPECT_EQ(remap_range(max, T{0}, tiny, T{0}, tiny), max);
        EXPECT_EQ(remap_range(tiny, T{0}, max, T{0}, max), tiny);
        EXPECT_EQ(remap_range(max, T{0}, tiny, tiny, T{0}), -max);
    }

    static_assert(is_finite(0.0));
    static_assert(nyquist_frequency(48000.0f) == 24000.0f);
    static_assert(normalize_range(0.0, -1.0, 1.0) == 0.5);
    static_assert(remap_range(1.0, 0.0, 2.0, 2.0, 4.0) == 3.0);
}
