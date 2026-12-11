#include <hum/dsp/SamplePlayback.hpp>

#include <hum/dsp/Constants.hpp>

#include "ProcessingMath.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace hum::dsp
{
    SampleClip::SampleClip(double sample_rate, std::span<const core::Sample> samples)
        : sample_rate_(sample_rate), samples_(samples.begin(), samples.end()) {}

    std::shared_ptr<const SampleClip> SampleClip::create(
        double sample_rate, std::span<const core::Sample> samples)
    {
        if (!core::is_valid_sample_rate(sample_rate) || samples.empty()
            || !std::ranges::all_of(samples, [](auto s) { return std::isfinite(s); }))
            return {};
        return std::shared_ptr<const SampleClip>(new SampleClip(sample_rate, samples));
    }

    double SampleClip::read(double position, std::size_t end, std::size_t successor) const noexcept
    {
        if (position >= static_cast<double>(end))
            return 0.0;
        const auto index = static_cast<std::size_t>(position);
        const auto next = index + 1 == end ? successor : index + 1;
        return std::lerp(static_cast<double>(samples_[index]), static_cast<double>(samples_[next]),
                         position - static_cast<double>(index));
    }

    bool SampleVoice::prepare(double output_rate, std::shared_ptr<const SampleClip> clip,
                              double pitch, std::optional<SampleLoop> loop, EnvelopeSettings envelope)
    {
        Envelope amplitude(envelope);
        if (!clip || !amplitude.prepare({output_rate, 1, {}})
            || !core::is_valid_sample_rate(pitch)
            || (loop && (loop->start >= loop->end || loop->end > clip->frames())))
            return false;
        const double step = clip->sample_rate() / output_rate * pitch;
        if (!core::is_valid_sample_rate(step))
            return false;
        clip_ = std::move(clip);
        envelope_ = amplitude;
        loop_ = loop;
        step_ = step;
        reset();
        return true;
    }

    void SampleVoice::reset() noexcept
    {
        position_ = 0.0;
        gate_ = playing_ = false;
        envelope_.reset();
    }

    core::Sample SampleVoice::next(bool gate) noexcept
    {
        if (!clip_)
            return 0.0f;

        if (gate && !gate_)
        {
            position_ = 0.0;
            playing_ = true;
        }
        gate_ = gate;
        const auto gain = envelope_.next(gate);
        if (!playing_)
            return 0.0f;

        const bool looping = gate && loop_.has_value();
        const auto end = looping ? loop_->end : clip_->frames();
        const auto successor = looping ? loop_->start : end - 1;
        const double value = clip_->read(position_, end, successor);
        const auto boundary = static_cast<double>(end);
        if (looping && step_ >= boundary - position_)
        {
            const auto length = static_cast<double>(end - loop_->start);
            const double overshoot = std::fmod(step_, length) - std::fmod(boundary - position_, length);
            const double remainder = std::fmod(overshoot, length);
            const double wrapped = remainder < 0.0 ? remainder + length : remainder;
            position_ = static_cast<double>(loop_->start) + wrapped;
            if (position_ >= boundary)
                position_ = static_cast<double>(loop_->start);
        }
        else
        {
            position_ += step_;
            if (position_ >= boundary)
            {
                if (looping)
                    position_ = static_cast<double>(loop_->start);
                else
                    playing_ = false;
            }
        }
        return detail::clean_sample(value * gain);
    }

    bool GranularVoice::prepare(double output_rate, std::shared_ptr<const SampleClip> clip,
                                GrainSettings settings)
    {
        if (!clip || !core::is_valid_sample_rate(output_rate)
            || settings.capacity == 0 || settings.capacity > max_grains || settings.duration < 3
            || !(settings.density >= 0.0 && settings.density <= output_rate)
            || !(settings.position >= 0.0 && settings.position <= static_cast<double>(clip->frames() - 1))
            || !(settings.position_jitter >= 0.0 && settings.position_jitter <= static_cast<double>(clip->frames()))
            || !core::is_valid_sample_rate(settings.pitch)
            || !(settings.pitch_jitter >= 0.0 && settings.pitch_jitter < 1.0))
            return false;
        const double step = clip->sample_rate() / output_rate * settings.pitch;
        const double density_step = settings.density / output_rate;
        if (!core::is_valid_sample_rate(step * (1.0 + settings.pitch_jitter))
            || !core::is_valid_sample_rate(step * (1.0 - settings.pitch_jitter))
            || (settings.density > 0.0 && density_step == 0.0))
            return false;
        clip_ = std::move(clip);
        settings_ = settings;
        interval_step_ = density_step;
        pitch_step_ = step;
        reset();
        return true;
    }

    void GranularVoice::reset() noexcept
    {
        grains_.fill(Grain{});
        active_ = 0;
        start_phase_ = 1.0;
        phase_error_ = 0.0;
        random_.reseed(settings_.seed);
    }

    void GranularVoice::launch() noexcept
    {
        const double position = std::clamp(settings_.position + settings_.position_jitter * random_.next_signed_float(),
                                          0.0, static_cast<double>(clip_->frames() - 1));
        const double pitch = pitch_step_ * (1.0 + settings_.pitch_jitter * random_.next_signed_float());
        if (active_ == settings_.capacity)
            return;
        auto pool = std::span(grains_).first(settings_.capacity);
        auto slot = std::ranges::find(pool, false, &Grain::active);
        *slot = Grain{position, pitch, 0, true};
        ++active_;
    }

    core::Sample GranularVoice::next(bool start_grains) noexcept
    {
        if (!clip_)
            return 0.0f;
        if (interval_step_ > 0.0 && start_phase_ >= 1.0)
        {
            start_phase_ -= 1.0;
            if (start_grains)
                launch();
        }
        // Compensate repeated fractional additions at integer scheduling boundaries.
        const double advance = interval_step_ - phase_error_;
        const double next_phase = start_phase_ + advance;
        phase_error_ = (next_phase - start_phase_) - advance;
        start_phase_ = next_phase;

        double value = 0.0;
        const auto end = clip_->frames();
        for (auto& grain : std::span(grains_).first(settings_.capacity))
        {
            if (!grain.active)
                continue;
            if (grain.age > 0 && grain.age < settings_.duration - 1)
            {
                const double progress = static_cast<double>(grain.age) / static_cast<double>(settings_.duration - 1);
                const double window = 0.5 - 0.5 * std::cos(two_pi<double> * progress);
                value += window * clip_->read(grain.position, end, end - 1);
            }
            grain.position += grain.step;
            if (++grain.age == settings_.duration)
            {
                grain.active = false;
                --active_;
            }
        }
        return detail::clean_sample(value);
    }
}
