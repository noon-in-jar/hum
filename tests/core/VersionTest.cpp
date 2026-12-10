#include <hum/core/Version.hpp>

#include <array>
#include <charconv>
#include <system_error>

#include <gtest/gtest.h>

namespace
{
    TEST(VersionTest, ReportsSemanticVersionComponents)
    {
        const auto info = hum::core::version();
        ASSERT_FALSE(info.string.empty());

        const std::array components{info.major, info.minor, info.patch};
        auto remainder = info.string;
        for (std::size_t index = 0; index < components.size(); ++index)
        {
            std::uint32_t parsed{};
            const auto result = std::from_chars(remainder.data(), remainder.data() + remainder.size(), parsed);
            ASSERT_EQ(result.ec, std::errc{});
            EXPECT_EQ(parsed, components[index]);
            remainder.remove_prefix(static_cast<std::size_t>(result.ptr - remainder.data()));
            if (index + 1 < components.size())
            {
                ASSERT_TRUE(remainder.starts_with('.'));
                remainder.remove_prefix(1);
            }
        }

        EXPECT_TRUE(remainder.empty() || remainder.starts_with('-') || remainder.starts_with('+'));
        if (info.is_release)
        {
            EXPECT_TRUE(remainder.empty());
            EXPECT_FALSE(info.is_dirty);
            if (info.commits_since_tag)
            {
                EXPECT_EQ(*info.commits_since_tag, 0u);
            }
        }
    }

    TEST(VersionTest, ReportsConsistentGitMetadata)
    {
        const auto info = hum::core::version();
        if (info.has_git_metadata)
        {
            EXPECT_TRUE(info.commit.size() == 40 || info.commit.size() == 64);
            EXPECT_GE(info.short_commit.size(), 7u);
            EXPECT_TRUE(info.commit.starts_with(info.short_commit));
            EXPECT_EQ(info.commit.find_first_not_of("0123456789abcdef"), std::string_view::npos);
        }
        else
        {
            EXPECT_TRUE(info.commit.empty());
            EXPECT_TRUE(info.short_commit.empty());
            EXPECT_FALSE(info.commits_since_tag.has_value());
            EXPECT_FALSE(info.is_dirty);
        }
    }

    TEST(VersionTest, ReturnsStableViewsAndValues)
    {
        const auto first = hum::core::version();
        const auto second = hum::core::version();

        EXPECT_EQ(first.string, hum::core::version_string());
        EXPECT_EQ(first.string.data(), hum::core::version_string().data());
        EXPECT_EQ(first.string.data(), second.string.data());
        EXPECT_EQ(first.commit.data(), second.commit.data());
        EXPECT_EQ(first.short_commit.data(), second.short_commit.data());
        EXPECT_EQ(first.major, second.major);
        EXPECT_EQ(first.minor, second.minor);
        EXPECT_EQ(first.patch, second.patch);
        EXPECT_EQ(first.commits_since_tag, second.commits_since_tag);
        EXPECT_EQ(first.has_git_metadata, second.has_git_metadata);
        EXPECT_EQ(first.is_release, second.is_release);
        EXPECT_EQ(first.is_dirty, second.is_dirty);
    }
}
