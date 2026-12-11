#include <hum/dsp/Envelope.hpp>

#include <cmath>
#include <limits>

namespace hum::dsp
{
    namespace
    {
        constexpr ParameterInfo gate_info[] = {
            {"gate", "linear", 0.0f, std::numeric_limits<core::Sample>::max(), 0.0f}
        };
    }

    Envelope::Envelope(EnvelopeSettings settings) noexcept : settings_(settings) {}

    bool Envelope::prepare(core::ProcessingSpec spec) noexcept
    {
        if (!spec.valid() || settings_.mode < EnvelopeMode::ad || settings_.mode > EnvelopeMode::adsr
            || settings_.shape < EnvelopeShape::linear || settings_.shape > EnvelopeShape::exponential
            || !(settings_.sustain >= 0.0f && settings_.sustain <= 1.0f))
            return false;

        spec_ = spec;
        reset();
        return true;
    }

    void Envelope::reset() noexcept
    {
        gate_open_ = false;
        level_ = 0.0;
        enter(Stage::idle, 0, 0.0);
    }

    std::span<const ParameterInfo> Envelope::parameters() const noexcept
    {
        return gate_info;
    }

    void Envelope::enter(Stage stage, core::SampleCount duration, double target) noexcept
    {
        stage_ = stage;
        elapsed_ = 0;
        duration_ = duration;
        start_ = level_;
        target_ = target;
    }

    void Envelope::settle() noexcept
    {
        while (elapsed_ == duration_ && stage_ != Stage::idle && stage_ != Stage::sustain)
        {
            level_ = target_;
            switch (stage_)
            {
            case Stage::attack:
                if (settings_.mode == EnvelopeMode::ar)
                    enter(Stage::sustain, 0, 1.0);
                else
                    enter(Stage::decay, settings_.decay,
                          settings_.mode == EnvelopeMode::ad ? 0.0 : settings_.sustain);
                break;
            case Stage::decay:
                enter(settings_.mode == EnvelopeMode::ad ? Stage::idle : Stage::sustain, 0, level_);
                break;
            default:
                enter(Stage::idle, 0, 0.0);
                break;
            }
        }
    }

    void Envelope::advance() noexcept
    {
        if (elapsed_ == duration_)
            return;

        ++elapsed_;
        const double position = static_cast<double>(elapsed_) / static_cast<double>(duration_);
        const double blend = settings_.shape == EnvelopeShape::linear
            ? position : std::expm1(-5.0 * position) / std::expm1(-5.0);
        level_ = std::lerp(start_, target_, blend);
        settle();
    }

    core::Sample Envelope::next(bool gate) noexcept
    {
        if (!spec_)
            return 0.0f;
        if (gate && !gate_open_)
            enter(Stage::attack, settings_.attack, 1.0);
        else if (!gate && gate_open_ && settings_.mode != EnvelopeMode::ad)
            enter(Stage::release, settings_.release, 0.0);
        gate_open_ = gate;
        settle();
        const auto sample = static_cast<core::Sample>(level_);
        advance();
        return sample;
    }

    bool Envelope::process(core::ProcessingContext context, core::AudioView block,
                           std::span<const SignalView> signals) noexcept
    {
        if (!spec_ || !spec_->accepts(context, block) || signals.size() > 1)
            return false;

        const auto gate = signals.empty() ? SignalView::scalar(0.0f) : signals.front();
        if (!gate.covers(context))
            return false;

        for (std::size_t frame = 0; frame < context.frames; ++frame)
        {
            const auto value = *gate.value_at(context.sample_position + frame);
            const auto sample = next(core::is_finite(value) && value > 0.0f);
            for (std::size_t channel = 0; channel < block.channels().count; ++channel)
                *block.sample(channel, frame) = sample;
        }
        return true;
    }
}
