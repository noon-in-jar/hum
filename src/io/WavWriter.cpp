#include <hum/io/WavWriter.hpp>

#include <hum/core/Math.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <limits>
#include <span>

namespace hum::io
{
    namespace
    {
        constexpr std::uint32_t riff_overhead = 36;
        constexpr std::uint32_t bytes_per_sample = 2;

        void write_le(std::span<unsigned char> bytes, std::uint32_t value) noexcept
        {
            for (auto& byte : bytes)
            {
                byte = static_cast<unsigned char>(value & 0xffu);
                value >>= 8;
            }
        }

        [[nodiscard]] std::uint16_t pcm16(core::Sample sample) noexcept
        {
            const double scaled = std::clamp(static_cast<double>(sample), -1.0, 1.0) * 32768.0;
            const auto code = static_cast<std::int32_t>(std::min(32767.0, std::round(scaled)));
            return static_cast<std::uint16_t>(code);
        }
    }

    WavResult validate_pcm16_wav(core::AudioChannels channels, std::size_t frames,
                                 std::uint32_t sample_rate) noexcept
    {
        if (!channels.valid() || channels.layout == core::ChannelLayout::discrete || sample_rate == 0)
            return WavResult::invalid_format;

        const auto block_align = static_cast<std::uint32_t>(channels.count) * bytes_per_sample;
        constexpr auto max_field = std::numeric_limits<std::uint32_t>::max();
        if (sample_rate > max_field / block_align)
            return WavResult::invalid_format;
        if (frames > (max_field - riff_overhead) / block_align)
            return WavResult::too_large;

        return WavResult::success;
    }

    WavResult write_pcm16_wav(const std::filesystem::path& path, core::ConstAudioView audio,
                              std::uint32_t sample_rate)
    {
        const auto channels = audio.channels();
        const auto validation = validate_pcm16_wav(channels, audio.frames(), sample_rate);
        if (validation != WavResult::success)
            return validation;

        for (std::size_t frame = 0; frame < audio.frames(); ++frame)
        {
            for (std::size_t channel = 0; channel < channels.count; ++channel)
            {
                if (!core::is_finite(*audio.sample(channel, frame)))
                    return WavResult::non_finite_sample;
            }
        }

        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        if (!file)
            return WavResult::open_failed;

        const auto block_align = static_cast<std::uint32_t>(channels.count) * bytes_per_sample;
        const auto data_size = static_cast<std::uint32_t>(audio.frames()) * block_align;
        std::array<unsigned char, 44> header{
            'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ',
            16, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 16, 0, 'd', 'a', 't', 'a', 0, 0, 0, 0
        };
        const auto fields = std::span(header);
        write_le(fields.subspan<4, 4>(), riff_overhead + data_size);
        write_le(fields.subspan<22, 2>(), static_cast<std::uint32_t>(channels.count));
        write_le(fields.subspan<24, 4>(), sample_rate);
        write_le(fields.subspan<28, 4>(), sample_rate * block_align);
        write_le(fields.subspan<32, 2>(), block_align);
        write_le(fields.subspan<40, 4>(), data_size);
        if (!file.write(reinterpret_cast<const char*>(header.data()), header.size()))
            return WavResult::write_failed;

        std::array<unsigned char, 4096> bytes{};
        std::size_t used = 0;
        for (std::size_t frame = 0; frame < audio.frames(); ++frame)
        {
            for (std::size_t channel = 0; channel < channels.count; ++channel)
            {
                write_le(std::span(bytes).subspan(used, bytes_per_sample), pcm16(*audio.sample(channel, frame)));
                used += bytes_per_sample;
                if (used == bytes.size())
                {
                    if (!file.write(reinterpret_cast<const char*>(bytes.data()), bytes.size()))
                        return WavResult::write_failed;
                    used = 0;
                }
            }
        }

        if (!file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(used))
            || !file.flush())
            return WavResult::write_failed;
        file.close();
        return file ? WavResult::success : WavResult::close_failed;
    }
}
