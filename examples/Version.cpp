#include <hum/core/Version.hpp>

#include <iostream>

int main()
{
    const auto info = hum::core::version();
    if (info.string.empty() || info.string != hum::core::version_string())
    {
        return 1;
    }

    std::cout << "Hum " << info.string << '\n';
}
