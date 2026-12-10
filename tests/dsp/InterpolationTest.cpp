#include <hum/dsp/Interpolation.hpp>

#include <cmath>
#include <limits>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::dsp;

    template<typename T>
    class InterpolationTest : public testing::Test {};
    using Precisions = testing::Types<float, double, long double>;
    TYPED_TEST_SUITE(InterpolationTest, Precisions);

    TYPED_TEST(InterpolationTest, EndpointsAndClamping)
    {
        using T = TypeParam;
        for (const T position : {T{-2}, T{-0.0}, T{0}})
        {
            EXPECT_EQ(interpolate_linear(T{1}, T{3}, position), T{1});
            EXPECT_EQ(interpolate_cubic(T{0}, T{1}, T{3}, T{8}, position), T{1});
            EXPECT_EQ(interpolate_hermite(T{1}, T{3}, T{2}, T{-2}, position), T{1});
        }
        for (const T position : {T{1}, T{2}})
        {
            EXPECT_EQ(interpolate_linear(T{1}, T{3}, position), T{3});
            EXPECT_EQ(interpolate_cubic(T{0}, T{1}, T{3}, T{8}, position), T{3});
            EXPECT_EQ(interpolate_hermite(T{1}, T{3}, T{2}, T{-2}, position), T{3});
        }
    }

    TYPED_TEST(InterpolationTest, ReferenceVectors)
    {
        using T = TypeParam;
        constexpr T positions[] = {T{0.25}, T{0.5}, T{0.75}};
        constexpr T linear[] = {T{1.5}, T{2}, T{2.5}};
        constexpr T cubic[] = {T{1.359375}, T{1.75}, T{2.265625}};
        constexpr T hermite[] = {T{1.6875}, T{2.5}, T{3.0625}};
        for (int i = 0; i < 3; ++i)
        {
            EXPECT_EQ(interpolate_linear(T{1}, T{3}, positions[i]), linear[i]);
            EXPECT_EQ(interpolate_cubic(T{0}, T{1}, T{3}, T{8}, positions[i]), cubic[i]);
            EXPECT_EQ(interpolate_hermite(T{1}, T{3}, T{2}, T{-2}, positions[i]), hermite[i]);
        }

        constexpr T max = std::numeric_limits<T>::max();
        EXPECT_EQ(interpolate_linear(-max, max, T{0.5}), T{0});
        EXPECT_EQ(interpolate_cubic(-max, -max, max, max, T{0.5}), T{0});
    }

    TYPED_TEST(InterpolationTest, NonFiniteArguments)
    {
        using T = TypeParam;
        constexpr T inf = std::numeric_limits<T>::infinity();
        constexpr T nan = std::numeric_limits<T>::quiet_NaN();

        for (const T invalid : {inf, -inf, nan})
        {
            EXPECT_TRUE(std::isnan(interpolate_linear(T{0}, T{1}, invalid)));
            EXPECT_TRUE(std::isnan(interpolate_linear(T{0}, invalid, T{0})));
            EXPECT_TRUE(std::isnan(interpolate_cubic(T{0}, T{1}, T{2}, T{3}, invalid)));
            EXPECT_TRUE(std::isnan(interpolate_cubic(invalid, T{1}, T{2}, T{3}, T{1})));
            EXPECT_TRUE(std::isnan(interpolate_cubic(T{0}, T{1}, T{2}, invalid, T{0})));
            EXPECT_TRUE(std::isnan(interpolate_hermite(T{0}, T{1}, T{2}, T{3}, invalid)));
            EXPECT_TRUE(std::isnan(interpolate_hermite(T{0}, T{1}, T{2}, invalid, T{0})));
        }
    }

    static_assert(interpolate_linear(0.0, 1.0, 0.5) == 0.5);
    static_assert(interpolate_cubic(-1.0, 0.0, 1.0, 2.0, 0.5) == 0.5);
    static_assert(interpolate_hermite(0.0, 1.0, 1.0, 1.0, 0.5) == 0.5);
    static_assert(noexcept(interpolate_linear(0.0, 1.0, 0.5)));
    static_assert(noexcept(interpolate_cubic(-1.0, 0.0, 1.0, 2.0, 0.5)));
    static_assert(noexcept(interpolate_hermite(0.0, 1.0, 1.0, 1.0, 0.5)));
}
