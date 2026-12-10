#include <hum/core/Time.hpp>
#include <hum/core/Version.hpp>

consteval bool has_cxx20()
{
    return true;
}

static_assert(has_cxx20());

int main()
{
    const auto version = hum::core::version();
    const auto samples = hum::core::milliseconds_to_samples(10.0, 48000.0);
    return version.string.empty() || version.string != hum::core::version_string()
        || !samples || hum::core::samples_to_seconds(*samples, 48000.0) != 0.01;
}
