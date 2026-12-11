#include <hum/dsp/Constants.hpp>
#include <hum/dsp/Fft.hpp>
#include <hum/dsp/Generator.hpp>
#include <hum/dsp/Lfo.hpp>
#include <hum/dsp/Wavetable.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::core;
    using namespace hum::dsp;

    AudioView mono(std::span<Sample> samples)
    {
        return AudioView::create(samples, {}, samples.size(), SampleOrder::planar).value();
    }

    TEST(BandLimitingTest, ReducesFoldedHarmonicsInDiscontinuousWaves)
    {
        constexpr std::size_t count = 1024;
        constexpr std::size_t fundamental = 173;
        FftPlan fft(count);
        std::vector<std::complex<double>> bins(count);
        std::vector<Sample> samples(count);
        const std::array signals{SignalView::scalar(fundamental), SignalView::scalar(0.31f)};
        for (auto shape : {Waveform::saw, Waveform::square, Waveform::pulse})
        {
            std::array<double, 2> alias_ratios{};
            std::size_t i = 0;
            for (auto mode : {BandLimiting::naive, BandLimiting::poly_blep})
            {
                Oscillator oscillator(shape, mode);
                ASSERT_TRUE(oscillator.prepare({count, count, {}}));
                ASSERT_TRUE(oscillator.process({count, 0, count}, mono(samples), signals));
                std::copy(samples.begin(), samples.end(), bins.begin());
                ASSERT_TRUE(fft.transform(bins, bins));
                // Only the fundamental and second harmonic fit below Nyquist.
                double alias_energy = 0.0;
                for (std::size_t bin = 1; bin <= count / 2; ++bin)
                {
                    if (bin != fundamental && bin != 2 * fundamental)
                        alias_energy += std::norm(bins[bin]);
                }
                ASSERT_GT(std::abs(bins[fundamental]) / count, 0.15);
                alias_ratios[i++] = alias_energy / std::norm(bins[fundamental]);
            }
            EXPECT_LT(alias_ratios[1], 0.15 * alias_ratios[0]) << static_cast<int>(shape);
        }
    }

    TEST(BandLimitingTest, PwmAndSignedFmStayBoundedAcrossBlocks)
    {
        constexpr std::array<Sample, 8> widths{0, 1, 0.99f, 0.01f, 0.25f, 0.75f, 0.25f, 0.8f};
        constexpr std::array<Sample, 8> frequencies{15, -20, 25, -31, 32, -32, 33, 0};
        const std::array signals{SignalView::audio(frequencies, 0), SignalView::audio(widths, 0)};
        std::array<Sample, 8> whole{}, split{};
        Oscillator first(Waveform::pulse, BandLimiting::poly_blep);
        Oscillator second(Waveform::pulse, BandLimiting::poly_blep);
        ASSERT_TRUE(first.prepare({64, 8, {}}));
        ASSERT_TRUE(second.prepare({64, 5, {}}));
        ASSERT_TRUE(first.process({64, 0, 8}, mono(whole), signals));
        ASSERT_TRUE(second.process({64, 0, 5}, mono(std::span(split).first(5)), signals));
        ASSERT_TRUE(second.process({64, 5, 3}, mono(std::span(split).last(3)), signals));
        EXPECT_EQ(split, whole);
        EXPECT_EQ(first.phase(), second.phase());
        EXPECT_DOUBLE_EQ(first.phase(), 53.0 / 64.0);
        for (auto sample : whole)
        {
            EXPECT_TRUE(std::isfinite(sample));
            EXPECT_LE(std::abs(sample), 1.0f);
        }
        EXPECT_EQ(whole[0], -1);
        EXPECT_EQ(whole[1], 1);
        EXPECT_FLOAT_EQ(whole[4], -0.5f);
        EXPECT_FLOAT_EQ(whole[5], 0.5f);
        EXPECT_EQ(whole[6], 0);
    }

    TEST(GeneratorTest, SeedAndResetRepeatAcrossBlockPartitions)
    {
        for (auto shape : {GeneratorShape::white_noise, GeneratorShape::pink_noise, GeneratorShape::brown_noise})
        {
            std::array<Sample, 64> whole{}, split{}, other{};
            Generator source(shape, 42), different(shape, 43);
            ASSERT_TRUE(source.prepare({48000, 64, {}}));
            ASSERT_TRUE(different.prepare({48000, 64, {}}));
            ASSERT_TRUE(source.process({48000, 0, 64}, mono(whole)));
            ASSERT_TRUE(different.process({48000, 0, 64}, mono(other)));
            source.reset();
            ASSERT_TRUE(source.process({48000, 21, 33}, mono(std::span(split).first(33))));
            ASSERT_TRUE(source.process({48000, 99, 31}, mono(std::span(split).last(31))));
            EXPECT_EQ(whole, split);
            EXPECT_NE(whole, other);
        }
    }

    TEST(GeneratorTest, NoiseHasExpectedWhiteStatisticsAndSpectralSlopes)
    {
        constexpr std::size_t count = 4096;
        constexpr std::size_t segments = 32;
        FftPlan fft(count);
        std::vector<std::complex<double>> bins(count);
        std::vector<Sample> samples(count);
        struct Expected
        {
            GeneratorShape shape;
            double slope;
        };
        for (auto [shape, expected_slope] : {Expected{GeneratorShape::white_noise, 0},
                                            Expected{GeneratorShape::pink_noise, -3},
                                            Expected{GeneratorShape::brown_noise, -6}})
        {
            Generator source(shape, 12345);
            ASSERT_TRUE(source.prepare({48000, count, {}}));
            double sum = 0.0, squares = 0.0, low = 0.0, high = 0.0;
            for (std::size_t part = 0; part < segments; ++part)
            {
                ASSERT_TRUE(source.process({48000, part * count, count}, mono(samples)));
                for (std::size_t i = 0; i < count; ++i)
                {
                    const double sample = samples[i];
                    ASSERT_TRUE(std::isfinite(sample));
                    ASSERT_LE(std::abs(sample), 1.0);
                    sum += sample;
                    squares += sample * sample;
                    const double window = std::sin(pi<double> * i / count);
                    bins[i] = sample * window * window;
                }
                ASSERT_TRUE(fft.transform(bins, bins));
                for (std::size_t bin = 16; bin < 32; ++bin)
                    low += std::norm(bins[bin]);
                for (std::size_t bin = 128; bin < 256; ++bin)
                    high += std::norm(bins[bin]);
            }
            const double mean = sum / (segments * count);
            EXPECT_NEAR(mean, 0.0, 0.01);
            if (shape == GeneratorShape::white_noise)
            {
                EXPECT_NEAR(squares / (segments * count) - mean * mean, 1.0 / 3.0, 0.01);
            }
            const double slope = 10.0 * std::log10(high / (8.0 * low)) / 3.0;
            EXPECT_NEAR(slope, expected_slope, 0.45);
        }
    }

    TEST(GeneratorTest, ImpulseRearmsAndConstantReplicatesAcrossLayouts)
    {
        constexpr AudioChannels stereo{ChannelLayout::stereo, 2};
        std::array<Sample, 6> samples{};
        const auto block = AudioView::create(samples, stereo, 3, SampleOrder::interleaved).value();
        Generator impulse(GeneratorShape::impulse, 0, 0.25f);
        ASSERT_TRUE(impulse.prepare({48000, 3, stereo}));
        ASSERT_TRUE(impulse.process({48000, 9, 0}, block.subview(0, 0).value()));
        EXPECT_FALSE(impulse.process({44000, 9, 3}, block));
        ASSERT_TRUE(impulse.process({48000, 9, 3}, block));
        EXPECT_EQ(samples, (std::array<Sample, 6>{0.25f, 0.25f, 0, 0, 0, 0}));
        ASSERT_TRUE(impulse.process({48000, 12, 3}, block));
        EXPECT_EQ(samples, (std::array<Sample, 6>{}));
        impulse.reset();
        ASSERT_TRUE(impulse.process({48000, 15, 3}, block));
        EXPECT_EQ(samples[0], 0.25f);

        Generator constant(GeneratorShape::constant, 0, -2.0f);
        ASSERT_TRUE(constant.prepare({48000, 3, stereo}));
        ASSERT_TRUE(constant.process({48000, 0, 3}, block));
        EXPECT_EQ(samples, (std::array<Sample, 6>{-2, -2, -2, -2, -2, -2}));
    }

    TEST(WavetableTest, CopiesInputAndInterpolatesAcrossCycleBoundary)
    {
        std::array<Sample, 4> input{0, 1, 0, -1};
        const auto table = Wavetable::create(input);
        ASSERT_TRUE(table);
        input.fill(9);
        EXPECT_EQ(table->lookup(0.0), 0);
        EXPECT_EQ(table->lookup(1.0), 0);
        EXPECT_EQ(table->lookup(0.25), 1);
        EXPECT_EQ(table->lookup(0.125), 0.5f);
        EXPECT_EQ(table->lookup(0.875), -0.5f);
        EXPECT_EQ(table->lookup(-0.125), -0.5f);
        EXPECT_EQ(table->lookup(std::numeric_limits<double>::quiet_NaN()), 0);
        EXPECT_FALSE(Wavetable::create(std::span(input).first(1)));
        input.back() = std::numeric_limits<Sample>::infinity();
        EXPECT_FALSE(Wavetable::create(input));
    }

    TEST(WavetableTest, TracksPitchAndPreservesPhaseWhenFrequencyChanges)
    {
        constexpr std::array<Sample, 4> input{0, 1, 0, -1};
        WavetableOscillator oscillator(Wavetable::create(input));
        ASSERT_TRUE(oscillator.prepare({48000, 8, {}}));
        std::array<Sample, 8> output{};
        constexpr std::array forward{SignalView::scalar(6000)};
        ASSERT_TRUE(oscillator.process({48000, 0, 8}, mono(output), forward));
        EXPECT_EQ(output, (std::array<Sample, 8>{0, 0.5f, 1, 0.5f, 0, -0.5f, -1, -0.5f}));
        ASSERT_TRUE(oscillator.process({48000, 8, 3}, mono(std::span(output).first(3)), forward));
        EXPECT_EQ(oscillator.phase(), 0.375);
        constexpr std::array reverse{SignalView::scalar(-12000)};
        ASSERT_TRUE(oscillator.process({48000, 11, 2}, mono(std::span(output).first(2)), reverse));
        EXPECT_EQ(output[0], 0.5f);
        EXPECT_EQ(output[1], 0.5f);
        EXPECT_EQ(oscillator.phase(), 0.875);
    }

    TEST(LfoTest, ConvertsAudioFramesToControlTicksAndKeepsPhase)
    {
        Lfo lfo;
        ASSERT_TRUE(lfo.prepare(48000, 480, 4, 25));
        std::array<Sample, 2> first{}, second{};
        ASSERT_FALSE(lfo.prepare(48000, 480, 4, 51));
        const auto initial = lfo.render(first, 120);
        ASSERT_TRUE(initial);
        EXPECT_EQ(initial->rate(), SignalRate::control);
        EXPECT_FALSE(initial->value_at(119));
        EXPECT_EQ(initial->value_at(599), 0);
        EXPECT_EQ(initial->value_at(600), 1);
        EXPECT_EQ(initial->value_at(1079), 1);
        EXPECT_FALSE(initial->value_at(1080));
        EXPECT_FALSE(lfo.render(second, std::numeric_limits<SampleCount>::max()));
        const auto next = lfo.render(second, 1080);
        ASSERT_TRUE(next);
        EXPECT_NEAR(second[0], 0.0, 1e-7);
        EXPECT_FLOAT_EQ(second[1], -1.0f);
        lfo.reset();
        ASSERT_TRUE(lfo.render(second, 0));
        EXPECT_EQ(first, second);
    }
}
