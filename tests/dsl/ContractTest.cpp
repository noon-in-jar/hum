#include <hum/core/Time.hpp>
#include <hum/dsp/Conversions.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <tuple>
#include <vector>

namespace
{
    // Reference cases operate on typed values and prepared graphs.
    enum class Payload { number, frequency, time, level };
    enum class Rate { plain, control, audio };

    struct Type
    {
        Payload payload;
        Rate rate = Rate::plain;

        bool operator==(const Type&) const = default;
    };

    std::optional<int> promotion_cost(Type from, Type to)
    {
        if (from.payload != to.payload || from.rate > to.rate)
            return std::nullopt;
        return static_cast<int>(to.rate) - static_cast<int>(from.rate);
    }

    struct Quantity
    {
        Type type;
        double value;
    };

    std::optional<Quantity> add(Quantity left, Quantity right)
    {
        if (left.type.payload != right.type.payload)
            return std::nullopt;
        return Quantity{{left.type.payload, std::max(left.type.rate, right.type.rate)},
                        left.value + right.value};
    }

    TEST(DslTypes, NormalizesAndAddsCompatibleUnits)
    {
        const Quantity pitch{{Payload::frequency}, 1.0 * 1000.0};
        const Quantity frequency_offset{{Payload::frequency}, 250.0};
        const auto frequency = add(pitch, frequency_offset);
        ASSERT_TRUE(frequency);
        EXPECT_EQ(frequency->type.payload, Payload::frequency);
        EXPECT_DOUBLE_EQ(frequency->value, 1250.0);

        const Quantity time{{Payload::time}, hum::core::milliseconds_to_seconds(250.0)};
        const auto duration = add(time, {{Payload::time}, 0.75});
        ASSERT_TRUE(duration);
        EXPECT_DOUBLE_EQ(duration->value, 1.0);

        const auto level = add({{Payload::level}, -6.0}, {{Payload::level}, 3.0});
        ASSERT_TRUE(level);
        EXPECT_DOUBLE_EQ(level->value, -3.0);
        EXPECT_NEAR(hum::dsp::decibels_to_amplitude(-6.0), 0.5011872336, 1e-10);
        EXPECT_FALSE(add({{Payload::frequency}, 440.0}, time));
        EXPECT_FALSE(promotion_cost({Payload::number}, {Payload::frequency}));
    }

    TEST(DslTypes, ChecksRateMismatchAndOverloadViability)
    {
        const Type plain{Payload::frequency};
        const Type control{Payload::frequency, Rate::control};
        const Type audio{Payload::frequency, Rate::audio};
        EXPECT_FALSE(promotion_cost(audio, control));
        EXPECT_FALSE(promotion_cost(control, plain));
        EXPECT_EQ(promotion_cost(control, audio), 1);
        EXPECT_EQ(promotion_cost(control, control), 0);
        EXPECT_EQ(promotion_cost(plain, audio), 2);
    }

    bool better_match(std::span<const int> candidate, std::span<const int> other)
    {
        bool better = false;
        for (std::size_t argument = 0; argument < candidate.size(); ++argument)
        {
            if (candidate[argument] > other[argument])
                return false;
            better |= candidate[argument] < other[argument];
        }
        return better;
    }

    TEST(DslTypes, PrefersDominantOverloadAndRejectsTies)
    {
        constexpr std::array exact_then_audio{0, 2};
        constexpr std::array promote_both{1, 1};
        constexpr std::array exact_then_control{0, 1};
        EXPECT_TRUE(better_match(exact_then_control, exact_then_audio));
        EXPECT_TRUE(better_match(exact_then_control, promote_both));
        EXPECT_FALSE(better_match(exact_then_audio, promote_both));
        EXPECT_FALSE(better_match(promote_both, exact_then_audio));
        EXPECT_FALSE(better_match(promote_both, promote_both));
    }

    TEST(DslTypes, HoldsControlAcrossBlockBoundaries)
    {
        constexpr std::array control{2, 4};
        constexpr std::size_t tick = 3;
        const auto render = [&](std::size_t frame, std::span<int> audio)
        {
            for (int& sample : audio)
                sample *= control[frame++ / tick];
        };
        std::array audio{1, 2, 3, 4, 5, 6};
        auto samples = std::span{audio};
        render(0, samples.first<2>());
        render(2, samples.subspan<2>());
        EXPECT_EQ(audio, (std::array{2, 4, 6, 16, 20, 24}));
    }

    struct Edge
    {
        std::size_t producer;
        std::size_t consumer;
        bool delayed;
    };

    bool schedulable(std::size_t node_count, std::span<const Edge> edges)
    {
        std::vector<std::size_t> dependencies(node_count);
        for (const auto& edge : edges)
            if (!edge.delayed)
                ++dependencies[edge.consumer];

        std::vector<std::size_t> ready;
        for (std::size_t node = 0; node < node_count; ++node)
            if (dependencies[node] == 0)
                ready.push_back(node);

        for (std::size_t index = 0; index < ready.size(); ++index)
            for (const auto& edge : edges)
                if (!edge.delayed && edge.producer == ready[index] && --dependencies[edge.consumer] == 0)
                    ready.push_back(edge.consumer);
        return ready.size() == node_count;
    }

    TEST(DslExecution, RejectsInstantaneousCycles)
    {
        EXPECT_FALSE(schedulable(2, std::array{Edge{0, 1, false}, Edge{1, 0, false}}));
        EXPECT_FALSE(schedulable(1, std::array{Edge{0, 0, false}}));
        EXPECT_TRUE(schedulable(2, std::array{Edge{0, 1, false}, Edge{1, 0, true}}));
        EXPECT_FALSE(schedulable(3, std::array{Edge{0, 1, true}, Edge{1, 2, false}, Edge{2, 1, false}}));
    }

    struct Counter
    {
        std::array<int, 2> history{};
        std::size_t next{};

        void render(std::span<int> output) noexcept
        {
            for (int& sample : output)
            {
                sample = history[next] + 1;
                history[next] = sample;
                next = (next + 1) % history.size();
            }
        }
    };

    TEST(DslExecution, FeedbackSurvivesBlockBoundariesWithIndependentState)
    {
        Counter first;
        Counter second;
        std::array<int, 6> output{};
        std::array<int, 2> independent{};
        auto samples = std::span{output};
        first.render(samples.first<3>());
        second.render(independent);
        first.render(samples.subspan<3>());
        EXPECT_EQ(output, (std::array{1, 1, 2, 2, 3, 3}));
        EXPECT_EQ(independent, (std::array{1, 1}));

        first = {};
        first.render(independent);
        EXPECT_EQ(independent, (std::array{1, 1}));
    }

    enum class EventKind { note_off, automation, note_on };

    struct Event
    {
        hum::core::SampleCount frame;
        EventKind kind;
        int source_order;

        auto order() const { return std::tie(frame, kind, source_order); }
    };

    TEST(DslExecution, QuantizesAndOrdersEventsBeforeProcessingTheFrame)
    {
        using hum::core::milliseconds_to_samples;
        const auto start = milliseconds_to_samples(0.0, 1000.0);
        const auto duration = milliseconds_to_samples(2.0, 1000.0);
        const auto chord_frame = milliseconds_to_samples(1.5, 1000.0);
        ASSERT_TRUE(start && duration && chord_frame);
        ASSERT_EQ(*start + *duration, 2u);
        ASSERT_EQ(*chord_frame, 2u);

        std::array events{Event{*chord_frame, EventKind::note_on, 3},
                          Event{*start + *duration, EventKind::note_off, 0},
                          Event{2, EventKind::automation, 1},
                          Event{*chord_frame, EventKind::note_on, 2},
                          Event{*start, EventKind::note_on, 0}};
        std::sort(events.begin(), events.end(), [](const Event& left, const Event& right)
        {
            return left.order() < right.order();
        });
        const auto second_block = std::find_if(events.begin(), events.end(), [](const Event& event)
        {
            return event.frame >= 2;
        });
        ASSERT_EQ(second_block, events.begin() + 1);
        EXPECT_EQ(events[1].kind, EventKind::note_off);
        EXPECT_EQ(events[2].kind, EventKind::automation);
        EXPECT_EQ(events[3].kind, EventKind::note_on);
        EXPECT_EQ(events[4].kind, EventKind::note_on);
        EXPECT_EQ(events[3].source_order, 2);
        EXPECT_EQ(events[4].source_order, 3);
    }

    std::optional<std::size_t> bounded_repeat(std::size_t count, std::size_t body_events,
                                              std::size_t limit)
    {
        if (count != 0 && body_events > limit / count)
            return std::nullopt;
        return count * body_events;
    }

    TEST(DslExecution, ChecksRepeatExpansionBeforeAllocating)
    {
        EXPECT_EQ(bounded_repeat(0, 3, 2), 0u);
        EXPECT_EQ(bounded_repeat(2, 3, 6), 6u);
        EXPECT_FALSE(bounded_repeat(2, 3, 5));
        constexpr auto max_count = std::numeric_limits<std::size_t>::max();
        EXPECT_FALSE(bounded_repeat(max_count, 2, max_count));

        constexpr int start = 1;
        constexpr int duration = 2;
        constexpr int extent = start + duration;
        std::array<int, 2> starts{};
        std::array<int, 2> ends{};
        for (std::size_t iteration = 0; iteration < starts.size(); ++iteration)
        {
            starts[iteration] = start + static_cast<int>(iteration) * extent;
            ends[iteration] = starts[iteration] + duration;
        }
        EXPECT_EQ(starts, (std::array{1, 4}));
        EXPECT_EQ(ends, (std::array{3, 6}));
    }
}
