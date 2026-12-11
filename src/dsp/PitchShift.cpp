#include <hum/dsp/Effects.hpp>

#include <hum/dsp/Constants.hpp>

#include "EffectsMath.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace hum::dsp
{
    using namespace effects_detail;

    std::size_t PitchShift::latency() const noexcept
    {
        return spec_ && ratio_ != 1 ? 1 + window_frames_ / 2 : 0;
    }

    bool PitchShift::prepare(core::ProcessingSpec spec)
    {
        if (!mono_or_stereo(spec) || !in_range(ratio_, 0.5, 2)
            || window_frames_ < 32 || window_frames_ > 8192)
            return false;

        std::array<DelayLine, 2> lines;
        if (ratio_ != 1)
            for (std::size_t channel = 0; channel < spec.channels.count; ++channel)
                if (!lines[channel].prepare(window_frames_ + 1))
                    return false;

        lines_ = std::move(lines);
        spec_ = spec;
        phase_ = 0;
        return true;
    }

    void PitchShift::reset() noexcept
    {
        for (auto& line : lines_)
            line.reset();
        phase_ = 0;
    }

    bool PitchShift::process(core::ProcessingContext context, core::AudioView block,
                             std::span<const SignalView> signals) noexcept
    {
        if (!accepts(spec_, context, block, signals))
            return false;

        const auto channels = block.channels().count;
        if (ratio_ == 1)
        {
            for (std::size_t channel = 0; channel < channels; ++channel)
                for (std::size_t frame = 0; frame < context.frames; ++frame)
                {
                    auto& sample = *block.sample(channel, frame);
                    sample = clean_sample(sample);
                }
            return true;
        }

        const auto window = static_cast<double>(window_frames_);
        const auto phase_step = (1 - ratio_) / window;
        for (std::size_t frame = 0; frame < context.frames; ++frame)
        {
            const auto first_delay = 1 + window * phase_;
            const auto second_delay = 1 + window * wrap_phase(phase_ + 0.5);
            // The resetting head has zero gain at either end of its sweep.
            const auto first_gain = 0.5 - 0.5 * std::cos(two_pi<double> * phase_);
            for (std::size_t channel = 0; channel < channels; ++channel)
            {
                auto& sample = *block.sample(channel, frame);
                auto& line = lines_[channel];
                const double first = line.read(first_delay);
                const double second = line.read(second_delay);
                line.push(sample);
                sample = clean_sample(std::lerp(second, first, first_gain));
            }
            phase_ = wrap_phase(phase_ + phase_step);
        }
        return true;
    }

    StereoMatrix StereoMatrix::pan(double position) noexcept
    {
        const auto angle = (std::clamp(position, -1.0, 1.0) + 1) * pi<double> / 4;
        const auto left = position >= 1 ? 0 : 0.5 * std::cos(angle);
        const auto right = 0.5 * std::sin(angle);
        return {left, left, right, right};
    }

    StereoMatrix StereoMatrix::balance(double position) noexcept
    {
        position = std::clamp(position, -1.0, 1.0);
        return {1 - std::max(position, 0.0), 0, 0, 1 + std::min(position, 0.0)};
    }

    bool StereoMix::prepare(core::ProcessingSpec spec) noexcept
    {
        if (!spec.valid() || spec.channels.layout != core::ChannelLayout::stereo
            || !in_range(matrix_.left_from_left, -4, 4) || !in_range(matrix_.left_from_right, -4, 4)
            || !in_range(matrix_.right_from_left, -4, 4) || !in_range(matrix_.right_from_right, -4, 4))
            return false;
        spec_ = spec;
        return true;
    }

    bool StereoMix::process(core::ProcessingContext context, core::AudioView block,
                             std::span<const SignalView> signals) noexcept
    {
        if (!accepts(spec_, context, block, signals))
            return false;

        for (std::size_t frame = 0; frame < context.frames; ++frame)
        {
            auto& left = *block.sample(0, frame);
            auto& right = *block.sample(1, frame);
            const double input_left = clean_sample(left);
            const double input_right = clean_sample(right);
            left = clean_sample(matrix_.left_from_left * input_left + matrix_.left_from_right * input_right);
            right = clean_sample(matrix_.right_from_left * input_left + matrix_.right_from_right * input_right);
        }
        return true;
    }
}
