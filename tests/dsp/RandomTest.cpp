#include <hum/dsp/Random.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

#include <gtest/gtest.h>

namespace
{
    using hum::dsp::Random;

    TEST(RandomTest, IntegerReferenceVectors)
    {
        Random zero(0);
        constexpr std::uint64_t zero_seed[] = {
            0xe220a8397b1dcdaf, 0x6e789e6aa1b965f4, 0x06c45d188009454f,
            0xf88bb8a8724c81ec, 0x1b39896a51a8749b
        };
        for (const auto expected : zero_seed)
            EXPECT_EQ(zero.next_uint64(), expected);

        Random max(std::numeric_limits<std::uint64_t>::max());
        constexpr std::uint64_t max_seed[] = {
            0xe4d971771b652c20, 0xe99ff867dbf682c9, 0x382ff84cb27281e9,
            0x6d1db36ccba982d2, 0xb4a0472e578069ae
        };
        for (const auto expected : max_seed)
            EXPECT_EQ(max.next_uint64(), expected);
    }

    TEST(RandomTest, InstancesCopyAndReseedIndependently)
    {
        Random first(42);
        Random second(42);
        Random other(43);
        for (int i = 0; i < 32; ++i)
        {
            const auto value = first.next_uint64();
            EXPECT_NE(value, other.next_uint64());
            EXPECT_EQ(value, second.next_uint64());
            const auto sample = second.next_signed_float();
            EXPECT_EQ(sample, first.next_signed_float());
        }

        auto copy = first;
        const auto next = copy.next_uint64();
        EXPECT_EQ(next, first.next_uint64());
        first.reseed(42);
        Random restarted(42);
        EXPECT_EQ(first.next_uint64(), restarted.next_uint64());
    }

    TEST(RandomTest, SignedFloatMapping)
    {
        // These seeds produce zero, the largest uint64_t, and the midpoint on the first draw.
        Random minimum(0x61c8864680b583eb);
        Random maximum(0x31628af67b2131ab);
        Random midpoint(0x2fedf1efce1d5545);
        EXPECT_EQ(minimum.next_signed_float(), -1.0f);
        EXPECT_EQ(maximum.next_signed_float(), 1.0f - 0x1p-23f);
        EXPECT_EQ(midpoint.next_signed_float(), 0.0f);

        Random mixed(0);
        EXPECT_EQ(mixed.next_signed_float(), 0x1.8882ap-1f);
        EXPECT_EQ(mixed.next_uint64(), std::uint64_t{0x6e789e6aa1b965f4});
    }

    TEST(RandomTest, SignedFloatDistribution)
    {
        Random random(0);
        constexpr int count = 65536;
        std::array<int, 16> bins{};
        double sum = 0;
        double squared_sum = 0;
        for (int i = 0; i < count; ++i)
        {
            const double sample = random.next_signed_float();
            ASSERT_GE(sample, -1.0);
            ASSERT_LT(sample, 1.0);
            const auto bin = static_cast<std::size_t>((sample + 1.0) * 8.0);
            ++bins[bin];
            sum += sample;
            squared_sum += sample * sample;
        }

        // Fixed-seed smoke test for gross bias, using broad deterministic bounds.
        constexpr int expected_count = count / 16;
        for (const auto bin_count : bins)
            EXPECT_NEAR(bin_count, expected_count, expected_count / 16);
        EXPECT_NEAR(sum / count, 0.0, 0.01);
        EXPECT_NEAR(squared_sum / count, 1.0 / 3.0, 0.01);
    }
}
