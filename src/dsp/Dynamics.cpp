#include <hum/dsp/Effects.hpp>

#include <hum/dsp/Conversions.hpp>
#include <hum/dsp/Interpolation.hpp>

#include "EffectsMath.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <stdexcept>

namespace hum::dsp
{
    using namespace effects_detail;

    bool EnvelopeFollower::prepare(double sample_rate, double attack_seconds, double release_seconds) noexcept
    {
        if (!core::is_valid_sample_rate(sample_rate) || !in_range(attack_seconds, 0, 10)
            || !in_range(release_seconds, 0, 10))
            return false;

        // Store the new-sample weight to retain precision for long time constants.
        const auto weight = [sample_rate](double seconds)
        {
            const auto frames = seconds * sample_rate;
            return frames == 0 ? 1.0 : -std::expm1(-1.0 / frames);
        };
        attack_ = weight(attack_seconds);
        release_ = weight(release_seconds);
        reset();
        return true;
    }

    core::Sample EnvelopeFollower::process(core::Sample sample) noexcept
    {
        const double magnitude = std::abs(clean_sample(sample));
        level_ = std::lerp(level_, magnitude, magnitude > level_ ? attack_ : release_);
        if (level_ < std::numeric_limits<double>::min())
            level_ = 0;
        return clean_sample(level_);
    }

    bool Dynamics::prepare(core::ProcessingSpec spec) noexcept
    {
        if (!spec.valid() || !in_range(settings_.threshold_db, -120, 0)
            || !in_range(settings_.ratio, 1, 100))
            return false;
        switch (settings_.mode)
        {
        case DynamicsMode::compressor:
        case DynamicsMode::limiter:
        case DynamicsMode::gate:
            break;
        default:
            return false;
        }

        if (!follower_.prepare(spec.sample_rate, settings_.attack_seconds, settings_.release_seconds))
            return false;

        threshold_ = decibels_to_amplitude(settings_.threshold_db);
        spec_ = spec;
        return true;
    }

    bool Dynamics::process(core::ProcessingContext context, core::AudioView block,
                            std::span<const SignalView> signals) noexcept
    {
        if (!accepts(spec_, context, block, signals))
            return false;

        const auto channels = block.channels().count;
        const auto slope = 1 - 1 / settings_.ratio;
        for (std::size_t frame = 0; frame < context.frames; ++frame)
        {
            core::Sample peak = 0;
            for (std::size_t channel = 0; channel < channels; ++channel)
                peak = std::max(peak, std::abs(clean_sample(*block.sample(channel, frame))));

            const double level = follower_.process(peak);
            double gain = 1;
            switch (settings_.mode)
            {
            case DynamicsMode::compressor:
                if (level > threshold_)
                    gain = std::pow(threshold_ / level, slope);
                break;
            case DynamicsMode::limiter:
                if (const auto detected = std::max(level, static_cast<double>(peak)); detected > threshold_)
                    gain = threshold_ / detected;
                break;
            case DynamicsMode::gate:
                gain = level >= threshold_ ? 1 : 0;
                break;
            }
            for (std::size_t channel = 0; channel < channels; ++channel)
            {
                auto& sample = *block.sample(channel, frame);
                sample = clean_sample(gain * clean_sample(sample));
            }
        }
        return true;
    }

    Waveshaper::Waveshaper(std::span<const core::Sample> curve, double drive)
        : drive_(drive), custom_(true)
    {
        if (curve.size() > 65536)
            throw std::invalid_argument("waveshaper curve exceeds 65536 entries");
        curve_.assign(curve.begin(), curve.end());
    }

    bool Waveshaper::prepare(core::ProcessingSpec spec) noexcept
    {
        if (!spec.valid() || !in_range(drive_, 0, 100)
            || (custom_ && (curve_.size() < 2 || !std::ranges::all_of(curve_, [](core::Sample value)
                { return core::is_finite(value); }))))
            return false;
        spec_ = spec;
        return true;
    }

    bool Waveshaper::process(core::ProcessingContext context, core::AudioView block,
                              std::span<const SignalView> signals) noexcept
    {
        if (!accepts(spec_, context, block, signals))
            return false;

        for (std::size_t channel = 0; channel < block.channels().count; ++channel)
        {
            for (std::size_t frame = 0; frame < context.frames; ++frame)
            {
                auto& sample = *block.sample(channel, frame);
                const auto input = drive_ * clean_sample(sample);
                if (custom_)
                {
                    const auto position = (std::clamp(input, -1.0, 1.0) + 1) * 0.5
                        * static_cast<double>(curve_.size() - 1);
                    const auto lower = std::min(static_cast<std::size_t>(position), curve_.size() - 2);
                    sample = clean_sample(interpolate_linear(static_cast<double>(curve_[lower]),
                        static_cast<double>(curve_[lower + 1]), position - static_cast<double>(lower)));
                }
                else
                    sample = clean_sample(std::tanh(input));
            }
        }
        return true;
    }

    bool Bitcrusher::prepare(core::ProcessingSpec spec) noexcept
    {
        if (!spec.valid() || bits_ < 2 || bits_ > 24 || hold_frames_ == 0 || hold_frames_ > 65536
            || spec.channels.count > held_.max_size())
            return false;
        try
        {
            std::vector<core::Sample> held(spec.channels.count);
            held_.swap(held);
        }
        catch (const std::bad_alloc&)
        {
            return false;
        }
        steps_ = std::ldexp(1.0, static_cast<int>(bits_ - 1)) - 1;
        spec_ = spec;
        reset();
        return true;
    }

    bool Bitcrusher::process(core::ProcessingContext context, core::AudioView block,
                              std::span<const SignalView> signals) noexcept
    {
        if (!accepts(spec_, context, block, signals))
            return false;

        for (std::size_t frame = 0; frame < context.frames; ++frame)
        {
            for (std::size_t channel = 0; channel < block.channels().count; ++channel)
            {
                auto& sample = *block.sample(channel, frame);
                if (remaining_ == 0)
                {
                    const auto clipped = std::clamp(static_cast<double>(clean_sample(sample)), -1.0, 1.0);
                    held_[channel] = clean_sample(std::round(clipped * steps_) / steps_);
                }
                sample = held_[channel];
            }
            if (remaining_ == 0)
                remaining_ = hold_frames_;
            --remaining_;
        }
        return true;
    }
}
