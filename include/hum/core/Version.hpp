#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace hum::core
{
    struct Version
    {
        std::uint32_t major;
        std::uint32_t minor;
        std::uint32_t patch;

        std::string_view string;
        std::string_view commit;
        std::string_view short_commit;
        std::optional<std::uint64_t> commits_since_tag;

        bool has_git_metadata;
        bool is_release;
        bool is_dirty;
    };

    // Both functions are thread-safe. Returned string views have static lifetime.
    [[nodiscard]] Version version() noexcept;
    [[nodiscard]] std::string_view version_string() noexcept;
}
