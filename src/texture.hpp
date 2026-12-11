#pragma once

#include <memory>

namespace vk_window_lib
{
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

class TextureView;
struct VulkanTexture;

namespace detail
{
// Bridges the public Texture handle to its private backend resource.
struct TextureAccess
{
    static std::shared_ptr<VulkanTexture> GetResource(const TextureView& texture);
};
}
}
