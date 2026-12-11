#include <hum/dsp/Iir.hpp>

#include "ProcessingMath.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace hum::dsp
{
    Iir::Iir(BiquadCoefficients section) : Iir(std::span{&section, 1})
    {
    }

    Iir::Iir(std::span<const BiquadCoefficients> sections)
    {
        if (sections.size() > max_sections || !std::ranges::all_of(sections, &BiquadCoefficients::stable))
            throw std::invalid_argument("Invalid IIR cascade");
        sections_.assign(sections.begin(), sections.end());
    }

    bool Iir::prepare(core::ProcessingSpec spec)
    {
        if (!spec.valid() || sections_.size() > states_.max_size() / spec.channels.count)
            return false;

        states_.assign(spec.channels.count * sections_.size(), {});
        spec_ = spec;
        return true;
    }

    void Iir::reset() noexcept
    {
        std::ranges::fill(states_, State{});
    }

    bool Iir::process(core::ProcessingContext context, core::AudioView block,
                      std::span<const SignalView> signals) noexcept
    {
        if (!spec_ || !spec_->accepts(context, block) || !signals.empty())
            return false;
        if (sections_.empty())
            return true;

        for (std::size_t channel = 0; channel < block.channels().count; ++channel)
        {
            for (std::size_t frame = 0; frame < context.frames; ++frame)
            {
                auto& sample = *block.sample(channel, frame);
                double value = detail::clean_sample(sample);
                for (std::size_t i = 0; i < sections_.size(); ++i)
                {
                    const auto& c = sections_[i];
                    auto& state = states_[channel * sections_.size() + i];
                    const double output = c.b0 * value + state.first;
                    state.first = c.b1 * value - c.a1 * output + state.second;
                    state.second = c.b2 * value - c.a2 * output;
                    if (!std::isfinite(output) || !std::isfinite(state.first) || !std::isfinite(state.second))
                    {
                        state = {};
                        value = 0;
                    }
                    else
                        value = output;
                }
                sample = detail::clean_sample(value);
            }
        }
        return true;
    }

    std::optional<std::vector<BiquadCoefficients>> design_equalizer(
        double sample_rate, std::span<const BiquadDesign> bands)
    {
        if (!core::is_valid_sample_rate(sample_rate) || bands.size() > Iir::max_sections)
            return std::nullopt;

        std::vector<BiquadCoefficients> sections;
        sections.reserve(bands.size());
        for (const auto& band : bands)
        {
            const auto section = design_biquad(sample_rate, band);
            if (!section)
                return std::nullopt;
            sections.push_back(*section);
        }
        return sections;
    }
}
