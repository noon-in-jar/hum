#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace hum::core
{
    /// Build version metadata returned by value. String views returned by
    /// version() borrow immutable storage that lives for the life of the program.
    struct Version
    {
        /// Major component of the semantic version.
        std::uint32_t major;
        /// Minor component of the semantic version.
        std::uint32_t minor;
        /// Patch component of the semantic version.
        std::uint32_t patch;

        /// Full version string, including any prerelease or build metadata.
        std::string_view string;
        /// Full Git object ID, or an empty view when unavailable.
        std::string_view commit;
        /// Abbreviated Git object ID, or an empty view when unavailable.
        std::string_view short_commit;
        /// Distance from the selected release tag, or no value when unavailable.
        std::optional<std::uint64_t> commits_since_tag;

        /// Whether Git metadata is available, including explicit packager metadata.
        bool has_git_metadata;
        /// Whether this build reports a stable release.
        bool is_release;
        /// Whether tracked files differed from the build commit, or the packager set the dirty flag.
        bool is_dirty;
    };

    /// Read the build version metadata in constant time without allocation or I/O.
    /// Concurrent calls are safe.
    /// @return A copy of the metadata whose string views have static lifetime.
    [[nodiscard]] Version version() noexcept;

    /// Read the full build version in constant time without allocation or I/O.
    /// Concurrent calls are safe.
    /// @return A view of the version string with static lifetime.
    [[nodiscard]] std::string_view version_string() noexcept;
}
