#pragma once

#include <cmath>

namespace vk_window_lib
{
// Decodes an sRGB channel to a linear value; the color's opacity is kept separately.
inline float ToLinearChannel(float value)
{
    if (value <= 0.04045f) return value / 12.92f;

    return std::pow((value + 0.055f) / 1.055f, 2.4f);
}
}
