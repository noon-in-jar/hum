#include <hum/io/WavWriter.hpp>

#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <vector>

#include <gtest/gtest.h>

namespace
{
    using namespace hum::core;
    using namespace hum::io;
    namespace fs = std::filesystem;
    constexpr AudioChannels stereo{ChannelLayout::stereo, 2};

    class TestFile
    {
    public:
        explicit TestFile(const char* name) : path(name) {}
        ~TestFile()
        {
            std::error_code error;
            fs::remove(path, error);
        }

        fs::path path;
    };

    std::vector<unsigned char> read_file(const fs::path& path)
    {
        std::ifstream file(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    }

    TEST(WavWriterTest, MonoHeaderAndPcmQuantization)
    {
        const TestFile file("wav-unit-mono.wav");
        constexpr Sample half_step = 1.0f / 65536.0f;
        constexpr std::array<Sample, 10> samples{-2, -1, -0.5f, -half_step, -0.0f, half_step, 0.5f, 1, 2, half_step / 2};
        const auto view = ConstAudioView::create(samples, {}, samples.size(), SampleOrder::planar).value();
        ASSERT_EQ(write_pcm16_wav(file.path, view, 48000), WavResult::success);

        const std::vector<unsigned char> expected{
            'R', 'I', 'F', 'F', 56, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ',
            16, 0, 0, 0, 1, 0, 1, 0, 0x80, 0xbb, 0, 0, 0, 0x77, 1, 0,
            2, 0, 16, 0, 'd', 'a', 't', 'a', 20, 0, 0, 0,
            0, 0x80, 0, 0x80, 0, 0xc0, 0xff, 0xff, 0, 0, 1, 0, 0, 0x40, 0xff, 0x7f, 0xff, 0x7f, 0, 0
        };
        EXPECT_EQ(read_file(file.path), expected);
    }

    TEST(WavWriterTest, PreservesStereoOrderWithPaddingAndSubview)
    {
        const TestFile planar_file("wav-unit-planar.wav");
        const TestFile interleaved_file("wav-unit-interleaved.wav");
        constexpr std::array<Sample, 7> planar{0, 0.5f, 1, 80, 0, -0.5f, -1};
        constexpr std::array<Sample, 8> interleaved{0, 0, 80, 0.5f, -0.5f, 80, 1, -1};
        const auto a = ConstAudioView::create(planar, stereo, 3, SampleOrder::planar, 4)->subview(1, 2).value();
        const auto b = ConstAudioView::create(interleaved, stereo, 3, SampleOrder::interleaved, 3)->subview(1, 2).value();
        ASSERT_EQ(write_pcm16_wav(planar_file.path, a, 44100), WavResult::success);
        ASSERT_EQ(write_pcm16_wav(interleaved_file.path, b, 44100), WavResult::success);

        const std::vector<unsigned char> expected{
            'R', 'I', 'F', 'F', 44, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ',
            16, 0, 0, 0, 1, 0, 2, 0, 0x44, 0xac, 0, 0, 0x10, 0xb1, 2, 0,
            4, 0, 16, 0, 'd', 'a', 't', 'a', 8, 0, 0, 0,
            0, 0x40, 0, 0xc0, 0xff, 0x7f, 0, 0x80
        };
        EXPECT_EQ(read_file(planar_file.path), expected);
        EXPECT_EQ(read_file(interleaved_file.path), expected);
    }

    TEST(WavWriterTest, EnforcesRateLayoutAndRiffLimits)
    {
        constexpr auto max = std::numeric_limits<std::uint32_t>::max();
        constexpr auto max_frames = (max - 36u) / 4u;
        EXPECT_EQ(validate_pcm16_wav({ChannelLayout::discrete, 2}, 10, 44100), WavResult::invalid_format);
        EXPECT_EQ(validate_pcm16_wav({ChannelLayout::stereo, 1}, 10, 44100), WavResult::invalid_format);
        EXPECT_EQ(validate_pcm16_wav(stereo, 10, 0), WavResult::invalid_format);
        EXPECT_EQ(validate_pcm16_wav(stereo, 10, max / 4u), WavResult::success);
        EXPECT_EQ(validate_pcm16_wav(stereo, 10, max / 4u + 1u), WavResult::invalid_format);
        EXPECT_EQ(validate_pcm16_wav(stereo, max_frames, 44100), WavResult::success);
        EXPECT_EQ(validate_pcm16_wav(stereo, max_frames + 1u, 44100), WavResult::too_large);
        EXPECT_EQ(validate_pcm16_wav({}, std::numeric_limits<std::size_t>::max(), 44100), WavResult::too_large);
    }

    TEST(WavWriterTest, EmptyFileAndValidationBeforeTruncation)
    {
        const TestFile file("wav-unit-validation.wav");
        const auto empty = ConstAudioView::create({}, {}, 0, SampleOrder::planar).value();
        ASSERT_EQ(write_pcm16_wav(file.path, empty, 48000), WavResult::success);
        const auto original = read_file(file.path);
        ASSERT_EQ(original.size(), 44u);
        EXPECT_EQ(original[4], 36u);
        EXPECT_EQ(original[40], 0u);
        EXPECT_EQ(write_pcm16_wav(file.path, empty, 0), WavResult::invalid_format);

        for (const Sample bad : {std::numeric_limits<Sample>::quiet_NaN(), std::numeric_limits<Sample>::infinity(),
                                 -std::numeric_limits<Sample>::infinity()})
        {
            const std::array samples{0.25f, bad};
            const auto view = ConstAudioView::create(samples, {}, samples.size(), SampleOrder::planar).value();
            EXPECT_EQ(write_pcm16_wav(file.path, view, 48000), WavResult::non_finite_sample);
        }
        EXPECT_EQ(read_file(file.path), original);
    }

    TEST(WavWriterTest, ReportsOpenAndWriteErrors)
    {
        const auto empty = ConstAudioView::create({}, {}, 0, SampleOrder::planar).value();
        EXPECT_EQ(write_pcm16_wav(".", empty, 48000), WavResult::open_failed);
#ifdef __linux__
        if (fs::is_character_file("/dev/full"))
        {
            EXPECT_EQ(write_pcm16_wav("/dev/full", empty, 48000), WavResult::write_failed);
        }
#endif
    }
}
