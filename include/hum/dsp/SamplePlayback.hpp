#pragma once

#include <hum/dsp/Envelope.hpp>
#include <hum/dsp/Random.hpp>

#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace hum::dsp
{
    /// Immutable, decoded mono PCM and its native sample rate.
    class SampleClip
    {
    public:
        /// Copy nonempty finite PCM on the control path.
        /// @param sample_rate Native frames per second.
        /// @param samples Mono PCM frames to copy.
        /// @return The immutable clip, or null for invalid input.
        [[nodiscard]] static std::shared_ptr<const SampleClip> create(
            double sample_rate, std::span<const core::Sample> samples);

        /// Query the native sample rate.
        /// @return Source frames per second.
        [[nodiscard]] double sample_rate() const noexcept { return sample_rate_; }
        /// Query the clip length.
        /// @return Number of source frames.
        [[nodiscard]] std::size_t frames() const noexcept { return samples_.size(); }

    private:
        friend class SampleVoice;
        friend class GranularVoice;
        SampleClip(double sample_rate, std::span<const core::Sample> samples);
        [[nodiscard]] double read(double position, std::size_t end, std::size_t successor) const noexcept;

        double sample_rate_;
        std::vector<core::Sample> samples_;
    };

    /// Source frame bounds for a forward loop.
    struct SampleLoop
    {
        std::size_t start = 0; ///< Inclusive source frame.
        std::size_t end = 0; ///< Exclusive source frame.
    };

    /// Forward sample playback, optionally looping while the envelope gate is held.
    class SampleVoice
    {
    public:
        /// Pitch is a positive rate multiplier. Loop points are in source frames.
        /// @param output_rate Output frames per second.
        /// @param clip Immutable mono source clip.
        /// @param pitch Playback speed multiplier relative to the native rate.
        /// @param loop Optional source frame bounds.
        /// @param envelope Gate envelope settings.
        /// @return True when the voice was configured.
        [[nodiscard]] bool prepare(double output_rate, std::shared_ptr<const SampleClip> clip,
                                   double pitch = 1.0, std::optional<SampleLoop> loop = {},
                                   EnvelopeSettings envelope = {});
        /// Stop playback and reset the cursor and envelope.
        void reset() noexcept;
        /// A rising gate restarts playback. A falling gate exits the loop and releases the envelope.
        /// @param gate Whether the playback and envelope gate is open.
        [[nodiscard]] core::Sample next(bool gate) noexcept;
        /// Whether the playback cursor is still inside the source.
        /// @return True while the playback cursor is inside the source.
        [[nodiscard]] bool playing() const noexcept { return playing_; }

    private:
        std::shared_ptr<const SampleClip> clip_;
        std::optional<SampleLoop> loop_;
        Envelope envelope_{EnvelopeSettings{}};
        double step_ = 0.0;
        double position_ = 0.0;
        bool gate_ = false;
        bool playing_ = false;
    };

    /// Grain capacity, timing, position, pitch, and randomization settings.
    struct GrainSettings
    {
        /// Maximum number of simultaneous grains requested for the voice.
        std::size_t capacity = 16;
        std::size_t duration = 256; ///< Output frames per grain, at least three.
        double density = 10.0; ///< Starts per second, at most one per output frame.
        double position = 0.0; ///< Start in source frames.
        double position_jitter = 0.0; ///< Maximum start deviation in source frames.
        double pitch = 1.0; ///< Positive rate multiplier.
        double pitch_jitter = 0.0; ///< Relative deviation in [0, 1).
        /// Initial state of the grain randomization sequence.
        std::uint64_t seed = 0;
    };

    /// Bounded granular source with Hann windows and no grain stealing.
    class GranularVoice
    {
    public:
        /// Maximum supported number of simultaneous grains.
        static constexpr std::size_t max_grains = 64;

        /// Configure the grain scheduler and clear active grains.
        /// @param output_rate Output frames per second.
        /// @param clip Immutable mono source clip.
        /// @param settings Capacity, timing, position, pitch, and randomization.
        /// @return True when the settings were accepted.
        [[nodiscard]] bool prepare(double output_rate, std::shared_ptr<const SampleClip> clip,
                                   GrainSettings settings);
        /// Clears grains and restarts the seeded scheduler.
        void reset() noexcept;
        /// With positive density, schedule on the first frame and at the configured average rate.
        /// Disabling starts skips scheduled events while existing grains finish.
        /// @param start_grains Whether scheduled events may launch new grains.
        [[nodiscard]] core::Sample next(bool start_grains = true) noexcept;
        /// Query the number of grains still rendering.
        /// @return Active grain count.
        [[nodiscard]] std::size_t active_grains() const noexcept { return active_; }

    private:
        struct Grain
        {
            double position = 0.0;
            double step = 0.0;
            std::size_t age = 0;
            bool active = false;
        };

        void launch() noexcept;

        std::shared_ptr<const SampleClip> clip_;
        std::array<Grain, max_grains> grains_{};
        GrainSettings settings_;
        Random random_{0};
        std::size_t active_ = 0;
        double interval_step_ = 0.0;
        double start_phase_ = 1.0;
        double phase_error_ = 0.0;
        double pitch_step_ = 0.0;
    };
}
