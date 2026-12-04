#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
// Decoded CPU image with tightly packed RGBA8 pixels.
struct DecodedImage
{
    // Pixel dimensions of the image.
    PixelSize size;
    // Straight-alpha RGBA8 pixels with the origin at the top-left.
    std::vector<std::uint8_t> rgba8;
};

// Decodes an image file with the system ImageIO.
// Throws Error if the file cannot be read or decoded.
DecodedImage LoadImageFile(std::string_view path);
}
