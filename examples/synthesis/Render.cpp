#include "Render.hpp"

#include <hum/core/AudioBuffer.hpp>
#include <hum/core/Time.hpp>
#include <hum/dsp/Gain.hpp>
#include <hum/dsp/Math.hpp>
#include <hum/io/WavWriter.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <exception>
#include <iostream>
#include <limits>

namespace synthesis
{
    bool render(const Settings& settings, hum::dsp::Waveform waveform, const std::filesystem::path& path)
    {
        using namespace hum;
        constexpr std::size_t block_size = 512;
        constexpr core::AudioChannels mono{};
        const double rate = settings.sample_rate;
        const double frequency = settings.frequency;
        const auto frames = core::seconds_to_samples(settings.seconds, rate);
        if (!frames || *frames == 0 || *frames > std::numeric_limits<std::size_t>::max()
            || !(frequency > 0.0 && frequency < dsp::nyquist_frequency(rate))
            || !dsp::is_finite(settings.amplitude) || settings.amplitude < 0.0f || settings.amplitude > 1.0f
            || !dsp::is_finite(settings.pulse_width) || settings.pulse_width < 0.0f || settings.pulse_width > 1.0f
            || io::validate_pcm16_wav(mono, static_cast<std::size_t>(*frames), settings.sample_rate)
                != io::WavResult::success)
        {
            std::cerr << "Invalid synthesis settings or WAV size\n";
            return false;
        }

        try
        {
            core::AudioBuffer storage;
            const auto count = static_cast<std::size_t>(*frames);
            dsp::Oscillator oscillator(waveform);
            dsp::Gain gain;
            const core::ProcessingSpec spec{rate, block_size, mono};
            if (!oscillator.prepare(spec) || !gain.prepare(spec) || !storage.prepare(mono, count))
            {
                std::cerr << "Could not prepare synthesis\n";
                return false;
            }

            // Keep one oscillator across blocks so its phase advances continuously.
            const std::array oscillator_signals{
                dsp::SignalView::scalar(settings.frequency), dsp::SignalView::scalar(settings.pulse_width)
            };
            const std::array gain_signals{dsp::SignalView::scalar(settings.amplitude)};
            const auto view = storage.view();
            for (std::size_t offset = 0; offset < count;)
            {
                const auto length = std::min(block_size, count - offset);
                const auto block = *view.subview(offset, length);
                const core::ProcessingContext context{rate, offset, length};
                if (!oscillator.process(context, block, oscillator_signals)
                    || !gain.process(context, block, gain_signals))
                {
                    std::cerr << "Could not render synthesis block\n";
                    return false;
                }
                offset += length;
            }

            // Audition-only fades. Keep raw oscillator tests free of this processing.
            const auto fade = std::min(static_cast<std::size_t>(rate * 0.005), count / 2);
            for (std::size_t i = 0; i < fade; ++i)
            {
                const auto factor = static_cast<float>(i) / static_cast<float>(fade);
                *view.sample(0, i) *= factor;
                *view.sample(0, count - 1 - i) *= factor;
            }

            const auto result = io::write_pcm16_wav(path, view.as_const(), settings.sample_rate);
            if (result != io::WavResult::success)
            {
                std::cerr << "WAV export failed for " << path << " (result " << static_cast<int>(result) << ")\n";
                return false;
            }
            std::cout << "Wrote " << path << '\n';
            return true;
        }
        catch (const std::exception& error)
        {
            std::cerr << "Synthesis export failed for " << path << " (" << error.what() << ")\n";
            return false;
        }
    }
}
