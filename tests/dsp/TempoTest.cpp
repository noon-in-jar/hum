#include <hum/dsp/Tempo.hpp>

#include <cmath>
#include <limits>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::dsp;
    using hum::core::FractionalSamples;
    using hum::core::SampleCount;
    using hum::core::SampleRounding;

    template<typename T>
    class TempoTest : public testing::Test {};
    using Precisions = testing::Types<float, double>;
    TYPED_TEST_SUITE(TempoTest, Precisions);

    TYPED_TEST(TempoTest, ReferencesAndRoundTrips)
    {
        using T = TypeParam;
        constexpr T bpm = 120;
        constexpr T rate = 48000;
        EXPECT_EQ(bpm_to_hz(T{60}), T{1});
        EXPECT_EQ(bpm_to_hz(bpm), T{2});
        EXPECT_EQ(bpm_to_hz(T{180}), T{3});
        EXPECT_EQ(hz_to_bpm(T{2}), bpm);
        EXPECT_EQ(bpm_to_beat_duration(bpm), T{0.5});
        EXPECT_EQ(beat_duration_to_bpm(T{0.5}), bpm);
        EXPECT_EQ(beats_to_seconds(T{1}, bpm), T{0.5});
        EXPECT_EQ(beats_to_seconds(T{4}, bpm), T{2});
        EXPECT_EQ(beats_to_seconds(T{0.5}, bpm), T{0.25});
        EXPECT_EQ(beats_to_samples(T{1}, bpm, rate), 24000u);
        EXPECT_EQ(beats_to_samples(T{4}, bpm, rate), 96000u);
        EXPECT_EQ(beats_to_samples(T{0.5}, bpm, rate), 12000u);
        EXPECT_EQ(samples_to_beats(SampleCount{24000}, bpm, rate), T{1});
        EXPECT_EQ(samples_to_beats(SampleCount{96000}, bpm, rate), T{4});

        for (const T tempo : {T{60}, T{117.25}, T{120}, T{180.5}})
        {
            constexpr T epsilon = std::numeric_limits<T>::epsilon();
            EXPECT_NEAR(hz_to_bpm(bpm_to_hz(tempo)), tempo, T{4} * epsilon * tempo);
            EXPECT_NEAR(beat_duration_to_bpm(bpm_to_beat_duration(tempo)), tempo, T{4} * epsilon * tempo);
            for (const T beats : {T{-3.125}, T{0}, T{0.5}, T{4}})
            {
                const T tolerance = T{8} * epsilon * std::abs(beats);
                const T seconds = beats_to_seconds(beats, tempo);
                EXPECT_NEAR(seconds_to_beats(seconds, tempo), beats, tolerance);
                if (beats >= T{0})
                {
                    const T samples = beats_to_samples(beats, tempo, rate, FractionalSamples{});
                    EXPECT_NEAR(samples_to_beats(samples, tempo, rate), beats, tolerance);
                    EXPECT_EQ(beats_to_samples(beats, tempo, rate), hum::core::seconds_to_samples(seconds, rate));
                }
            }
        }
        EXPECT_EQ(beats_to_samples(T{12.25}, T{60}, T{1}, SampleRounding::floor), 12u);
        EXPECT_EQ(beats_to_samples(T{12.25}, T{60}, T{1}, SampleRounding::ceiling), 13u);
        EXPECT_EQ(beats_to_samples(T{12.5}, T{60}, T{1}), 13u);
        EXPECT_EQ(beats_to_samples(T{12.75}, T{60}, T{1}, SampleRounding::toward_zero), 12u);
        EXPECT_EQ(beats_to_samples(T{12.25}, T{60}, T{1}, FractionalSamples{}), T{12.25});
    }

    TYPED_TEST(TempoTest, DomainsAndRepresentationalLimits)
    {
        using T = TypeParam;
        constexpr T inf = std::numeric_limits<T>::infinity();
        constexpr T nan = std::numeric_limits<T>::quiet_NaN();
        constexpr T maximum = std::numeric_limits<T>::max();
        constexpr T tiny = std::numeric_limits<T>::denorm_min();
        for (const T invalid : {T{-1}, -T{0}, T{0}, inf, -inf, nan})
        {
            EXPECT_TRUE(std::isnan(bpm_to_hz(invalid)));
            EXPECT_TRUE(std::isnan(hz_to_bpm(invalid)));
            EXPECT_TRUE(std::isnan(bpm_to_beat_duration(invalid)));
            EXPECT_TRUE(std::isnan(beat_duration_to_bpm(invalid)));
            EXPECT_TRUE(std::isnan(beats_to_seconds(T{0}, invalid)));
            EXPECT_TRUE(std::isnan(seconds_to_beats(T{0}, invalid)));
            EXPECT_TRUE(std::isnan(samples_to_beats(T{0}, invalid, T{48000})));
            EXPECT_TRUE(std::isnan(samples_to_beats(T{0}, T{120}, invalid)));
            EXPECT_FALSE(beats_to_samples(T{0}, invalid, T{48000}));
            EXPECT_FALSE(beats_to_samples(T{0}, T{120}, invalid));
            EXPECT_TRUE(std::isnan(beats_to_samples(T{0}, invalid, T{48000}, FractionalSamples{})));
        }
        for (const T invalid : {inf, -inf, nan})
        {
            EXPECT_TRUE(std::isnan(beats_to_seconds(invalid, T{120})));
            EXPECT_TRUE(std::isnan(seconds_to_beats(invalid, T{120})));
            EXPECT_TRUE(std::isnan(samples_to_beats(invalid, T{120}, T{48000})));
            EXPECT_FALSE(beats_to_samples(invalid, T{120}, T{48000}));
        }
        EXPECT_FALSE(beats_to_samples(T{-1}, T{120}, T{48000}));
        EXPECT_TRUE(std::isnan(samples_to_beats(-1, T{120}, T{48000})));
        EXPECT_TRUE(std::signbit(beats_to_seconds(-T{0}, T{120})));
        EXPECT_TRUE(std::signbit(seconds_to_beats(-T{0}, T{120})));
        EXPECT_EQ(beats_to_samples(-T{0}, T{120}, T{48000}), 0u);
        EXPECT_TRUE(std::isinf(hz_to_bpm(maximum)));
        EXPECT_TRUE(std::isinf(bpm_to_beat_duration(tiny)));
        EXPECT_EQ(bpm_to_hz(tiny), T{0});
        EXPECT_EQ(beats_to_seconds(maximum, maximum), T{60});
        EXPECT_EQ(beats_to_seconds(tiny, tiny), T{60});
        EXPECT_EQ(beats_to_samples(T{1}, maximum, maximum), 60u);
        EXPECT_EQ(beats_to_samples(T{1}, tiny, tiny, FractionalSamples{}), T{60});
        EXPECT_EQ(samples_to_beats(T{60}, maximum, maximum), T{1});
        EXPECT_EQ(samples_to_beats(T{60}, tiny, tiny), T{1});
        EXPECT_EQ(beats_to_samples(tiny, maximum, tiny, SampleRounding::ceiling), 1u);
        EXPECT_FALSE(beats_to_samples(std::ldexp(T{1}, 64), T{60}, T{1}));
    }

    static_assert(bpm_to_hz(120.0) == 2.0);
    static_assert(beats_to_samples(4.0, 120.0, 48000.0) == 96000u);
    static_assert(samples_to_beats(24000, 120.0, 48000.0) == 1.0);
}
