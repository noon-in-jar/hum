#include "AllocationProbe.hpp"

#include <hum/core/AudioBuffer.hpp>
#include <hum/dsp/Automation.hpp>
#include <hum/dsp/Envelope.hpp>
#include <hum/dsp/Effects.hpp>
#include <hum/dsp/Gain.hpp>
#include <hum/dsp/Generator.hpp>
#include <hum/dsp/Lfo.hpp>
#include <hum/dsp/Instruments.hpp>
#include <hum/dsp/Modulation.hpp>
#include <hum/dsp/PhysicalModel.hpp>
#include <hum/dsp/SamplePlayback.hpp>
#include <hum/dsp/Oscillator.hpp>
#include <hum/dsp/Convolution.hpp>
#include <hum/dsp/Iir.hpp>
#include <hum/dsp/Spectrum.hpp>
#include <hum/dsp/StateVariableFilter.hpp>
#include <hum/dsp/Wavetable.hpp>

#include <array>
#include <new>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::core;
    using namespace hum::dsp;
    using hum::test::AllocationProbe;

    class AllocatingProcessor final : public Processor
    {
    public:
        bool prepare(ProcessingSpec spec) noexcept override { return spec.valid(); }
        void reset() noexcept override {}
        std::span<const ParameterInfo> parameters() const noexcept override { return {}; }

        bool process(ProcessingContext, AudioView, std::span<const SignalView>) noexcept override
        {
            // Call the replacement functions explicitly so new-expression elision cannot hide the test.
            constexpr auto alignment = std::align_val_t{64};
            try
            {
                auto* allocation = ::operator new(64);
                ::operator delete(allocation);
                auto* aligned = ::operator new(64, alignment);
                ::operator delete(aligned, alignment);
                auto* nothrow = ::operator new(64, std::nothrow);
                if (!nothrow)
                    return false;
                ::operator delete(nothrow);
                return true;
            }
            catch (const std::bad_alloc&)
            {
                return false;
            }
        }
    };

    TEST(ProcessingAllocationTest, PreparedEffectsDoNotAllocateOrFree)
    {
        constexpr AudioChannels stereo{ChannelLayout::stereo, 2};
        AudioBuffer buffer;
        ASSERT_TRUE(buffer.prepare(stereo, 512));
        Delay delay(DelaySettings::chorus());
        Phaser phaser;
        Reverb reverb;
        Dynamics dynamics;
        Waveshaper shaper;
        Bitcrusher crusher;
        PitchShift pitch(1.5, 256);
        StereoMix mix;
        for (auto* processor : std::array<Processor*, 8>{
                 &delay, &phaser, &reverb, &dynamics, &shaper, &crusher, &pitch, &mix})
        {
            ASSERT_TRUE(processor->prepare({8000, 512, stereo}));
            *buffer.view().sample(0, 0) = 1;
            bool processed = false;
            std::size_t allocations = 0;
            std::size_t deallocations = 0;
            {
                AllocationProbe probe;
                processed = processor->process({8000, 0, 512}, buffer.view());
                processor->reset();
                allocations = probe.allocations;
                deallocations = probe.deallocations;
            }
            EXPECT_TRUE(processed);
            EXPECT_EQ(allocations, 0u);
            EXPECT_EQ(deallocations, 0u);
        }
    }

    TEST(ProcessingAllocationTest, PreparedGainAndViewsDoNotAllocateOrFree)
    {
        constexpr AudioChannels stereo{ChannelLayout::stereo, 2};
        AudioBuffer buffer;
        ASSERT_TRUE(buffer.prepare(stereo, 8, SampleOrder::interleaved));
        Gain gain;
        Processor& processor = gain;
        ASSERT_TRUE(processor.prepare({48000, 8, stereo}));
        constexpr std::array values{SignalView::scalar(0.5f)};
        bool processed = false;
        std::size_t allocations = 0;
        std::size_t deallocations = 0;
        {
            const auto part = buffer.view().subview(2, 5);
            ASSERT_TRUE(part);
            *part->sample(1, 4) = 0.75f;
        }
        {
            AllocationProbe probe;
            const auto part = buffer.view().subview(2, 5).value();
            processor.reset();
            processed = processor.process({48000, 20, 5}, part, values);
            allocations = probe.allocations;
            deallocations = probe.deallocations;
        }

        EXPECT_TRUE(processed);
        EXPECT_EQ(allocations, 0u);
        EXPECT_EQ(deallocations, 0u);
        EXPECT_EQ(*buffer.view().sample(1, 6), 0.375f);
    }

    TEST(ProcessingAllocationTest, OscillatorModulationAndPhaseResetDoNotAllocateOrFree)
    {
        AudioBuffer buffer;
        ASSERT_TRUE(buffer.prepare({}, 4));
        Oscillator oscillator;
        Processor& processor = oscillator;
        ASSERT_TRUE(processor.prepare({8, 4, {}}));
        constexpr std::array<Sample, 4> resets{-1, 0.25f, -1, -1};
        const std::array signals{SignalView::scalar(2), SignalView::scalar(0.5f), SignalView::audio(resets, 0)};
        bool processed = false;
        std::size_t allocations = 0;
        std::size_t deallocations = 0;
        {
            AllocationProbe probe;
            processor.reset();
            processed = processor.process({8, 0, 4}, buffer.view(), signals);
            allocations = probe.allocations;
            deallocations = probe.deallocations;
        }

        EXPECT_TRUE(processed);
        EXPECT_EQ(allocations, 0u);
        EXPECT_EQ(deallocations, 0u);
        EXPECT_EQ(*buffer.view().sample(0, 1), 1.0f);
    }

    TEST(ProcessingAllocationTest, GeneratorsAndControlRenderingDoNotAllocateOrFree)
    {
        constexpr ProcessingSpec spec{48000, 4, {}};
        constexpr ProcessingContext context{48000, 0, 4};
        constexpr std::array<Sample, 4> wave{0, 1, 0, -1};
        constexpr std::array frequency{SignalView::scalar(6000)};
        std::array<Sample, 4> samples{}, controls{};
        const auto block = AudioView::create(samples, {}, samples.size(), SampleOrder::planar).value();
        Generator pink(GeneratorShape::pink_noise, 7), brown(GeneratorShape::brown_noise, 7);
        Oscillator pulse(Waveform::pulse, BandLimiting::poly_blep);
        WavetableOscillator wavetable(Wavetable::create(wave));
        Lfo lfo;
        ASSERT_TRUE(pink.prepare(spec));
        ASSERT_TRUE(brown.prepare(spec));
        ASSERT_TRUE(pulse.prepare(spec));
        ASSERT_TRUE(wavetable.prepare(spec));
        ASSERT_TRUE(lfo.prepare(48000, 480, 4, 25));

        std::array<bool, 5> processed{};
        std::size_t allocations = 0;
        std::size_t deallocations = 0;
        {
            AllocationProbe probe;
            pink.reset();
            brown.reset();
            pulse.reset();
            wavetable.reset();
            lfo.reset();
            processed = {pink.process(context, block), brown.process(context, block),
                         pulse.process(context, block, frequency), wavetable.process(context, block, frequency),
                         lfo.render(controls, 0).has_value()};
            allocations = probe.allocations;
            deallocations = probe.deallocations;
        }

        EXPECT_EQ(processed, (std::array{true, true, true, true, true}));
        EXPECT_EQ(allocations, 0u);
        EXPECT_EQ(deallocations, 0u);
    }

    TEST(ProcessingAllocationTest, EnvelopeAutomationAndModulationDoNotAllocateOrFree)
    {
        constexpr ProcessingSpec spec{48000, 4, {}};
        constexpr ProcessingContext context{48000, 8, 4};
        constexpr std::array points{Breakpoint{8, 0}, Breakpoint{11, 1}};
        constexpr std::array routes{ModulationRoute{0, 0, 0.5f}};
        constexpr std::array gate{SignalView::scalar(1)};
        std::array<Sample, 4> envelope_samples{}, automation{}, smoothed{}, modulation{};
        const auto block = AudioView::create(envelope_samples, {}, 4, SampleOrder::planar).value();
        Envelope envelope({EnvelopeMode::adsr, EnvelopeShape::exponential, 2, 1, 0.5f, 4});
        BreakpointCurve curve;
        OnePoleSmoother smoother;
        ModulationMatrix matrix;
        AmplitudeModulation am(AmplitudeModulationMode::amplitude);
        ASSERT_TRUE(envelope.prepare(spec));
        ASSERT_TRUE(curve.configure(points));
        ASSERT_TRUE(smoother.prepare(spec.sample_rate, 0.01));
        ASSERT_TRUE(matrix.configure(routes));
        ASSERT_TRUE(am.prepare(spec));

        const auto target = SignalView::audio(automation, context.sample_position);
        const std::array sources{SignalView::audio(smoothed, context.sample_position)};
        const std::array am_signals{SignalView::audio(modulation, context.sample_position)};
        std::array<Sample, 2> control{};
        bool processed = false;
        std::size_t allocations = 0;
        std::size_t deallocations = 0;
        {
            AllocationProbe probe;
            processed = envelope.process(context, block, gate) && curve.render(context, automation)
                && smoother.render(context, target, smoothed)
                && matrix.render(0, context, SignalView::scalar(0), sources, -1, 1, modulation)
                && am.process(context, block, am_signals)
                && convert_signal_rate(am_signals.front(), context.sample_position, 2, control).has_value();
            allocations = probe.allocations;
            deallocations = probe.deallocations;
        }

        EXPECT_TRUE(processed);
        EXPECT_EQ(allocations, 0u);
        EXPECT_EQ(deallocations, 0u);
    }

    TEST(ProcessingAllocationTest, DetectsDeliberateProcessorAllocations)
    {
        AudioBuffer buffer;
        ASSERT_TRUE(buffer.prepare({}, 1));
        AllocatingProcessor allocating;
        Processor& processor = allocating;
        ASSERT_TRUE(processor.prepare({48000, 1, {}}));
        bool processed = false;
        std::size_t allocations = 0;
        std::size_t deallocations = 0;
        {
            AllocationProbe probe;
            processed = processor.process({48000, 0, 1}, buffer.view());
            allocations = probe.allocations;
            deallocations = probe.deallocations;
        }
        EXPECT_TRUE(processed);
        EXPECT_EQ(allocations, 3u);
        EXPECT_EQ(deallocations, 3u);
    }

    TEST(ProcessingAllocationTest, PreparedFiltersAndSpectrumDoNotAllocateOrFree)
    {
        constexpr std::size_t frames = 16;
        constexpr ProcessingSpec spec{48000, frames, {}};
        constexpr ProcessingContext context{48000, 0, frames};
        constexpr std::array<Sample, 3> impulse{1, 0.5f, -0.25f};
        std::array<Sample, frames> samples{1};
        std::array<SpectrumBin, frames / 2 + 1> bins{};
        const auto block = *AudioView::create(samples, {}, frames, SampleOrder::planar);
        const auto coefficients = design_biquad(spec.sample_rate, {});
        ASSERT_TRUE(coefficients);
        Iir iir(*coefficients);
        StateVariableFilter svf;
        Convolution direct(impulse);
        Convolution fft(impulse, 3);
        SpectrumAnalyzer spectrum(frames);
        const std::array<Processor*, 4> processors{&iir, &svf, &direct, &fft};
        for (auto* processor : processors)
            ASSERT_TRUE(processor->prepare(spec));

        bool processed = true;
        std::size_t allocations = 0;
        std::size_t deallocations = 0;
        {
            AllocationProbe probe;
            for (auto* processor : processors)
            {
                processor->reset();
                processed &= processor->process(context, block);
            }
            processed &= spectrum.analyze(samples, bins);
            allocations = probe.allocations;
            deallocations = probe.deallocations;
        }

        EXPECT_TRUE(processed);
        EXPECT_EQ(allocations, 0u);
        EXPECT_EQ(deallocations, 0u);
    }
    TEST(ProcessingAllocationTest, PreparedSynthesisVoicesDoNotAllocateOrFree)
    {
        constexpr std::array pcm{0.0f, 0.5f, 0.0f, -0.5f};
        const auto clip = SampleClip::create(48000, pcm);
        const auto table = BandLimitedWavetable::create(pcm);
        ASSERT_TRUE(clip);
        ASSERT_TRUE(table);
        AdditiveVoice additive;
        FmVoice fm;
        SubtractiveVoice subtractive;
        NoiseVoice noise;
        SampleVoice sample;
        GranularVoice granular;
        PluckedString string;
        ModalVoice modal;
        auto oscillator = WavetableOscillator::band_limited(table);
        AudioBuffer buffer;
        ASSERT_TRUE(buffer.prepare({}, 16));
        ASSERT_TRUE(additive.prepare(48000, pcm));
        const std::array operators{FmOperator{}};
        ASSERT_TRUE(fm.prepare(48000, operators));
        ASSERT_TRUE(subtractive.prepare(48000, Waveform::saw, {}, {}));
        const std::array layers{NoiseLayer{}};
        ASSERT_TRUE(noise.prepare(48000, layers, {}));
        ASSERT_TRUE(sample.prepare(48000, clip, 0.75, SampleLoop{0, 4}));
        ASSERT_TRUE(granular.prepare(48000, clip, {.capacity = 2, .duration = 5, .density = 48000}));
        ASSERT_TRUE(string.prepare(48000, 440, 0.97));
        const std::array modes{ResonantMode{}};
        ASSERT_TRUE(modal.prepare(48000, modes));
        ASSERT_TRUE(oscillator.prepare({48000, 16, {}}));

        bool plucked = false;
        bool struck = false;
        bool processed = false;
        std::size_t allocations = 0;
        std::size_t deallocations = 0;
        {
            AllocationProbe probe;
            plucked = string.pluck();
            struck = modal.strike_noise(7);
            for (std::size_t i = 0; i < 16; ++i)
            {
                *buffer.view().sample(0, i) = additive.next(440) + fm.next(440) + subtractive.next(440, true)
                    + noise.next(true) + sample.next(true) + granular.next() + string.next() + modal.next();
            }
            const std::array signals{SignalView::scalar(660)};
            processed = oscillator.process({48000, 0, 16}, buffer.view(), signals);
            additive.reset();
            fm.reset();
            subtractive.reset();
            noise.reset();
            sample.reset();
            granular.reset();
            string.reset();
            modal.reset();
            oscillator.reset();
            allocations = probe.allocations;
            deallocations = probe.deallocations;
        }

        EXPECT_TRUE(plucked);
        EXPECT_TRUE(struck);
        EXPECT_TRUE(processed);
        EXPECT_EQ(allocations, 0u);
        EXPECT_EQ(deallocations, 0u);
    }

}
