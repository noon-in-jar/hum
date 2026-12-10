#include <hum/dsp/Windows.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::dsp;

    template<typename T>
    class WindowsTest : public testing::Test {};
    using Precisions = testing::Types<float, double, long double>;
    TYPED_TEST_SUITE(WindowsTest, Precisions);

    TYPED_TEST(WindowsTest, ReferenceVectors)
    {
        using T = TypeParam;
        constexpr long double hann[] = {0, 0.25L, 0.75L, 1, 0.75L, 0.25L, 0};
        constexpr long double hamming[] = {0.08L, 0.31L, 0.77L, 1, 0.77L, 0.31L, 0.08L};
        constexpr long double blackman[] = {0, 0.13L, 0.63L, 1, 0.63L, 0.13L, 0};
        // Intel macOS can return sine results with errors on the scale of double epsilon
        // even for long double inputs. Allow for platform math accuracy in these vectors.
        constexpr T tolerance = T{8} * std::max(std::numeric_limits<T>::epsilon(),
                                               static_cast<T>(std::numeric_limits<double>::epsilon()));

        // EXPECT_NEAR compares as double, which can discard long double precision.
        for (std::size_t i = 0; i < 7; ++i)
        {
            EXPECT_LE(std::abs(hann_window<T>(i, 7) - static_cast<T>(hann[i])), tolerance);
            EXPECT_LE(std::abs(hamming_window<T>(i, 7) - static_cast<T>(hamming[i])), tolerance);
            EXPECT_LE(std::abs(blackman_window<T>(i, 7) - static_cast<T>(blackman[i])), tolerance);
        }
    }

    TYPED_TEST(WindowsTest, DegenerateLengthsAndInvalidIndices)
    {
        using T = TypeParam;
        for (const auto window : {hann_window<T>, hamming_window<T>, blackman_window<T>})
        {
            EXPECT_TRUE(std::isnan(window(0, 0)));
            EXPECT_EQ(window(0, 1), T{1});
            EXPECT_TRUE(std::isnan(window(1, 1)));
            EXPECT_TRUE(std::isnan(window(7, 7)));
        }
        for (std::size_t i = 0; i < 2; ++i)
        {
            EXPECT_EQ(hann_window<T>(i, 2), T{0});
            EXPECT_EQ(hamming_window<T>(i, 2), static_cast<T>(0.08L));
            EXPECT_EQ(blackman_window<T>(i, 2), T{0});
        }
    }

    TYPED_TEST(WindowsTest, ExactSymmetryAndEndpoints)
    {
        using T = TypeParam;
        for (const auto window : {hann_window<T>, hamming_window<T>, blackman_window<T>})
        {
            for (std::size_t i = 0; i < 8; ++i)
                EXPECT_EQ(window(i, 8), window(7 - i, 8));

            constexpr auto length = std::numeric_limits<std::size_t>::max();
            EXPECT_EQ(window(1, length), window(length - 2, length));
        }

        EXPECT_EQ(hann_window<T>(6, 7), T{0});
        EXPECT_EQ(hamming_window<T>(6, 7), static_cast<T>(0.08L));
        EXPECT_EQ(blackman_window<T>(6, 7), T{0});
    }

    static_assert(noexcept(hann_window(0, 1)));
    static_assert(noexcept(hamming_window(0, 1)));
    static_assert(noexcept(blackman_window(0, 1)));
}
