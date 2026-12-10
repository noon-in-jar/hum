#include <hum/io/WavWriter.hpp>

#include <filesystem>
#include <system_error>

int main()
{
    using namespace hum;
    constexpr core::Sample samples[] = {1.0f, -1.0f};
    const auto stereo = core::ConstAudioView::create(samples, {core::ChannelLayout::stereo, 2},
                                                    1, core::SampleOrder::interleaved);
    if (!stereo)
        return 1;

    const std::filesystem::path path = "installed-consumer.wav";
    if (io::write_pcm16_wav(path, *stereo, 44100) != io::WavResult::success)
        return 1;

    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    const bool success = !error && size == 48;
    std::filesystem::remove(path, error);
    return success && !error ? 0 : 1;
}
