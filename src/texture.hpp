#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
struct DecodedImage
{
    // Pixel dimensions of the image.
    PixelSize size;
    // Straight-alpha RGBA8 pixels with the origin at the top-left.
    std::vector<std::uint8_t> rgba8;
};

void ApplyImageOrientation(std::vector<std::uint8_t>& pixels, std::size_t& width, std::size_t& height, int orientation);
DecodedImage LoadImageFile(std::string_view path);

class GraphicsDevice;
struct VulkanSharedResources;

namespace detail
{
// Bridges the public GraphicsDevice handle to its private backend resources.
struct DeviceAccess
{
    static GraphicsDevice Make(std::shared_ptr<VulkanSharedResources> resources);
    static std::shared_ptr<VulkanSharedResources> Get(const GraphicsDevice& device);
    static void RequireMainThread(const GraphicsDevice& device);
};
}

class Texture;
struct VulkanTexture;

namespace detail
{
// Bridges the public Texture handle to its private backend resource.
struct TextureAccess
{
    static std::shared_ptr<VulkanTexture> GetResource(const Texture& texture);
};
}
}
