#include <hum/dsp/Generator.hpp>

#include <hum/dsp/Constants.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace hum::dsp
{
    namespace
    {
        // Paul Kellet's refined pink-noise filter, normalized by a peak-gain bound.
        constexpr std::array pink_poles{0.99886, 0.99332, 0.96900, 0.86650, 0.55000, -0.7616};
        constexpr std::array pink_gains{0.0555179, 0.0750759, 0.1538520, 0.3104856, 0.5329522, -0.0168980};
        constexpr double direct_gain = 0.5362;
        constexpr double delayed_gain = 0.115926;
        constexpr double pink_peak_gain = []
        {
            double total = direct_gain + delayed_gain;
            for (std::size_t i = 0; i < pink_poles.size(); ++i)
            {
                const double pole = pink_poles[i] < 0 ? -pink_poles[i] : pink_poles[i];
                const double gain = pink_gains[i] < 0 ? -pink_gains[i] : pink_gains[i];
                total += gain / (1.0 - pole);
            }
            return total;
        }();

        // A leaky integrator with a corner near 1/4096 of the sample rate.
        const double brown_gain = -std::expm1(-two_pi<double> / 4096.0);
    }

    Generator::Generator(GeneratorShape shape, std::uint64_t seed, core::Sample amplitude) noexcept
        : shape_(shape), seed_(seed), amplitude_(amplitude), random_(seed) {}

    bool Generator::prepare(core::ProcessingSpec spec) noexcept
    {
        if (!spec.valid() || !core::is_finite(amplitude_)
            || shape_ < GeneratorShape::white_noise || shape_ > GeneratorShape::constant)
            return false;

        spec_ = spec;
        reset();
        return true;
    }

    void Generator::reset() noexcept
    {
        random_.reseed(seed_);
        pink_state_.fill(0.0);
        previous_white_ = 0.0;
        brown_state_ = 0.0;
        impulse_pending_ = true;
    }

    std::span<const ParameterInfo> Generator::parameters() const noexcept
    {
        return {};
    }

    double Generator::next_sample() noexcept
    {
        switch (shape_)
        {
        case GeneratorShape::white_noise:
            return random_.next_signed_float();
        case GeneratorShape::pink_noise:
        {
            const double white = random_.next_signed_float();
            double pink = direct_gain * white + delayed_gain * previous_white_;
            for (std::size_t i = 0; i < pink_poles.size(); ++i)
            {
                pink_state_[i] = pink_poles[i] * pink_state_[i] + pink_gains[i] * white;
                pink += pink_state_[i];
            }
            previous_white_ = white;
            return pink / pink_peak_gain;
        }
        case GeneratorShape::brown_noise:
            brown_state_ = std::lerp(brown_state_, static_cast<double>(random_.next_signed_float()), brown_gain);
            return brown_state_;
        case GeneratorShape::impulse:
            return std::exchange(impulse_pending_, false) ? 1.0 : 0.0;
        case GeneratorShape::constant:
            return 1.0;
        }
        return 0.0;
    }

    bool Generator::process(core::ProcessingContext context, core::AudioView block,
                            std::span<const SignalView> signals) noexcept
    {
        if (!spec_ || !spec_->accepts(context, block) || !signals.empty())
            return false;

        for (std::size_t frame = 0; frame < context.frames; ++frame)
        {
            const auto sample = static_cast<core::Sample>(amplitude_ * std::clamp(next_sample(), -1.0, 1.0));
            for (std::size_t channel = 0; channel < block.channels().count; ++channel)
                *block.sample(channel, frame) = sample;
        }
        return true;
    }
}
