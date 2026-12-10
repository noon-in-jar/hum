#pragma once

#include <hum/dsp/Constants.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace hum::dsp
{
    /// Return one coefficient of a symmetric Hann window.
    /// Index zero of a length-one window returns 1. An out-of-range index returns quiet NaN.
    template<std::floating_point T = double>
    [[nodiscard]] T hann_window(std::size_t index, std::size_t length) noexcept
    {
        if (index >= length)
            return std::numeric_limits<T>::quiet_NaN();
        if (length == 1)
            return T{1};

        const std::size_t last = length - 1;
        const std::size_t distance = std::min(index, last - index);
        const T sine = std::sin(pi<T> * (static_cast<T>(distance) / static_cast<T>(last)));
        return sine * sine;
    }

    /// Return one coefficient of a symmetric Hamming window.
    /// Index zero of a length-one window returns 1. An out-of-range index returns quiet NaN.
    template<std::floating_point T = double>
    [[nodiscard]] T hamming_window(std::size_t index, std::size_t length) noexcept
    {
        const T hann = hann_window<T>(index, length);
        return (T{2} + T{23} * hann) / T{25};
    }

    /// Return one coefficient of a symmetric Blackman window with alpha = 0.16.
    /// Index zero of a length-one window returns 1. An out-of-range index returns quiet NaN.
    template<std::floating_point T = double>
    [[nodiscard]] T blackman_window(std::size_t index, std::size_t length) noexcept
    {
        const T hann = hann_window<T>(index, length);
        return hann * ((T{9} + T{16} * hann) / T{25});
    }
}
