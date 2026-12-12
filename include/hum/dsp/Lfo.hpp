#pragma once

#include <hum/dsp/Oscillator.hpp>

namespace hum::dsp
{
    /// Low-frequency oscillator with one output value per control tick.
    /// The host serializes preparation, reset and rendering on each instance.
    class Lfo
    {
    public:
        explicit Lfo(Waveform waveform = Waveform::sine) noexcept;

        /// Prepare at audio_sample_rate / frames_per_tick, with frequency in hertz.
        /// The frequency magnitude must be at most half the resulting control rate.
        /// Invalid configuration preserves the previous preparation.
        /// @param audio_sample_rate Audio frames per second.
        /// @param frames_per_tick Audio frames between control updates.
        /// @param max_ticks Maximum ticks accepted per render call.
        /// @param frequency Oscillator frequency in hertz.
        /// @return True when the LFO was configured.
        [[nodiscard]] bool prepare(double audio_sample_rate, core::SampleCount frames_per_tick,
                                   std::size_t max_ticks, core::Sample frequency) noexcept;

        /// Reset phase to zero.
        void reset() noexcept;

        /// Write one sample per tick.
        /// Keep the caller-owned values alive and unchanged while the returned view is in use.
        /// The first frame labels the first tick. Phase advances only by the ticks rendered.
        /// Failure leaves both phase and output unchanged.
        /// @param values Caller-owned destination with one sample per requested tick.
        /// @param first_audio_frame Absolute frame of the first tick.
        /// @return A held control signal backed by values, or no value on failure.
        [[nodiscard]] std::optional<SignalView> render(std::span<core::Sample> values,
                                                       core::SampleCount first_audio_frame) noexcept;

    private:
        Oscillator oscillator_;
        double control_rate_ = 0.0;
        core::SampleCount frames_per_tick_ = 0;
        core::Sample frequency_ = 0.0f;
    };
}
