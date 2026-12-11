#include <hum/dsp/Constants.hpp>
#include <hum/dsp/Fft.hpp>
#include <hum/dsp/Instruments.hpp>
#include <hum/dsp/PhysicalModel.hpp>
#include <hum/dsp/SamplePlayback.hpp>
#include <hum/dsp/Wavetable.hpp>

#include <algorithm>
#include <array>
#include <cmath>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::core;
    using namespace hum::dsp;

    template<std::size_t Size, class Source>
    auto spectrum(Source source)
    {
        std::array<std::complex<double>, Size> bins;
        for (auto& sample : bins)
            sample = source();
        FftPlan plan(Size);
        EXPECT_TRUE(plan.transform(bins, bins));
        return bins;
    }

    TEST(SynthesisTest, AdditiveSpectrumAndNyquistRejection)
    {
        constexpr std::array amplitudes{0.8f, -0.3f, 0.15f};
        AdditiveVoice voice;
        ASSERT_TRUE(voice.prepare(1024, amplitudes));
        const auto bins = spectrum<1024>([&] { return voice.next(31); });
        for (std::size_t i = 1; i < 512; ++i)
        {
            const auto expected = i % 31 == 0 && i / 31 <= amplitudes.size()
                ? -static_cast<double>(amplitudes[i / 31 - 1]) : 0.0;
            EXPECT_NEAR(bins[i].imag() / 512.0, expected, 1e-7);
            EXPECT_NEAR(bins[i].real() / 512.0, 0.0, 1e-7);
        }

        voice.reset();
        const auto high = spectrum<1024>([&] { return voice.next(256); });
        EXPECT_NEAR(std::abs(high[256]) / 512.0, 0.8, 1e-7);
        EXPECT_NEAR(std::abs(high[512]), 0.0, 1e-7);
    }

    TEST(SynthesisTest, FmMatchesReferenceSidebandsAndVoicesAreIndependent)
    {
        constexpr std::array operators{FmOperator{0.125, 1}};
        FmVoice voice;
        FmVoice other;
        ASSERT_TRUE(voice.prepare(1024, operators));
        ASSERT_TRUE(other.prepare(1024, operators));
        const auto bins = spectrum<1024>([&] { return voice.next(64); });
        // Bessel coefficients J0(1), J1(1), and J2(1) for sinusoidal modulation.
        constexpr std::array expected{0.1149034849, -0.4400505857, 0.7651976866,
                                      0.4400505857, 0.1149034849};
        for (std::size_t i = 0; i < expected.size(); ++i)
            EXPECT_NEAR(-bins[48 + 8 * i].imag() / 512.0, expected[i], 1e-7);

        EXPECT_EQ(other.next(64), 0.0f);
        voice.reset();
        EXPECT_EQ(voice.next(64), 0.0f);
        EXPECT_EQ(voice.next(64), other.next(64));
        const std::array<FmOperator, FmVoice::max_operators + 1> oversized{};
        EXPECT_FALSE(voice.prepare(1024, oversized));
        EXPECT_EQ(voice.next(64), other.next(64));
    }

    TEST(SynthesisTest, SubtractiveVoiceComposesFilterAndGate)
    {
        constexpr BiquadDesign low{BiquadType::low_pass, 50};
        constexpr BiquadDesign high{BiquadType::low_pass, 480};
        SubtractiveVoice muted;
        SubtractiveVoice bright;
        ASSERT_TRUE(muted.prepare(1024, Waveform::sine, low, {}));
        ASSERT_TRUE(bright.prepare(1024, Waveform::sine, high, {}));
        for (int i = 0; i < 128; ++i)
        {
            static_cast<void>(muted.next(256, true));
            static_cast<void>(bright.next(256, true));
        }
        const auto quiet = spectrum<128>([&] { return muted.next(256, true); });
        const auto loud = spectrum<128>([&] { return bright.next(256, true); });
        EXPECT_LT(std::abs(quiet[32]), std::abs(loud[32]) / 10.0);
        EXPECT_EQ(bright.next(256, false), 0.0f);
    }

    TEST(SynthesisTest, TableSetRemovesAboveNyquistPartialAndKeepsPhase)
    {
        std::array<Sample, 64> period{};
        for (std::size_t i = 0; i < period.size(); ++i)
        {
            const auto angle = two_pi<double> * static_cast<double>(i) / 64;
            period[i] = static_cast<Sample>(0.6 * std::sin(angle) + 0.3 * std::sin(7 * angle));
        }
        const auto table = BandLimitedWavetable::create(period);
        ASSERT_TRUE(table);
        EXPECT_FLOAT_EQ(table->lookup(1.0 / 64, 0.0), period[1]);
        EXPECT_FALSE(BandLimitedWavetable::create(std::span(period).first(63)));
        auto oscillator = WavetableOscillator::band_limited(table);
        AudioBuffer buffer;
        ASSERT_TRUE(buffer.prepare({}, 64));
        ASSERT_TRUE(oscillator.prepare({64, 64, {}}));
        const std::array frequency{SignalView::scalar(-8)};
        ASSERT_TRUE(oscillator.process({64, 0, 64}, buffer.view(), frequency));
        // At this pitch the seventh source harmonic would alias onto the fundamental.
        EXPECT_NEAR(*buffer.view().sample(0, 1), -0.6 * std::sin(pi<double> / 4.0), 1e-6);
        EXPECT_DOUBLE_EQ(oscillator.phase(), 0.0);
        EXPECT_NEAR(table->lookup(0.125, 0.5 / 8 - 1e-8), table->lookup(0.125, 0.5 / 8 + 1e-8), 1e-6);
    }

    TEST(SynthesisTest, GranularTimingInterpolationAndPoolExhaustion)
    {
        constexpr std::array samples{0.0f, 2.0f, 4.0f, 6.0f, 8.0f};
        const auto clip = SampleClip::create(10, samples);
        ASSERT_TRUE(clip);
        GrainSettings settings{.capacity = 1, .duration = 3, .density = 1, .position = 0.5, .pitch = 0.5};
        GranularVoice voice;
        ASSERT_TRUE(voice.prepare(10, clip, settings));
        for (int i = 0; i < 22; ++i)
            EXPECT_FLOAT_EQ(voice.next(), i % 10 == 1 ? 2.0f : 0.0f) << i;

        settings.density = 10;
        ASSERT_TRUE(voice.prepare(10, clip, settings));
        for (int i = 0; i < 12; ++i)
        {
            EXPECT_FLOAT_EQ(voice.next(), i % 3 == 1 ? 2.0f : 0.0f) << i;
            EXPECT_EQ(voice.active_grains(), i % 3 == 2 ? 0u : 1u);
        }
        EXPECT_FLOAT_EQ(voice.next(false), 0.0f);
        EXPECT_EQ(voice.active_grains(), 0u);
    }

    TEST(SynthesisTest, GrainVariationIsRepeatableAndSeeded)
    {
        constexpr std::array samples{0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f};
        const auto clip = SampleClip::create(8, samples);
        GrainSettings settings{.duration = 5, .density = 4, .position = 1.5, .position_jitter = 1.0,
                               .pitch = 0.4, .pitch_jitter = 0.25, .seed = 11};
        GranularVoice voice;
        GranularVoice different;
        ASSERT_TRUE(voice.prepare(8, clip, settings));
        ++settings.seed;
        ASSERT_TRUE(different.prepare(8, clip, settings));
        std::array<Sample, 32> reference{};
        bool varies = false;
        for (auto& sample : reference)
        {
            sample = voice.next();
            varies |= sample != different.next();
        }
        EXPECT_TRUE(varies);
        voice.reset();
        for (const auto sample : reference)
            EXPECT_EQ(voice.next(), sample);
    }

    TEST(SynthesisTest, SampleRatePitchLoopSeamReleaseAndEnd)
    {
        constexpr std::array samples{0.0f, 1.0f, 2.0f, 3.0f, 4.0f};
        const auto clip = SampleClip::create(8, samples);
        ASSERT_TRUE(clip);
        SampleVoice voice;
        ASSERT_TRUE(voice.prepare(8, clip, 0.5, SampleLoop{1, 3}, {.release = 4}));
        constexpr std::array<Sample, 8> expected{0, 0.5f, 1, 1.5f, 2, 1.5f, 1, 1.5f};
        for (const auto sample : expected)
            EXPECT_FLOAT_EQ(voice.next(true), sample);

        EXPECT_FLOAT_EQ(voice.next(false), 2.0f);
        EXPECT_FLOAT_EQ(voice.next(false), 2.5f * 0.75f);
        EXPECT_FLOAT_EQ(voice.next(false), 3.0f * 0.5f);
        EXPECT_EQ(voice.next(true), 0.0f);
        EXPECT_FALSE(voice.prepare(8, clip, 1, SampleLoop{3, 3}));
        EXPECT_FLOAT_EQ(voice.next(true), 0.5f);

        ASSERT_TRUE(voice.prepare(4, clip));
        for (const auto sample : {0.0f, 2.0f, 4.0f, 0.0f})
            EXPECT_FLOAT_EQ(voice.next(true), sample);
        EXPECT_FALSE(voice.playing());
        EXPECT_FLOAT_EQ(voice.next(true), 0.0f);
        static_cast<void>(voice.next(false));
        EXPECT_FLOAT_EQ(voice.next(true), 0.0f);
        EXPECT_TRUE(voice.playing());

        ASSERT_TRUE(voice.prepare(8, clip, 1e30, SampleLoop{1, 3}));
        EXPECT_FLOAT_EQ(voice.next(true), 0.0f);
        EXPECT_FLOAT_EQ(voice.next(true), 2.0f);
    }

    TEST(SynthesisTest, NoiseLayersSumAndResetTheirSeedsAndHistories)
    {
        constexpr std::array layers{NoiseLayer{{BiquadType::low_pass, 100}, 0.3f, 5},
                                    NoiseLayer{{BiquadType::high_pass, 200}, 0.6f, 6}};
        NoiseVoice voice;
        NoiseVoice low;
        NoiseVoice high;
        ASSERT_TRUE(voice.prepare(1024, layers, {}));
        ASSERT_TRUE(low.prepare(1024, std::span(layers).first(1), {}));
        ASSERT_TRUE(high.prepare(1024, std::span(layers).last(1), {}));
        std::array<Sample, 64> reference{};
        for (auto& sample : reference)
        {
            sample = voice.next(true);
            EXPECT_NEAR(sample, low.next(true) + high.next(true), 1e-7);
        }
        voice.reset();
        for (const auto sample : reference)
            EXPECT_EQ(voice.next(true), sample);
        EXPECT_EQ(voice.next(false), 0.0f);
    }

    TEST(SynthesisTest, PluckedStringFundamentalAndDecay)
    {
        PluckedString voice;
        ASSERT_TRUE(voice.prepare(8192, 129.5, 0.98, 3));
        ASSERT_TRUE(voice.pluck());
        for (int i = 0; i < 512; ++i)
            static_cast<void>(voice.next());
        const auto bins = spectrum<4096>([&] { return voice.next(); });
        const auto band = std::span(bins).subspan(45, 70);
        const auto peak = std::ranges::max_element(band, {}, [](auto bin) { return std::abs(bin); });
        EXPECT_NEAR(2.0 * static_cast<double>(peak - band.begin() + 45), 129.5, 2.0);
        EXPECT_GT(std::abs(*peak), 1.0);
        for (int i = 0; i < 20000; ++i)
            static_cast<void>(voice.next());
        const auto tail = spectrum<4096>([&] { return voice.next(); });
        EXPECT_LT(std::abs(tail[65]), std::abs(*peak) * 0.01);

        EXPECT_FALSE(voice.prepare(8192, 4096, 0.98));
        ASSERT_TRUE(voice.prepare(8192, 2048, std::nextafter(1.0, 0.0)));
        ASSERT_TRUE(voice.pluck());
        for (int i = 0; i < 20000; ++i)
            EXPECT_LE(std::abs(voice.next()), 1.0f);
        voice.reset();
        EXPECT_EQ(voice.next(), 0.0f);
    }

    TEST(SynthesisTest, ModalImpulseMatchesFrequencyAndT60WithStableExtremeSettings)
    {
        constexpr std::array modes{ResonantMode{128, 0.5, 0.8f}};
        ModalVoice voice;
        ASSERT_TRUE(voice.prepare(1024, modes, 2));
        ASSERT_TRUE(voice.strike());
        for (int i = 0; i <= 512; ++i)
        {
            const double expected = 0.8 * std::pow(0.001, i / 512.0) * std::cos(two_pi<double> * i / 8.0);
            EXPECT_NEAR(voice.next(), expected, 1e-7);
        }
        voice.reset();
        ASSERT_TRUE(voice.strike_noise(7, 0.3));
        std::array<Sample, 16> reference{};
        for (auto& sample : reference)
            sample = voice.next();
        voice.reset();
        ASSERT_TRUE(voice.strike_noise(7, 0.3));
        for (const auto sample : reference)
            EXPECT_EQ(voice.next(), sample);

        std::array<ResonantMode, ModalVoice::max_modes> extreme{};
        extreme.fill({std::nextafter(512.0, 0.0), 1e300, 1.0f});
        ASSERT_TRUE(voice.prepare(1024, extreme));
        ASSERT_TRUE(voice.strike());
        for (int i = 0; i < 1000; ++i)
            EXPECT_LE(std::abs(voice.next()), 64.00001f);
        EXPECT_FALSE(voice.strike_noise(0));
    }
}
