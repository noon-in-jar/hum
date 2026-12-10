#pragma once

#include <hum/core/AudioBuffer.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>

namespace hum::io
{
    /// Result of validating or exporting a PCM WAV file.
    enum class WavResult
    {
        /// The operation completed.
        success,
        /// The channel layout or sample rate cannot be represented.
        invalid_format,
        /// The frame count exceeds the RIFF size limit.
        too_large,
        /// At least one sample is NaN or infinity.
        non_finite_sample,
        /// The output path could not be opened.
        open_failed,
        /// Writing or flushing the stream failed.
        write_failed,
        /// Closing the stream failed.
        close_failed
    };

    /// Validate the format and size of a signed 16-bit RIFF/WAVE file without I/O.
    /// @param channels Mono or left/right stereo channel configuration.
    /// @param frames Number of frames, including zero.
    /// @param sample_rate Positive integer rate in frames per second.
    /// @return Success, invalid format, or RIFF size overflow.
    [[nodiscard]] WavResult validate_pcm16_wav(core::AudioChannels channels, std::size_t frames,
                                               std::uint32_t sample_rate) noexcept;

    /// Export signed 16-bit PCM on the control path. An I/O error may leave a partial file.
    /// @param path Destination file, replaced if it already exists and input validates.
    /// @param audio Borrowed planar or interleaved audio, held unchanged for the call.
    /// @param sample_rate Positive integer rate in frames per second.
    /// @return Result of validation or file output, including explicit finalization.
    [[nodiscard]] WavResult write_pcm16_wav(const std::filesystem::path& path, core::ConstAudioView audio,
                                            std::uint32_t sample_rate);
}
