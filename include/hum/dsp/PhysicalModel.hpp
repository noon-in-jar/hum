#pragma once

#include <hum/core/AudioBuffer.hpp>
#include <hum/dsp/Random.hpp>

#include <array>
#include <complex>
#include <span>
#include <vector>

namespace hum::dsp
{
    /// Seeded Karplus–Strong plucked string with a fractional delay and averaging loss filter.
    class PluckedString
    {
    public:
        /// Maximum supported delay period in frames.
        static constexpr std::size_t max_delay_frames = 65536;

        /// The period must be between 4 and max_delay_frames. Feedback is in [0, 1).
        /// This control-path call allocates the delay line.
        /// @param sample_rate Output frames per second.
        /// @param frequency String fundamental in hertz.
        /// @param feedback Attenuation applied on each delay pass.
        /// @param seed Initial state of the excitation noise sequence.
        /// @return True when the string was configured.
        [[nodiscard]] bool prepare(double sample_rate, double frequency, double feedback,
                                   std::uint64_t seed = 0);
        /// Silence the line and rewind its random sequence.
        void reset() noexcept;
        /// Restart the string with one period of noise. Strength is in [0, 1].
        /// @param strength Linear excitation strength.
        /// @return True when the pluck was scheduled.
        [[nodiscard]] bool pluck(double strength = 1.0) noexcept;
        /// Render and advance the string by one frame.
        /// @return The current string sample.
        [[nodiscard]] core::Sample next() noexcept;

    private:
        std::vector<double> delay_;
        Random random_{0};
        std::uint64_t seed_ = 0;
        std::size_t cursor_ = 0;
        std::size_t history_ = 0;
        std::size_t excitation_frames_ = 0;
        std::size_t remaining_ = 0;
        double fraction_ = 0.0;
        double feedback_ = 0.0;
        double strength_ = 0.0;
    };

    /// Frequency, decay, and output gain of one mode.
    struct ResonantMode
    {
        double frequency = 440.0; ///< Hertz, strictly between DC and Nyquist.
        double decay = 0.5; ///< Seconds for a free oscillation to lose 60 dB of amplitude.
        /// Linear contribution of this mode to the output.
        core::Sample gain = 1.0f;
    };

    /// Parallel damped resonators driven by impulse or tapered noise impacts.
    class ModalVoice
    {
    public:
        /// Maximum number of parallel resonators.
        static constexpr std::size_t max_modes = 64;
        /// Maximum length of a noise impact in frames.
        static constexpr std::size_t max_impact_frames = 65536;

        /// Configure the resonator bank and clear its history.
        /// @param sample_rate Output frames per second.
        /// @param modes Frequency, decay, and gain for each mode.
        /// @param seed Initial state of the impact noise sequence.
        /// @return True when the modes were accepted.
        [[nodiscard]] bool prepare(double sample_rate, std::span<const ResonantMode> modes,
                                   std::uint64_t seed = 0) noexcept;
        /// Clear the resonators and pending excitation, and rewind the noise sequence.
        void reset() noexcept;
        /// Schedule a one-frame impulse. Strength is in [0, 1].
        /// @param strength Linear impulse strength.
        /// @return True when the impulse was scheduled.
        [[nodiscard]] bool strike(double strength = 1.0) noexcept;
        /// Schedule a linearly tapered noise burst. It replaces pending excitation.
        /// @param frames Burst duration in output frames.
        /// @param strength Linear noise strength in [0, 1].
        /// @return True when the burst was scheduled.
        [[nodiscard]] bool strike_noise(std::size_t frames, double strength = 1.0) noexcept;
        /// Render and advance the resonator bank by one frame.
        /// @return The sum of the mode outputs.
        [[nodiscard]] core::Sample next() noexcept;

    private:
        struct Mode
        {
            std::complex<double> pole;
            std::complex<double> state;
            double gain = 0.0;
        };
        std::array<Mode, max_modes> modes_{};
        std::size_t count_ = 0;
        Random random_{0};
        std::uint64_t seed_ = 0;
        std::size_t remaining_ = 0;
        std::size_t duration_ = 0;
        double strength_ = 0.0;
        bool noise_ = false;
    };
}
