#include <hum/core/Version.hpp>

#include <iostream>
#include <string_view>

int main(int argc, char *argv[])
{
    if (argc == 2 && std::string_view{argv[1]} == "--version")
    {
        std::cout << hum::core::version_string() << '\n';
        return std::cout ? 0 : 1;
    }

    std::cerr << "Usage: hum --version\n";
    return 1;
}
