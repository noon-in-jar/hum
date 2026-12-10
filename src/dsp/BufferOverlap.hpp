#pragma once

#include <functional>
#include <span>

namespace hum::dsp::detail
{
    template<typename T>
    [[nodiscard]] bool buffers_overlap(std::span<const T> input, std::span<T> output) noexcept
    {
        if (input.empty() || output.empty())
            return false;

        const std::less<const T*> before;
        return before(input.data(), output.data() + output.size())
            && before(output.data(), input.data() + input.size());
    }
}
