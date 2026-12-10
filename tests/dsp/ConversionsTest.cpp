#include <hum/dsp/Conversions.hpp>

#include <cmath>
#include <limits>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::dsp;

    template<typename T>
    class ConversionsTest : public testing::Test {};
    using Precisions = testing::Types<float, double>;
    TYPED_TEST_SUITE(ConversionsTest, Precisions);

    template<typename T>
    void expect_near(T actual, long double expected)
    {
        // Relative tolerance allows reference rounding and several rounded operations
        // in a conversion, including a standard-library transcendental.
        constexpr auto epsilon = std::numeric_limits<T>::epsilon();
        EXPECT_NEAR(static_cast<long double>(actual), expected, 8 * epsilon * std::abs(expected));
    }

    TYPED_TEST(ConversionsTest, FrequencyReferencesAndRoundTrips)
    {
        using T = TypeParam;
        constexpr T rate = 48000;
        constexpr long double pi_reference = 3.1415926535897932384626433832795L;
        expect_near(hz_to_normalized_frequency(T{12000}, rate), 0.25L);
        expect_near(hz_to_radians_per_sample(T{12000}, rate), pi_reference / 2);
        expect_near(hz_to_radians_per_sample(T{24000}, rate), pi_reference);
        expect_near(hz_to_radians_per_second(T{1000}), 2000 * pi_reference);
        expect_near(hz_to_radians_per_second(T{-1000}), -2000 * pi_reference);
        expect_near(hz_to_period(T{1000}), 0.001L);
        expect_near(period_to_hz(hz_to_period(T{1000})), 1000);

        for (const T frequency : {T{-30000}, T{0}, T{12000}, T{30000}})
        {
            expect_near(normalized_frequency_to_hz(hz_to_normalized_frequency(frequency, rate), rate), frequency);
            expect_near(radians_per_sample_to_hz(hz_to_radians_per_sample(frequency, rate), rate), frequency);
            expect_near(radians_per_second_to_hz(hz_to_radians_per_second(frequency)), frequency);
        }
    }

    TYPED_TEST(ConversionsTest, FrequencyDomainsAndExtremes)
    {
        using T = TypeParam;
        constexpr T inf = std::numeric_limits<T>::infinity();
        constexpr T nan = std::numeric_limits<T>::quiet_NaN();
        constexpr T max = std::numeric_limits<T>::max();
        constexpr T tiny = std::numeric_limits<T>::denorm_min();
        for (const T invalid : {T{0}, -T{0}, T{-1}, inf, -inf, nan})
        {
            EXPECT_TRUE(std::isnan(hz_to_period(invalid)));
            EXPECT_TRUE(std::isnan(period_to_hz(invalid)));
            EXPECT_TRUE(std::isnan(hz_to_normalized_frequency(T{1}, invalid)));
            EXPECT_TRUE(std::isnan(normalized_frequency_to_hz(T{1}, invalid)));
            EXPECT_TRUE(std::isnan(hz_to_radians_per_sample(T{1}, invalid)));
            EXPECT_TRUE(std::isnan(radians_per_sample_to_hz(T{1}, invalid)));
        }
        for (const T invalid : {inf, -inf, nan})
        {
            EXPECT_TRUE(std::isnan(hz_to_radians_per_second(invalid)));
            EXPECT_TRUE(std::isnan(radians_per_second_to_hz(invalid)));
            EXPECT_TRUE(std::isnan(hz_to_radians_per_sample(invalid, T{1})));
            EXPECT_TRUE(std::isnan(radians_per_sample_to_hz(invalid, T{1})));
            EXPECT_TRUE(std::isnan(hz_to_normalized_frequency(invalid, T{1})));
            EXPECT_TRUE(std::isnan(normalized_frequency_to_hz(invalid, T{1})));
        }
        EXPECT_TRUE(std::signbit(hz_to_radians_per_sample(-T{0}, T{48000})));
        EXPECT_TRUE(std::signbit(radians_per_sample_to_hz(-T{0}, T{48000})));
        EXPECT_TRUE(std::signbit(hz_to_normalized_frequency(-T{0}, T{48000})));
        EXPECT_TRUE(std::isinf(hz_to_period(tiny)));
        EXPECT_TRUE(std::isinf(hz_to_radians_per_second(-max)));
        EXPECT_LT(hz_to_radians_per_second(-max), T{0});
        EXPECT_GT(period_to_hz(max), T{0});

        expect_near(hz_to_radians_per_sample(max, max), two_pi<T>);
        expect_near(hz_to_radians_per_sample(tiny, tiny), two_pi<T>);
        expect_near(radians_per_sample_to_hz(T{2}, max), max / pi<T>);
        EXPECT_EQ(hz_to_radians_per_sample(tiny, T{8}), tiny);
        EXPECT_EQ(radians_per_sample_to_hz(tiny, T{8}), tiny);
    }

    TYPED_TEST(ConversionsTest, DecibelReferencesAndRoundTrips)
    {
        using T = TypeParam;
        EXPECT_EQ(decibels_to_amplitude(T{0}), T{1});
        expect_near(decibels_to_amplitude(T{20}), 10);
        expect_near(decibels_to_amplitude(T{-20}), 0.1L);
        EXPECT_EQ(decibels_to_power(T{0}), T{1});
        expect_near(decibels_to_power(T{10}), 10);
        expect_near(decibels_to_power(T{-10}), 0.1L);
        expect_near(amplitude_to_decibels(T{0.5}), -6.0205999132796239043L);
        expect_near(power_to_decibels(T{0.5}), -3.0102999566398119521L);
        EXPECT_EQ(amplitude_to_power(T{0.5}), T{0.25});
        EXPECT_EQ(power_to_amplitude(T{0.25}), T{0.5});

        for (const T db : {T{-33.5}, T{-1}, T{0}, T{1}, T{33.5}})
        {
            expect_near(amplitude_to_decibels(decibels_to_amplitude(db)), db);
            expect_near(power_to_decibels(decibels_to_power(db)), db);
        }
        for (const T amplitude : {T{0.125}, T{0.75}, T{1}, T{3.5}})
        {
            expect_near(power_to_amplitude(amplitude_to_power(amplitude)), amplitude);
            expect_near(decibels_to_amplitude(amplitude_to_decibels(amplitude)), amplitude);
            expect_near(decibels_to_power(power_to_decibels(amplitude)), amplitude);
        }
    }

    TYPED_TEST(ConversionsTest, DecibelDomainsAndExtremes)
    {
        using T = TypeParam;
        constexpr T inf = std::numeric_limits<T>::infinity();
        constexpr T nan = std::numeric_limits<T>::quiet_NaN();
        constexpr T max = std::numeric_limits<T>::max();
        constexpr T tiny = std::numeric_limits<T>::denorm_min();

        for (const T zero : {T{0}, -T{0}})
        {
            EXPECT_TRUE(std::isinf(amplitude_to_decibels(zero)));
            EXPECT_LT(amplitude_to_decibels(zero), T{0});
            EXPECT_TRUE(std::isinf(power_to_decibels(zero)));
            EXPECT_LT(power_to_decibels(zero), T{0});
            EXPECT_FALSE(std::signbit(amplitude_to_power(zero)));
            EXPECT_FALSE(std::signbit(power_to_amplitude(zero)));
        }
        for (const T invalid : {T{-1}, -inf, nan})
        {
            EXPECT_TRUE(std::isnan(amplitude_to_decibels(invalid)));
            EXPECT_TRUE(std::isnan(power_to_decibels(invalid)));
            EXPECT_TRUE(std::isnan(amplitude_to_power(invalid)));
            EXPECT_TRUE(std::isnan(power_to_amplitude(invalid)));
        }

        EXPECT_EQ(decibels_to_amplitude(-inf), T{0});
        EXPECT_EQ(decibels_to_power(-inf), T{0});
        EXPECT_FALSE(std::signbit(decibels_to_amplitude(-inf)));
        EXPECT_FALSE(std::signbit(decibels_to_power(-inf)));
        EXPECT_TRUE(std::isinf(decibels_to_amplitude(inf)));
        EXPECT_TRUE(std::isinf(decibels_to_power(inf)));
        EXPECT_TRUE(std::isinf(amplitude_to_decibels(inf)));
        EXPECT_TRUE(std::isinf(power_to_decibels(inf)));
        EXPECT_TRUE(std::isinf(amplitude_to_power(inf)));
        EXPECT_TRUE(std::isinf(power_to_amplitude(inf)));
        EXPECT_TRUE(std::isnan(decibels_to_amplitude(nan)));
        EXPECT_TRUE(std::isnan(decibels_to_power(nan)));
        EXPECT_TRUE(std::isinf(decibels_to_amplitude(max)));
        EXPECT_TRUE(std::isinf(decibels_to_power(max)));
        EXPECT_TRUE(std::isinf(amplitude_to_power(max)));
        EXPECT_EQ(decibels_to_amplitude(-max), T{0});
        EXPECT_EQ(decibels_to_power(-max), T{0});
        EXPECT_EQ(amplitude_to_power(tiny), T{0});
        EXPECT_TRUE(is_finite(amplitude_to_decibels(tiny)));
        EXPECT_TRUE(is_finite(power_to_decibels(tiny)));
        EXPECT_GT(power_to_amplitude(tiny), T{0});
    }

    TYPED_TEST(ConversionsTest, EqualTemperamentReferencesAndRoundTrips)
    {
        using T = TypeParam;
        expect_near(midi_note_to_hz(T{57}), 220);
        expect_near(midi_note_to_hz(T{60}), 261.62556530059863468L);
        expect_near(midi_note_to_hz(T{69}), 440);
        expect_near(midi_note_to_hz(T{81}), 880);
        expect_near(midi_note_to_hz(T{69}, T{432}), 432);
        expect_near(midi_note_to_hz(T{69.5}, T{442}), 454.9515885964235L);
        for (const T note : {T{-12.5}, T{0}, T{57}, T{60}, T{69.5}, T{81}, T{140.25}})
        {
            // Cancellation around MIDI zero makes the reference note (69)
            // the appropriate minimum scale for an absolute error bound.
            const T tolerance = T{8} * std::numeric_limits<T>::epsilon()
                * (std::abs(note) + T{69});
            EXPECT_NEAR(hz_to_midi_note(midi_note_to_hz(note, T{442}), T{442}), note, tolerance);
        }
        EXPECT_EQ(semitones_to_ratio(T{12}), T{2});
        EXPECT_EQ(semitones_to_ratio(T{-12}), T{0.5});
        EXPECT_EQ(cents_to_ratio(T{1200}), T{2});
        expect_near(cents_to_ratio(T{100}), 1.0594630943592952646L);
        EXPECT_EQ(octaves_to_ratio(T{1}), T{2});
        EXPECT_EQ(octaves_to_ratio(T{-1}), T{0.5});
        EXPECT_EQ(semitones_to_cents(T{-1.5}), T{-150});
        EXPECT_EQ(octaves_to_semitones(T{0.5}), T{6});
        for (const T interval : {T{-3.5}, T{0}, T{2.25}})
        {
            expect_near(ratio_to_octaves(octaves_to_ratio(interval)), interval);
            expect_near(ratio_to_semitones(semitones_to_ratio(interval)), interval);
            expect_near(ratio_to_cents(cents_to_ratio(T{100} * interval)), T{100} * interval);
            expect_near(cents_to_semitones(semitones_to_cents(interval)), interval);
            expect_near(semitones_to_octaves(octaves_to_semitones(interval)), interval);
        }
    }

    TYPED_TEST(ConversionsTest, PitchDomainsAndExtremes)
    {
        using T = TypeParam;
        constexpr T inf = std::numeric_limits<T>::infinity();
        constexpr T nan = std::numeric_limits<T>::quiet_NaN();
        constexpr T max = std::numeric_limits<T>::max();
        constexpr T tiny = std::numeric_limits<T>::denorm_min();

        for (const T invalid : {T{0}, -T{0}, T{-1}, inf, -inf, nan})
        {
            EXPECT_TRUE(std::isnan(ratio_to_octaves(invalid)));
            EXPECT_TRUE(std::isnan(ratio_to_semitones(invalid)));
            EXPECT_TRUE(std::isnan(ratio_to_cents(invalid)));
            EXPECT_TRUE(std::isnan(hz_to_midi_note(invalid)));
            EXPECT_TRUE(std::isnan(hz_to_midi_note(T{440}, invalid)));
            EXPECT_TRUE(std::isnan(midi_note_to_hz(T{69}, invalid)));
        }
        for (const T invalid : {inf, -inf, nan})
        {
            EXPECT_TRUE(std::isnan(midi_note_to_hz(invalid)));
            EXPECT_TRUE(std::isnan(octaves_to_ratio(invalid)));
            EXPECT_TRUE(std::isnan(semitones_to_ratio(invalid)));
            EXPECT_TRUE(std::isnan(cents_to_ratio(invalid)));
            EXPECT_TRUE(std::isnan(semitones_to_cents(invalid)));
            EXPECT_TRUE(std::isnan(cents_to_semitones(invalid)));
            EXPECT_TRUE(std::isnan(octaves_to_semitones(invalid)));
            EXPECT_TRUE(std::isnan(semitones_to_octaves(invalid)));
        }
        EXPECT_TRUE(std::isinf(midi_note_to_hz(max)));
        EXPECT_EQ(midi_note_to_hz(-max), T{0});
        EXPECT_TRUE(std::isinf(octaves_to_ratio(max)));
        EXPECT_EQ(octaves_to_ratio(-max), T{0});
        EXPECT_TRUE(std::isinf(semitones_to_cents(max)));
        EXPECT_EQ(midi_note_to_hz(T{69}, tiny), tiny);
        EXPECT_EQ(midi_note_to_hz(T{69}, max), max);
        EXPECT_TRUE(is_finite(hz_to_midi_note(max, tiny)));
        EXPECT_TRUE(is_finite(hz_to_midi_note(tiny, max)));
        constexpr int shift = std::numeric_limits<T>::max_exponent;
        const T upward_note = T{69} + T{12} * static_cast<T>(shift);
        const T downward_note = T{69} - T{12} * static_cast<T>(shift + std::numeric_limits<T>::digits);
        EXPECT_EQ(midi_note_to_hz(upward_note, tiny), std::ldexp(tiny, shift));
        EXPECT_EQ(midi_note_to_hz(downward_note, max),
                  std::ldexp(max, -shift - std::numeric_limits<T>::digits));
    }

    TYPED_TEST(ConversionsTest, PhaseReferencesAndRoundTrips)
    {
        using T = TypeParam;
        constexpr long double pi_reference = 3.1415926535897932384626433832795L;
        expect_near(degrees_to_radians(T{180}), pi_reference);
        expect_near(degrees_to_radians(T{360}), 2 * pi_reference);
        expect_near(cycles_to_radians(T{0.5}), pi_reference);
        expect_near(degrees_to_radians(T{-180}), -pi_reference);
        expect_near(degrees_to_radians(T{720}), 4 * pi_reference);
        EXPECT_EQ(cycles_to_degrees(T{1}), T{360});
        for (const T cycles : {T{-4.5}, T{0}, T{0.25}, T{10.5}})
        {
            expect_near(radians_to_cycles(cycles_to_radians(cycles)), cycles);
            expect_near(degrees_to_cycles(cycles_to_degrees(cycles)), cycles);
            expect_near(radians_to_degrees(degrees_to_radians(cycles * T{360})), cycles * T{360});
        }
        for (const T invalid : {std::numeric_limits<T>::infinity(), -std::numeric_limits<T>::infinity(),
                                std::numeric_limits<T>::quiet_NaN()})
        {
            EXPECT_TRUE(std::isnan(degrees_to_radians(invalid)));
            EXPECT_TRUE(std::isnan(radians_to_degrees(invalid)));
            EXPECT_TRUE(std::isnan(cycles_to_radians(invalid)));
            EXPECT_TRUE(std::isnan(radians_to_cycles(invalid)));
            EXPECT_TRUE(std::isnan(cycles_to_degrees(invalid)));
            EXPECT_TRUE(std::isnan(degrees_to_cycles(invalid)));
        }
        EXPECT_TRUE(std::signbit(degrees_to_radians(-T{0})));
        EXPECT_TRUE(std::isinf(cycles_to_degrees(std::numeric_limits<T>::max())));
    }

    TYPED_TEST(ConversionsTest, EquivalentConversionPaths)
    {
        using T = TypeParam;
        for (const T value : {T{-15.5}, T{0}, T{7.25}, T{36}})
        {
            expect_near(semitones_to_ratio(value), cents_to_ratio(semitones_to_cents(value)));
            expect_near(degrees_to_radians(value), cycles_to_radians(degrees_to_cycles(value)));
            expect_near(decibels_to_power(value), amplitude_to_power(decibels_to_amplitude(value)));
        }
    }

    static_assert(hz_to_normalized_frequency(12000.0, 48000.0) == 0.25);
    static_assert(amplitude_to_power(0.5f) == 0.25f);
    static_assert(semitones_to_cents(1.5) == 150.0);
    static_assert(degrees_to_cycles(180.0f) == 0.5f);
}
