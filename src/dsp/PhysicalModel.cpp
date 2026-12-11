#include <hum/dsp/PhysicalModel.hpp>

#include <hum/core/SampleRate.hpp>
#include <hum/dsp/Constants.hpp>

#include "ProcessingMath.hpp"

#include <algorithm>
#include <cmath>

namespace hum::dsp
{
    bool PluckedString::prepare(double sample_rate, double frequency, double feedback, std::uint64_t seed)
    {
        if (!core::is_valid_sample_rate(sample_rate) || !core::is_valid_sample_rate(frequency)
            || !(feedback >= 0.0 && feedback < 1.0))
            return false;
        const double period = sample_rate / frequency;
        if (!(period >= 4.0 && period <= static_cast<double>(max_delay_frames)))
            return false;

        // The two-point averaging filter contributes half a frame of phase delay.
        const auto whole = static_cast<std::size_t>(period - 0.5);
        const double fractional = period - 0.5 - static_cast<double>(whole);
        const double angle = two_pi<double> / period;
        const double numerator = std::sin(fractional * angle);
        const double fraction = numerator / (numerator + std::sin((1.0 - fractional) * angle));

        delay_.assign(whole + 2, 0.0);
        fraction_ = fraction;
        feedback_ = feedback;
        excitation_frames_ = static_cast<std::size_t>(std::ceil(period));
        seed_ = seed;
        reset();
        return true;
    }

    void PluckedString::reset() noexcept
    {
        cursor_ = history_ = remaining_ = 0;
        random_.reseed(seed_);
    }

    bool PluckedString::pluck(double strength) noexcept
    {
        if (delay_.empty() || !(strength >= 0.0 && strength <= 1.0))
            return false;
        cursor_ = history_ = 0;
        remaining_ = excitation_frames_;
        strength_ = strength;
        return true;
    }

    core::Sample PluckedString::next() noexcept
    {
        if (delay_.empty())
            return 0.0f;
        const auto size = delay_.size();
        const auto whole = size - 2;
        const double near = history_ >= whole ? delay_[(cursor_ + 2) % size] : 0.0;
        const double middle = history_ > whole ? delay_[(cursor_ + 1) % size] : 0.0;
        const double far = history_ == size ? delay_[cursor_] : 0.0;

        double value = feedback_ * 0.5 * (std::lerp(near, far, fraction_) + middle);
        if (remaining_ > 0)
        {
            value = strength_ * random_.next_signed_float();
            --remaining_;
        }
        // Keep subnormal tails out of the feedback line.
        const auto sample = detail::clean_sample(value);
        delay_[cursor_] = sample;
        cursor_ = (cursor_ + 1) % size;
        if (history_ < size)
            ++history_;
        return sample;
    }

    bool ModalVoice::prepare(double sample_rate, std::span<const ResonantMode> modes,
                             std::uint64_t seed) noexcept
    {
        if (!core::is_valid_sample_rate(sample_rate) || modes.empty() || modes.size() > max_modes)
            return false;

        std::array<Mode, max_modes> prepared{};
        for (std::size_t i = 0; i < modes.size(); ++i)
        {
            const auto& mode = modes[i];
            if (!(mode.frequency > 0.0 && mode.frequency < sample_rate * 0.5)
                || !core::is_valid_sample_rate(mode.decay) || !std::isfinite(mode.gain))
                return false;
            const double radius = std::min(std::exp(std::log(0.001) / (mode.decay * sample_rate)),
                                           1.0 - 1e-12);
            const double angle = two_pi<double> * (mode.frequency / sample_rate);
            prepared[i] = Mode{std::polar(radius, angle), {}, mode.gain};
        }
        modes_ = prepared;
        count_ = modes.size();
        seed_ = seed;
        reset();
        return true;
    }

    void ModalVoice::reset() noexcept
    {
        for (auto& mode : std::span(modes_).first(count_))
            mode.state = {};
        remaining_ = 0;
        random_.reseed(seed_);
    }

    bool ModalVoice::strike(double strength) noexcept
    {
        if (!strike_noise(1, strength))
            return false;
        noise_ = false;
        return true;
    }

    bool ModalVoice::strike_noise(std::size_t frames, double strength) noexcept
    {
        if (count_ == 0 || frames == 0 || frames > max_impact_frames || !(strength >= 0.0 && strength <= 1.0))
            return false;
        remaining_ = duration_ = frames;
        strength_ = strength;
        noise_ = true;
        return true;
    }

    core::Sample ModalVoice::next() noexcept
    {
        double excitation = 0.0;
        if (remaining_ > 0)
        {
            excitation = strength_;
            if (noise_)
                excitation *= random_.next_signed_float() * (static_cast<double>(remaining_) / static_cast<double>(duration_));
            --remaining_;
        }

        double value = 0.0;
        for (auto& mode : std::span(modes_).first(count_))
        {
            mode.state = mode.pole * mode.state + excitation;
            constexpr double floor = 1e-100;
            if (std::abs(mode.state.real()) < floor && std::abs(mode.state.imag()) < floor)
                mode.state = {};
            value += mode.gain * mode.state.real();
        }
        return detail::clean_sample(value);
    }
}
