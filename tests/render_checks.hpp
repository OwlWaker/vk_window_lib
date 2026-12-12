#pragma once

#include <array>
#include <cmath>
#include <string>

#include <vk_window_lib/window.hpp>

#include "check.hpp"

namespace test
{
using namespace vk_window_lib;

using Pixel = std::array<int, 4>;
inline constexpr Pixel red{255, 0, 0, 255};
inline constexpr Pixel half_red{255, 0, 0, 128};

inline void CheckPixel(const Image& image, int x, int y, Pixel expected, const char* what)
{
    const std::size_t offset = 4 * static_cast<std::size_t>(y * image.size.width + x);
    for (std::size_t i = 0; i < 4; ++i)
    {
        const int actual = image.rgba8.at(offset + i);
        if (std::abs(actual - expected[i]) > 1)
        {
            throw std::runtime_error(std::string(what) + " at (" + std::to_string(x) + ", " + std::to_string(y) + "), channel " + std::to_string(i) +
                                     " expected " + std::to_string(expected[i]) + ", got " + std::to_string(actual));
        }
    }
}

template <class Draw> void Render(Canvas& canvas, const RenderTexture& target, Draw draw)
{
    CheckTest(canvas.Render(target, draw) == FrameResult::Submitted, "Offscreen frame was not submitted");
}
}
