#pragma once

#include <cstddef>
#include <string_view>

namespace hum::dsl::detail
{
    // Returns zero for an invalid leading byte or an incomplete scalar.
    inline std::size_t utf8_width(std::string_view bytes)
    {
        if (bytes.empty())
            return 0;

        const auto first = static_cast<unsigned char>(bytes.front());
        if (first < 0x80)
            return 1;
        if (first < 0xc2 || first > 0xf4)
            return 0;

        const std::size_t width = first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
        if (bytes.size() < width)
            return 0;

        const auto second = static_cast<unsigned char>(bytes[1]);
        // Exclude overlong sequences, surrogates, and values beyond U+10FFFF.
        if ((first == 0xe0 && second < 0xa0) || (first == 0xed && second >= 0xa0)
            || (first == 0xf0 && second < 0x90) || (first == 0xf4 && second >= 0x90))
            return 0;

        for (std::size_t index = 1; index < width; ++index)
            if ((static_cast<unsigned char>(bytes[index]) & 0xc0) != 0x80)
                return 0;
        return width;
    }

    inline bool line_break(char byte)
    {
        return byte == '\r' || byte == '\n';
    }
}
