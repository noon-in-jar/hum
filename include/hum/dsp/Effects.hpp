#pragma once

#include <hum/dsp/Processor.hpp>

#include <array>
#include <vector>

namespace hum::dsp
{
    /// Prepared circular history for causal fractional reads. Read before pushing the current frame.
    class DelayLine
    {
    public:
        /// Maximum supported delay in frames.
        static constexpr std::size_t max_delay_frames = 384000;

        /// Allocate a silent history, or preserve the previous history on failure.
        /// @param max_frames Longest supported read in frames.
        /// @return True when the history was allocated.
        [[nodiscard]] bool prepare(std::size_t max_frames);
        /// Clear all samples and rewind the write position.
        void reset() noexcept;
        /// Read 1 to capacity() frames back, with linear interpolation. Invalid reads return silence.
        /// @param frames Distance behind the next write position.
        /// @return The interpolated history sample or silence for an invalid distance.
        [[nodiscard]] core::Sample read(double frames) const noexcept;
        /// Store one sample and advance the write position.
        /// @param sample New input sample.
        void push(core::Sample sample) noexcept;
        /// Query the prepared history length.
        /// @return The maximum read distance in frames, or zero before preparation.
        [[nodiscard]] std::size_t capacity() const noexcept { return history_.size(); }

    private:
        std::vector<core::Sample> history_;
        std::size_t cursor_ = 0;
    };

    /// Fixed echo and delay modulation settings.
    struct DelaySettings
    {
        /// Center delay in seconds.
        double seconds = 0.25;
        /// Peak deviation from the center delay in seconds.
        double depth_seconds = 0;
        /// Modulation frequency in hertz.
        double rate_hz = 0.5;
        /// Signed fraction of delayed audio fed back.
        double feedback = 0.35;
        /// Linear wet proportion.
        double wet = 0.5;
        /// Send the feedback to the opposite stereo channel.
        bool ping_pong = false;

        /// Create a shallow, feedback-free modulation preset.
        /// @return The chorus settings.
        [[nodiscard]] static DelaySettings chorus() noexcept;
        /// Create a short modulated delay preset with feedback.
        /// @return The flanger settings.
        [[nodiscard]] static DelaySettings flanger() noexcept;
    };

    /// Stereo or mono echo, chorus, and flanger using a sinusoidally modulated delay.
    class Delay final : public Processor
    {
    public:
        /// Store the fixed effect settings.
        /// @param settings Settings validated by prepare().
        explicit Delay(DelaySettings settings = {}) noexcept : settings_(settings) {}
        /// Allocate the delay history for the requested format.
        /// @param spec Sample rate, maximum block length, and channel layout.
        /// @return True when the format and settings were accepted.
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) override;
        /// Clear the delay history and restart modulation.
        void reset() noexcept override;
        /// Query the parameter signal metadata.
        /// @return An empty span because the settings are fixed.
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override { return {}; }
        /// Apply the modulated delay and feedback in place.
        /// @param context Timing and length of the block.
        /// @param block Caller-owned samples to transform.
        /// @param signals Empty span. This processor has no signal inputs.
        /// @return True when the block was processed.
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        DelaySettings settings_;
        std::array<DelayLine, 2> lines_;
        std::optional<core::ProcessingSpec> spec_;
        double phase_ = 0;
    };

    /// Sweep limits and mix for the all-pass cascade.
    struct PhaserSettings
    {
        /// Minimum cutoff in hertz.
        double low_hz = 200;
        /// Maximum cutoff in hertz.
        double high_hz = 1600;
        /// Sweep frequency in hertz.
        double rate_hz = 0.4;
        /// Linear wet proportion.
        double wet = 0.5;
    };

    /// Four swept first-order all-pass sections per channel.
    class Phaser final : public Processor
    {
    public:
        /// Store the fixed effect settings.
        /// @param settings Settings validated by prepare().
        explicit Phaser(PhaserSettings settings = {}) noexcept : settings_(settings) {}
        /// Validate the cutoff sweep for the requested format.
        /// @param spec Sample rate, maximum block length, and channel layout.
        /// @return True when the format and settings were accepted.
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) noexcept override;
        /// Clear the all-pass memories and restart the sweep.
        void reset() noexcept override;
        /// Query the parameter signal metadata.
        /// @return An empty span because the settings are fixed.
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override { return {}; }
        /// Apply the swept all-pass cascade and wet/dry mix.
        /// @param context Timing and length of the block.
        /// @param block Caller-owned samples to transform.
        /// @param signals Empty span. This processor has no signal inputs.
        /// @return True when the block was processed.
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        PhaserSettings settings_;
        std::optional<core::ProcessingSpec> spec_;
        std::array<std::array<core::Sample, 4>, 2> state_{};
        double phase_ = 0;
    };

    /// Decay, damping, and mix for the comb network.
    struct ReverbSettings
    {
        /// Nominal low-frequency RT60 in seconds.
        double decay_seconds = 1.5;
        /// Previous-sample weight of the damping filter.
        double damping = 0.3;
        /// Linear wet proportion.
        double wet = 0.3;
    };

    /// Parallel damped feedback combs with distinct delay times for left and right.
    class Reverb final : public Processor
    {
    public:
        /// Store the fixed effect settings.
        /// @param settings Settings validated by prepare().
        explicit Reverb(ReverbSettings settings = {}) noexcept : settings_(settings) {}
        /// Allocate the comb histories and calculate the feedback gains.
        /// @param spec Sample rate, maximum block length, and channel layout.
        /// @return True when the format and settings were accepted.
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) override;
        /// Clear the delay and damping states to discard the tail.
        void reset() noexcept override;
        /// Query the parameter signal metadata.
        /// @return An empty span because the settings are fixed.
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override { return {}; }
        /// Apply the reverb and wet/dry mix in place.
        /// @param context Timing and length of the block.
        /// @param block Caller-owned samples to transform.
        /// @param signals Empty span. This processor has no signal inputs.
        /// @return True when the block was processed.
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        struct Comb
        {
            DelayLine line;
            double feedback = 0;
            core::Sample lowpass = 0;
        };

        ReverbSettings settings_;
        std::optional<core::ProcessingSpec> spec_;
        std::array<std::array<Comb, 4>, 2> combs_;
    };

    /// Peak envelope with separate one-pole attack and release.
    class EnvelopeFollower
    {
    public:
        /// Configure the envelope detector and clear its current level.
        /// @param sample_rate Frames per second.
        /// @param attack_seconds Rising time constant, or zero for an immediate rise.
        /// @param release_seconds Falling time constant, or zero for an immediate fall.
        /// @return True when the settings were accepted.
        [[nodiscard]] bool prepare(double sample_rate, double attack_seconds, double release_seconds) noexcept;
        /// Clear the envelope level.
        void reset() noexcept { level_ = 0; }
        /// Update the envelope from a single sample.
        /// @param sample Input whose magnitude feeds the detector.
        /// @return Updated envelope magnitude.
        [[nodiscard]] core::Sample process(core::Sample sample) noexcept;

    private:
        double attack_ = 0;
        double release_ = 0;
        double level_ = 0;
    };

    /// Gain curve selected by the dynamics processor.
    enum class DynamicsMode
    {
        /// Reduce gain above threshold according to the compression ratio.
        compressor,
        /// Cap the current frame peak at the threshold.
        limiter,
        /// Mute frames while the detected envelope is below the threshold.
        gate
    };

    /// Detector and gain-curve settings for linked dynamics.
    struct DynamicsSettings
    {
        /// Gain curve to apply.
        DynamicsMode mode = DynamicsMode::compressor;
        /// Threshold in decibels relative to unity amplitude.
        double threshold_db = -12;
        /// Compressor ratio above threshold.
        double ratio = 4;
        /// Detector attack time constant in seconds.
        double attack_seconds = 0.01;
        /// Detector release time constant in seconds.
        double release_seconds = 0.1;
    };

    /// Hard-knee dynamics with a detector linked across channels.
    class Dynamics final : public Processor
    {
    public:
        /// Store the fixed effect settings.
        /// @param settings Settings validated by prepare().
        explicit Dynamics(DynamicsSettings settings = {}) noexcept : settings_(settings) {}
        /// Configure the linked detector and gain curve.
        /// @param spec Sample rate, maximum block length, and channel layout.
        /// @return True when the format and settings were accepted.
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) noexcept override;
        /// Clear the linked envelope.
        void reset() noexcept override { follower_.reset(); }
        /// Query the parameter signal metadata.
        /// @return An empty span because the settings are fixed.
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override { return {}; }
        /// Apply the linked dynamics gain to each channel.
        /// @param context Timing and length of the block.
        /// @param block Caller-owned samples to transform.
        /// @param signals Empty span. This processor has no signal inputs.
        /// @return True when the block was processed.
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        DynamicsSettings settings_;
        std::optional<core::ProcessingSpec> spec_;
        EnvelopeFollower follower_;
        double threshold_ = 1;
    };

    /// Endpoint-clamped, linearly interpolated transfer curve over [-1, 1].
    /// The default curve is tanh(drive * x), evaluated directly.
    class Waveshaper final : public Processor
    {
    public:
        /// Create a saturator with a hyperbolic tangent transfer curve.
        /// @param drive Input gain before applying saturation.
        explicit Waveshaper(double drive = 1) noexcept : drive_(drive) {}
        /// Copy a custom curve on the control path. Validated by prepare().
        /// @param curve Transfer values sampled uniformly on [-1, 1].
        /// @param drive Input gain before evaluating the curve.
        explicit Waveshaper(std::span<const core::Sample> curve, double drive = 1);
        /// Validate the drive and any custom transfer curve.
        /// @param spec Sample rate, maximum block length, and channel layout.
        /// @return True when the format and settings were accepted.
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) noexcept override;
        /// Retain the prepared format. The transfer curve is memoryless.
        void reset() noexcept override {}
        /// Query the parameter signal metadata.
        /// @return An empty span because the settings are fixed.
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override { return {}; }
        /// Apply the transfer curve to each sample.
        /// @param context Timing and length of the block.
        /// @param block Caller-owned samples to transform.
        /// @param signals Empty span. This processor has no signal inputs.
        /// @return True when the block was processed.
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        std::vector<core::Sample> curve_;
        double drive_;
        bool custom_ = false;
        std::optional<core::ProcessingSpec> spec_;
    };

    /// Symmetric amplitude quantization followed by a sample-and-hold.
    class Bitcrusher final : public Processor
    {
    public:
        /// Set quantization and sample-and-hold parameters.
        /// @param bits Signed quantizer bit depth.
        /// @param hold_frames Frames to hold each quantized sample.
        explicit Bitcrusher(unsigned bits = 8, unsigned hold_frames = 1) noexcept
            : bits_(bits), hold_frames_(hold_frames) {}
        /// Allocate held samples and configure the quantizer.
        /// @param spec Sample rate, maximum block length, and channel layout.
        /// @return True when the format and settings were accepted.
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) noexcept override;
        /// Restart the sample-and-hold at the next processed frame.
        void reset() noexcept override { remaining_ = 0; }
        /// Query the parameter signal metadata.
        /// @return An empty span because the settings are fixed.
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override { return {}; }
        /// Quantize and hold each channel using a shared frame clock.
        /// @param context Timing and length of the block.
        /// @param block Caller-owned samples to transform.
        /// @param signals Empty span. This processor has no signal inputs.
        /// @return True when the block was processed.
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        unsigned bits_;
        unsigned hold_frames_;
        unsigned remaining_ = 0;
        double steps_ = 1;
        std::vector<core::Sample> held_;
        std::optional<core::ProcessingSpec> spec_;
    };

    /// Two crossfaded fractional read heads. Ratio 1 is an immediate identity.
    class PitchShift final : public Processor
    {
    public:
        /// Set the pitch ratio and read-head sweep length.
        /// @param ratio Output frequency divided by input frequency.
        /// @param window_frames Length of the delay sweep in frames.
        explicit PitchShift(double ratio = 1, std::size_t window_frames = 2048) noexcept
            : ratio_(ratio), window_frames_(window_frames) {}
        /// Nominal delay in frames. Non-unity read delays vary from 1 to window_frames + 1.
        /// @return The nominal center delay for a prepared non-unity shift, or zero otherwise.
        [[nodiscard]] std::size_t latency() const noexcept;
        /// Allocate the delay histories for a non-unity shift.
        /// @param spec Sample rate, maximum block length, and channel layout.
        /// @return True when the format and settings were accepted.
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) override;
        /// Clear the delay histories and return the read heads to their initial positions.
        void reset() noexcept override;
        /// Query the parameter signal metadata.
        /// @return An empty span because the settings are fixed.
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override { return {}; }
        /// Apply the pitch shift while preserving the number of frames.
        /// @param context Timing and length of the block.
        /// @param block Caller-owned samples to transform.
        /// @param signals Empty span. This processor has no signal inputs.
        /// @return True when the block was processed.
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        double ratio_;
        std::size_t window_frames_;
        std::optional<core::ProcessingSpec> spec_;
        std::array<DelayLine, 2> lines_;
        double phase_ = 0;
    };

    /// Coefficients for mixing left and right input into two outputs.
    struct StereoMatrix
    {
        /// Left input gain into the left output.
        double left_from_left = 1;
        /// Right input gain into the left output.
        double left_from_right = 0;
        /// Left input gain into the right output.
        double right_from_left = 0;
        /// Right input gain into the right output.
        double right_from_right = 1;

        /// Equal-power pan of the stereo average. Position is in [-1, 1].
        /// @param position Pan position from full left to full right.
        /// @return Matrix that pans the stereo average.
        [[nodiscard]] static StereoMatrix pan(double position) noexcept;
        /// Attenuate the opposite channel toward either end of [-1, 1].
        /// @param position Balance position from full left to full right.
        /// @return Matrix with independent gains for the left and right inputs.
        [[nodiscard]] static StereoMatrix balance(double position) noexcept;
    };

    /// Apply a two-by-two matrix in place to a stereo block.
    class StereoMix final : public Processor
    {
    public:
        /// Store the coefficients for a stereo mix.
        /// @param matrix Gains from each input to each output.
        explicit StereoMix(StereoMatrix matrix = {}) noexcept : matrix_(matrix) {}
        /// Validate the matrix and require a stereo format.
        /// @param spec Sample rate, maximum block length, and channel layout.
        /// @return True when the format and settings were accepted.
        [[nodiscard]] bool prepare(core::ProcessingSpec spec) noexcept override;
        /// Retain the prepared format. Matrix mixing is memoryless.
        void reset() noexcept override {}
        /// Query the parameter signal metadata.
        /// @return An empty span because the settings are fixed.
        [[nodiscard]] std::span<const ParameterInfo> parameters() const noexcept override { return {}; }
        /// Apply the matrix to both inputs before replacing their samples.
        /// @param context Timing and length of the block.
        /// @param block Caller-owned samples to transform.
        /// @param signals Empty span. This processor has no signal inputs.
        /// @return True when the block was processed.
        [[nodiscard]] bool process(core::ProcessingContext context, core::AudioView block,
                                   std::span<const SignalView> signals = {}) noexcept override;

    private:
        StereoMatrix matrix_;
        std::optional<core::ProcessingSpec> spec_;
    };
}
