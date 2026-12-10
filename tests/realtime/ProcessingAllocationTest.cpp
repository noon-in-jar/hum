#include "AllocationProbe.hpp"

#include <hum/core/AudioBuffer.hpp>
#include <hum/dsp/Gain.hpp>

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
}
