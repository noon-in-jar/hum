#include <hum/dsp/Effects.hpp>

#include <hum/dsp/Constants.hpp>
#include <hum/dsp/Interpolation.hpp>

#include "EffectsMath.hpp"

#include <algorithm>
#include <cmath>
#include <new>
#include <utility>

namespace hum::dsp
{
    using namespace effects_detail;

    bool DelayLine::prepare(std::size_t max_frames)
    {
        if (max_frames == 0 || max_frames > max_delay_frames)
            return false;
        try
        {
            std::vector<core::Sample> history(max_frames);
            history_.swap(history);
        }
        catch (const std::bad_alloc&)
        {
            return false;
        }
        cursor_ = 0;
        return true;
    }

    void DelayLine::reset() noexcept
    {
        std::ranges::fill(history_, 0.0f);
        cursor_ = 0;
    }

    core::Sample DelayLine::read(double frames) const noexcept
    {
        const auto size = history_.size();
        if (!in_range(frames, 1, static_cast<double>(size)))
            return 0;

        const auto whole = static_cast<std::size_t>(frames);
        const auto index = cursor_ >= whole ? cursor_ - whole : size - (whole - cursor_);
        const auto older = index == 0 ? size - 1 : index - 1;
        return clean_sample(interpolate_linear(static_cast<double>(history_[index]),
            static_cast<double>(history_[older]), frames - static_cast<double>(whole)));
    }

    void DelayLine::push(core::Sample sample) noexcept
    {
        if (history_.empty())
            return;
        history_[cursor_] = clean_sample(sample);
        if (++cursor_ == history_.size())
            cursor_ = 0;
    }

    DelaySettings DelaySettings::chorus() noexcept
    {
        return {0.016, 0.004, 0.6, 0, 0.5, false};
    }

    DelaySettings DelaySettings::flanger() noexcept
    {
        return {0.003, 0.002, 0.3, 0.55, 0.5, false};
    }

    bool Delay::prepare(core::ProcessingSpec spec)
    {
        const auto minimum = (settings_.seconds - settings_.depth_seconds) * spec.sample_rate;
        const auto maximum = (settings_.seconds + settings_.depth_seconds) * spec.sample_rate;
        if (!mono_or_stereo(spec) || (settings_.ping_pong && spec.channels.count != 2)
            || !in_range(settings_.depth_seconds, 0, 2)
            || !in_range(minimum, 1, maximum)
            || !in_range(maximum, 1, DelayLine::max_delay_frames)
            || !in_range(settings_.rate_hz, 0, std::min(20.0, spec.sample_rate * 0.5))
            || !in_range(settings_.feedback, -0.99, 0.99) || !in_range(settings_.wet, 0, 1))
            return false;

        std::array<DelayLine, 2> lines;
        for (std::size_t channel = 0; channel < spec.channels.count; ++channel)
            if (!lines[channel].prepare(static_cast<std::size_t>(std::ceil(maximum))))
                return false;

        lines_ = std::move(lines);
        spec_ = spec;
        phase_ = 0;
        return true;
    }

    void Delay::reset() noexcept
    {
        for (auto& line : lines_)
            line.reset();
        phase_ = 0;
    }

    bool Delay::process(core::ProcessingContext context, core::AudioView block,
                        std::span<const SignalView> signals) noexcept
    {
        if (!accepts(spec_, context, block, signals))
            return false;

        const auto channels = block.channels().count;
        const auto phase_step = settings_.rate_hz / context.sample_rate;
        for (std::size_t frame = 0; frame < context.frames; ++frame)
        {
            std::array<core::Sample, 2> delayed{};
            const auto sweep = std::sin(two_pi<double> * phase_);
            for (std::size_t channel = 0; channel < channels; ++channel)
            {
                const auto modulation = channel == 0 ? sweep : -sweep;
                const auto frames = (settings_.seconds + settings_.depth_seconds * modulation)
                    * context.sample_rate;
                delayed[channel] = lines_[channel].read(frames);
            }
            for (std::size_t channel = 0; channel < channels; ++channel)
            {
                auto& sample = *block.sample(channel, frame);
                const double dry = clean_sample(sample);
                const auto feedback_channel = settings_.ping_pong ? 1 - channel : channel;
                lines_[channel].push(clean_sample(dry + settings_.feedback * delayed[feedback_channel]));
                sample = clean_sample(std::lerp(dry, static_cast<double>(delayed[channel]), settings_.wet));
            }
            phase_ = wrap_phase(phase_ + phase_step);
        }
        return true;
    }

    bool Phaser::prepare(core::ProcessingSpec spec) noexcept
    {
        if (!mono_or_stereo(spec)
            || !in_range(settings_.low_hz, detail::min_cutoff_ratio * spec.sample_rate, settings_.high_hz)
            || !in_range(settings_.high_hz, settings_.low_hz, detail::max_cutoff_ratio * spec.sample_rate)
            || settings_.low_hz <= 0
            || !in_range(settings_.rate_hz, 0, std::min(20.0, spec.sample_rate * 0.5))
            || !in_range(settings_.wet, 0, 1))
            return false;
        spec_ = spec;
        reset();
        return true;
    }

    void Phaser::reset() noexcept
    {
        state_ = {};
        phase_ = 0;
    }

    bool Phaser::process(core::ProcessingContext context, core::AudioView block,
                         std::span<const SignalView> signals) noexcept
    {
        if (!accepts(spec_, context, block, signals))
            return false;

        const auto phase_step = settings_.rate_hz / context.sample_rate;
        for (std::size_t frame = 0; frame < context.frames; ++frame)
        {
            const auto sweep = std::sin(two_pi<double> * phase_);
            for (std::size_t channel = 0; channel < block.channels().count; ++channel)
            {
                const auto position = 0.5 + (channel == 0 ? 0.5 : -0.5) * sweep;
                const auto cutoff = std::lerp(settings_.low_hz, settings_.high_hz, position);
                const auto tangent = std::tan(pi<double> * detail::cutoff_ratio(cutoff, context.sample_rate));
                const auto coefficient = (tangent - 1) / (tangent + 1);
                const auto coupling = std::sqrt(1 - coefficient * coefficient);
                auto& sample = *block.sample(channel, frame);
                const double dry = clean_sample(sample);
                double value = dry;
                for (auto& memory : state_[channel])
                {
                    const auto previous = memory;
                    memory = clean_sample(coupling * value - coefficient * previous);
                    value = coefficient * value + coupling * previous;
                }
                sample = clean_sample(std::lerp(dry, value, settings_.wet));
            }
            phase_ = wrap_phase(phase_ + phase_step);
        }
        return true;
    }

    bool Reverb::prepare(core::ProcessingSpec spec)
    {
        if (!mono_or_stereo(spec) || !in_range(spec.sample_rate, 1000, 384000)
            || !in_range(settings_.decay_seconds, 0.1, 20)
            || !in_range(settings_.damping, 0, 0.99) || !in_range(settings_.wet, 0, 1))
            return false;

        constexpr double delays[2][4] = {{0.0297, 0.0371, 0.0411, 0.0437},
                                         {0.0313, 0.0397, 0.0419, 0.0479}};
        decltype(combs_) combs;
        for (std::size_t channel = 0; channel < spec.channels.count; ++channel)
        {
            for (std::size_t index = 0; index < combs[channel].size(); ++index)
            {
                auto& comb = combs[channel][index];
                const auto frames = std::round(delays[channel][index] * spec.sample_rate);
                if (!comb.line.prepare(static_cast<std::size_t>(frames)))
                    return false;
                // Include the one-pole filter's DC group delay in the nominal loop time.
                const auto loop_frames = frames + settings_.damping / (1 - settings_.damping);
                comb.feedback = std::pow(0.001, loop_frames / spec.sample_rate / settings_.decay_seconds);
            }
        }
        combs_ = std::move(combs);
        spec_ = spec;
        return true;
    }

    void Reverb::reset() noexcept
    {
        for (auto& bank : combs_)
            for (auto& comb : bank)
            {
                comb.line.reset();
                comb.lowpass = 0;
            }
    }

    bool Reverb::process(core::ProcessingContext context, core::AudioView block,
                         std::span<const SignalView> signals) noexcept
    {
        if (!accepts(spec_, context, block, signals))
            return false;

        for (std::size_t frame = 0; frame < context.frames; ++frame)
        {
            std::array<double, 2> dry{};
            const auto channels = block.channels().count;
            for (std::size_t channel = 0; channel < channels; ++channel)
                dry[channel] = clean_sample(*block.sample(channel, frame));
            for (std::size_t channel = 0; channel < channels; ++channel)
            {
                const auto input = channels == 1 ? dry[channel] : std::lerp(dry[channel], dry[1 - channel], 0.25);
                double sum = 0;
                for (auto& comb : combs_[channel])
                {
                    const auto delayed = comb.line.read(static_cast<double>(comb.line.capacity()));
                    comb.lowpass = clean_sample(std::lerp(static_cast<double>(delayed),
                                                          static_cast<double>(comb.lowpass), settings_.damping));
                    comb.line.push(clean_sample(input + comb.feedback * comb.lowpass));
                    sum += delayed;
                }
                *block.sample(channel, frame) = clean_sample(std::lerp(dry[channel], sum * 0.25, settings_.wet));
            }
        }
        return true;
    }
}
