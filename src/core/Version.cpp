#include <hum/core/Version.hpp>

#include "VersionConfig.hpp"

namespace hum::core
{
    Version version() noexcept
    {
        return detail::build_version;
    }

    std::string_view version_string() noexcept
    {
        return detail::build_version.string;
    }
}
