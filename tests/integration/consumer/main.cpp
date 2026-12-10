#include <hum/core/Version.hpp>

consteval bool has_cxx20()
{
    return true;
}

static_assert(has_cxx20());

int main()
{
    const auto version = hum::core::version();
    return version.string.empty() || version.string != hum::core::version_string();
}
