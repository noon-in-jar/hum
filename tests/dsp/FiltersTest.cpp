#include <hum/dsp/Biquad.hpp>
#include <hum/dsp/Constants.hpp>
#include <hum/dsp/Convolution.hpp>
#include <hum/dsp/Iir.hpp>
#include <hum/dsp/Spectrum.hpp>
#include <hum/dsp/StateVariableFilter.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::core;
    using namespace hum::dsp;

    constexpr double rate = 48000;
    constexpr AudioChannels stereo{ChannelLayout::stereo, 2};

    TEST(BiquadTest, ButterworthImpulseAndEndpointResponses)
    {
        const auto section = design_biquad(rate, {BiquadType::low_pass, rate / 4});
        ASSERT_TRUE(section);
        const std::span sections{&*section, 1};
        EXPECT_NEAR(std::abs(*frequency_response(sections, rate, 0)), 1, 1e-14);
        EXPECT_NEAR(std::abs(*frequency_response(sections, rate, rate / 4)), 1 / sqrt_two<double>, 1e-14);
        EXPECT_NEAR(std::abs(*frequency_response(sections, rate, rate / 2)), 0, 1e-14);

        constexpr std::array expected{0.2928932188134525, 0.585786437626905,
                                      0.242640687119285, -0.100505063388335};
        std::array<Sample, expected.size()> samples{};
        const auto block = *AudioView::create(samples, {}, samples.size(), SampleOrder::planar);
        Iir filter(*section);
        ASSERT_TRUE(filter.prepare({rate, block.frames(), {}}));
        for (int pass = 0; pass < 2; ++pass)
        {
            filter.reset();
            samples = {1};
            ASSERT_TRUE(filter.process({rate, 0, samples.size()}, block));
            for (std::size_t i = 0; i < samples.size(); ++i)
                EXPECT_NEAR(samples[i], expected[i], 4e-8);
        }
    }

    TEST(BiquadTest, EveryDesignHasStableExtremes)
    {
        constexpr std::array types{BiquadType::low_pass, BiquadType::high_pass, BiquadType::band_pass,
                                   BiquadType::notch, BiquadType::peak, BiquadType::low_shelf,
                                   BiquadType::high_shelf};
        for (auto type : types)
        {
            for (double frequency : {-1e20, 1e20})
                for (double q : {-1e20, 1e20})
                    for (double gain : {-1e20, 1e20})
                    {
                        const auto section = design_biquad(rate, {type, frequency, q, gain});
                        ASSERT_TRUE(section);
                        EXPECT_TRUE(section->stable());
                    }
        }

        EXPECT_FALSE(design_biquad(0, {}));
        EXPECT_FALSE(design_biquad(rate, {BiquadType::peak, 200, 1, NAN}));
        EXPECT_THROW((void)Iir(BiquadCoefficients{1, 0, 0, -2, 1}), std::invalid_argument);
        EXPECT_THROW((void)Iir(BiquadCoefficients{1, 0, 0, 0, -1.01}), std::invalid_argument);
        EXPECT_THROW((void)Iir(BiquadCoefficients{INFINITY}), std::invalid_argument);
    }

    TEST(StateVariableFilterTest, FixedParametersMatchReferenceBiquads)
    {
        constexpr double frequency = 3200;
        constexpr float q = 3;
        constexpr std::array modes{StateVariableOutput::low_pass, StateVariableOutput::high_pass,
                                   StateVariableOutput::band_pass, StateVariableOutput::notch};
        constexpr std::array types{BiquadType::low_pass, BiquadType::high_pass,
                                   BiquadType::band_pass, BiquadType::notch};
        const std::array signals{SignalView::scalar(frequency), SignalView::scalar(q)};
        for (std::size_t mode = 0; mode < modes.size(); ++mode)
        {
            std::array<Sample, 512> actual{1};
            auto expected = actual;
            const auto coefficients = design_biquad(rate, {types[mode], frequency, q});
            ASSERT_TRUE(coefficients);
            Iir reference(*coefficients);
            StateVariableFilter filter(modes[mode]);
            ASSERT_TRUE(reference.prepare({rate, expected.size(), {}}));
            ASSERT_TRUE(filter.prepare({rate, actual.size(), {}}));
            ASSERT_TRUE(reference.process({rate, 0, expected.size()},
                *AudioView::create(expected, {}, expected.size(), SampleOrder::planar)));
            ASSERT_TRUE(filter.process({rate, 0, actual.size()},
                *AudioView::create(actual, {}, actual.size(), SampleOrder::planar), signals));
            const double scale = modes[mode] == StateVariableOutput::band_pass ? q : 1;
            for (std::size_t i = 0; i < actual.size(); ++i)
                EXPECT_NEAR(actual[i], expected[i] * scale, 4e-7);
        }
    }

    TEST(StateVariableFilterTest, HighQCutoffSweepKeepsIndependentChannelsAndStreamingHistory)
    {
        constexpr std::size_t frames = 4096;
        constexpr SampleCount start = 100;
        std::vector<Sample> cutoff(frames);
        std::vector<Sample> samples(frames * stereo.count);
        for (std::size_t i = 0; i < frames; ++i)
        {
            cutoff[i] = static_cast<float>(rate * (i % 512) / 512);
            samples[2 * i] = static_cast<float>(std::sin(i * 0.11));
        }
        auto partitioned = samples;
        const auto block = *AudioView::create(partitioned, stereo, frames, SampleOrder::interleaved);
        const std::array signals{SignalView::audio(cutoff, start), SignalView::scalar(3200)};
        StateVariableFilter filter;
        ASSERT_TRUE(filter.prepare({rate, frames, stereo}));
        ASSERT_FALSE(filter.process({rate, start - 1, frames}, block, signals));
        EXPECT_EQ(partitioned, samples);

        ASSERT_TRUE(filter.process({rate, start, frames},
            *AudioView::create(samples, stereo, frames, SampleOrder::interleaved), signals));
        filter.reset();
        for (std::size_t i = 0; i < frames; i += 83)
        {
            const auto count = std::min<std::size_t>(83, frames - i);
            ASSERT_TRUE(filter.process({rate, start + i, count}, *block.subview(i, count), signals));
        }

        EXPECT_EQ(samples, partitioned);
        for (std::size_t i = 0; i < frames; ++i)
        {
            EXPECT_TRUE(std::isfinite(samples[2 * i]));
            EXPECT_EQ(samples[2 * i + 1], 0);
        }
    }

    TEST(ConvolutionTest, DirectAndFftMatchIndependentReferenceAcrossPartitions)
    {
        constexpr std::array<Sample, 7> taps{0.5f, -0.25f, 0, 1, 0.125f, -0.25f, 0.25f};
        constexpr std::size_t frames = 64;
        std::array<Sample, frames * stereo.count> input{};
        input[0] = 1;
        for (std::size_t frame = 0; frame < 35; ++frame)
            input[2 * frame + 1] = static_cast<float>(std::sin(frame * 0.34));
        std::array<Sample, input.size()> expected{};
        for (std::size_t frame = 0; frame < frames; ++frame)
            for (std::size_t channel = 0; channel < stereo.count; ++channel)
                for (std::size_t tap = 0; tap < taps.size() && tap <= frame; ++tap)
                    expected[2 * frame + channel] += taps[tap] * input[2 * (frame - tap) + channel];

        for (const std::size_t hop : {0, 1, 3, 16})
        {
            Convolution filter(taps, hop);
            EXPECT_EQ(filter.latency(), hop);
            ASSERT_TRUE(filter.prepare({rate, frames, stereo}));
            auto samples = input;
            const auto block = *AudioView::create(samples, stereo, frames, SampleOrder::interleaved);
            ASSERT_TRUE(filter.process({rate, 0, frames}, block));
            const auto whole = samples;
            filter.reset();
            samples = input;
            ASSERT_FALSE(filter.process({rate, 0, frames - 1}, block));
            EXPECT_EQ(samples, input);
            for (std::size_t frame = 0; frame < frames; frame += 5)
            {
                const auto count = std::min<std::size_t>(5, frames - frame);
                ASSERT_TRUE(filter.process({rate, frame, count}, *block.subview(frame, count)));
            }
            EXPECT_EQ(samples, whole);
            for (std::size_t frame = 0; frame < frames; ++frame)
                for (std::size_t channel = 0; channel < stereo.count; ++channel)
                    EXPECT_NEAR(samples[2 * frame + channel],
                                frame < hop ? 0 : expected[2 * (frame - hop) + channel], 2e-7);
        }
    }

    TEST(ConvolutionTest, RejectsInvalidImpulseAndHop)
    {
        constexpr std::array<Sample, 1> impulse{1};
        constexpr std::array<Sample, 1> invalid{std::numeric_limits<float>::infinity()};
        EXPECT_THROW((void)Convolution({}), std::invalid_argument);
        EXPECT_THROW((void)Convolution(invalid), std::invalid_argument);
        EXPECT_THROW((void)Convolution(impulse, Convolution::max_hop_size + 1), std::invalid_argument);
    }

    TEST(SpectrumTest, WindowedToneReportsPeakAmplitudeBinAndPhase)
    {
        constexpr std::size_t size = 256;
        constexpr std::size_t tone_bin = 19;
        constexpr double amplitude = 0.625;
        constexpr double phase = -0.4;
        std::array<Sample, size> samples{};
        std::array<SpectrumBin, size / 2 + 1> bins{};
        for (std::size_t i = 0; i < size; ++i)
            samples[i] = static_cast<float>(amplitude * std::cos(two_pi<double> * tone_bin * i / size + phase));

        for (auto window : {SpectrumWindow::rectangular, SpectrumWindow::hann,
                            SpectrumWindow::hamming, SpectrumWindow::blackman})
        {
            SpectrumAnalyzer analyzer(size, window);
            ASSERT_TRUE(analyzer.analyze(samples, bins));
            const auto peak = std::ranges::max_element(bins, {}, &SpectrumBin::magnitude);
            EXPECT_EQ(peak, bins.begin() + tone_bin);
            EXPECT_NEAR(peak->magnitude, amplitude, 1e-8);
            EXPECT_NEAR(peak->phase, phase, 1e-8);
        }
    }

    TEST(SpectrumTest, DcAndNyquistAreNotDoubledAndInvalidSizesAreRejected)
    {
        constexpr std::array<Sample, 4> samples{0.75f, -0.25f, 0.75f, -0.25f};
        std::array<SpectrumBin, 3> bins{};
        SpectrumAnalyzer analyzer(samples.size(), SpectrumWindow::rectangular);
        ASSERT_TRUE(analyzer.analyze(samples, bins));
        EXPECT_DOUBLE_EQ(bins[0].magnitude, 0.25);
        EXPECT_DOUBLE_EQ(bins[2].magnitude, 0.5);
        EXPECT_FALSE(analyzer.analyze(std::span(samples).first(3), bins));
        EXPECT_DOUBLE_EQ(bins[2].magnitude, 0.5);
        EXPECT_THROW((void)SpectrumAnalyzer(3), std::invalid_argument);
        EXPECT_THROW((void)SpectrumAnalyzer(SpectrumAnalyzer::max_size * 2), std::invalid_argument);
    }

    TEST(EqualizerTest, ShelfAndPeakTargetsMatchAndCascadeMatchesRenderedImpulse)
    {
        constexpr std::array bands{BiquadDesign{BiquadType::low_shelf, 300, 1, 6},
                                   BiquadDesign{BiquadType::peak, 2400, 2, -9},
                                   BiquadDesign{BiquadType::high_shelf, 7000, 1, 3}};
        const auto sections = design_equalizer(rate, bands);
        ASSERT_TRUE(sections);
        constexpr std::array targets{0.0, 2400.0, rate / 2};
        for (std::size_t i = 0; i < bands.size(); ++i)
        {
            const auto response = frequency_response(std::span(*sections).subspan(i, 1), rate, targets[i]);
            ASSERT_TRUE(response);
            EXPECT_NEAR(20 * std::log10(std::abs(*response)), bands[i].gain_db, 1e-10);
        }

        std::array<Sample, 4096> impulse{1};
        Iir filter(*sections);
        ASSERT_TRUE(filter.prepare({rate, impulse.size(), {}}));
        ASSERT_TRUE(filter.process({rate, 0, impulse.size()},
            *AudioView::create(impulse, {}, impulse.size(), SampleOrder::planar)));
        for (double frequency : targets)
        {
            std::complex<double> measured{};
            for (std::size_t i = 0; i < impulse.size(); ++i)
                measured += static_cast<double>(impulse[i]) * std::polar(1.0, -two_pi<double> * frequency * i / rate);
            const auto response = frequency_response(*sections, rate, frequency);
            ASSERT_TRUE(response);
            EXPECT_NEAR(std::abs(measured - *response), 0, 1e-7);
        }
    }
}
