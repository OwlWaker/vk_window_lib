#pragma once

#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

#include <vk_window_lib/image.hpp>

namespace vk_window_lib
{
// Decoders return straight sRGB RGBA8 in storage order. The common layer applies EXIF orientation once.
struct DecodedImage
{
    Image image;
    int orientation = 1;
};

// Check dimensions before native decoders allocate or narrow the byte count.
std::size_t CheckedImageByteCount(std::size_t width, std::size_t height);
DecodedImage LoadNativeImage(std::string_view path);
DecodedImage DecodeNativeImage(std::span<const std::uint8_t> encoded);
std::vector<std::uint8_t> EncodeNativePng(const Image& image);
// Open exclusively in binary mode and preserve errno for retry on a name collision.
std::FILE* OpenNativePngOutput(const std::filesystem::path& path);
}
