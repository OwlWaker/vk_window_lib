#include <algorithm>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/graphics_device.hpp>
#include <vk_window_lib/texture.hpp>
#include <vk_window_lib/types.hpp>

#include "geometry.hpp"
#include "texture.hpp"
#include "vulkan/device.hpp"
#include "vulkan/image.hpp"
#include "vulkan/resources.hpp"

namespace vk_window_lib
{
GraphicsDevice::GraphicsDevice(std::shared_ptr<void> shared) noexcept : shared_(std::move(shared)) {}

bool GraphicsDevice::IsValid() const noexcept
{
    return shared_ != nullptr;
}

bool GraphicsDevice::IsUsable() const noexcept
{
    return GetStatus() == GraphicsDevice::Status::Ready;
}

GraphicsDevice::Status GraphicsDevice::GetStatus() const noexcept
{
    const std::shared_ptr<VulkanSharedResources> resources = detail::DeviceAccess::Get(*this);

    if (!resources) return GraphicsDevice::Status::Unavailable;

    return resources->GetStatus();
}

GraphicsDevice::UploadStats GraphicsDevice::GetUploadStats() const
{
    const std::shared_ptr<VulkanSharedResources> resources = detail::DeviceAccess::Get(*this);

    if (!resources) throw StateError("GetUploadStats requires a valid graphics device");

    resources->device_resources->RequireMainThread("GetUploadStats");
    return resources->uploads.GetStats();
}

std::uint64_t GraphicsDevice::GetGeneration() const noexcept
{
    const std::shared_ptr<VulkanSharedResources> resources = detail::DeviceAccess::Get(*this);

    if (!resources) return 0;

    return resources->generation;
}

void GraphicsDevice::RequireMainThread() const
{
    detail::DeviceAccess::RequireMainThread(*this);
}

bool GraphicsDevice::IsSameDevice(const GraphicsDevice& other) const noexcept
{
    return shared_ && shared_ == other.shared_;
}

bool GraphicsDevice::CanSample(const TextureView& texture) const
{
    RequireMainThread();

    if (!IsUsable() || !IsSameDevice(texture.GetDevice())) return false;

    const std::shared_ptr<VulkanTexture> resource = detail::TextureAccess::GetResource(texture);
    return resource && resource->CanSample();
}

Texture GraphicsDevice::LoadTexture(std::string_view path, bool generate_mipmaps) const
{
    return LoadTexture(path, generate_mipmaps, TextureReadback::Exact);
}

Texture GraphicsDevice::LoadTexture(std::string_view path, bool generate_mipmaps, TextureReadback readback) const
{
    if (!shared_) throw StateError("GraphicsDevice is not valid");

    RequireMainThread();

    if (!IsUsable()) throw DeviceUnavailableError("GraphicsDevice is not usable");

    const Image image = Image::Load(path);
    return CreateTexture(image, generate_mipmaps, readback);
}

Texture GraphicsDevice::CreateTexture(const Image& image, bool generate_mipmaps) const
{
    return CreateTexture(image, generate_mipmaps, TextureReadback::Exact);
}

Texture GraphicsDevice::CreateTexture(const Image& image, bool generate_mipmaps, TextureReadback readback) const
{
    return CreateTexture(image.size, image.rgba8, generate_mipmaps, readback);
}

Texture GraphicsDevice::CreateTexture(PixelSize size, std::span<const std::uint8_t> rgba8, bool generate_mipmaps) const
{
    return CreateTexture(size, rgba8, generate_mipmaps, TextureReadback::Exact);
}

Texture GraphicsDevice::CreateTexture(PixelSize size, std::span<const std::uint8_t> rgba8, bool generate_mipmaps, TextureReadback readback) const
{
    const std::shared_ptr<VulkanSharedResources> resources = detail::DeviceAccess::Get(*this);

    if (!resources) throw StateError("GraphicsDevice is not valid");

    RequireMainThread();

    if (!IsUsable()) throw DeviceUnavailableError("GraphicsDevice is not usable");

    return Texture(TextureView(*this, resources->CreateTexture(size, rgba8, generate_mipmaps, readback)));
}

RenderTexture GraphicsDevice::CreateRenderTexture(PixelSize size) const
{
    const std::shared_ptr<VulkanSharedResources> resources = detail::DeviceAccess::Get(*this);

    if (!resources) throw StateError("CreateRenderTexture requires a valid graphics device");

    RequireMainThread();

    if (!IsUsable()) throw DeviceUnavailableError("CreateRenderTexture requires a usable graphics device");

    return RenderTexture(TextureView(*this, resources->CreateRenderTexture(size)));
}

TextureView::TextureView(GraphicsDevice device, std::shared_ptr<void> resource) noexcept : device_(std::move(device)), resource_(std::move(resource))
{
}

bool TextureView::IsValid() const noexcept
{
    return resource_ != nullptr;
}

GraphicsDevice TextureView::GetDevice() const noexcept
{
    return device_;
}

PixelSize TextureView::GetSize() const
{
    const std::shared_ptr<VulkanTexture> resource = detail::TextureAccess::GetResource(*this);

    if (!resource) return {};

    return resource->size;
}

void Texture::Update(PixelRegion region, std::span<const std::uint8_t> rgba8)
{
    const std::shared_ptr<VulkanTexture> resource = detail::TextureAccess::GetResource(view_);
    const std::shared_ptr<VulkanSharedResources> resources = detail::DeviceAccess::Get(GetDevice());

    if (!resource || !resources) throw StateError("Texture::Update requires a valid texture");

    detail::DeviceAccess::RequireMainThread(GetDevice());
    resources->UpdateTexture(resource, region, rgba8);
}

Image TextureView::ReadPixels(PixelRegion region) const
{
    const std::shared_ptr<VulkanTexture> texture = detail::TextureAccess::GetResource(*this);

    if (!texture) throw StateError("ReadPixels requires a valid texture");

    detail::DeviceAccess::RequireMainThread(device_);

    if (!device_.IsUsable()) throw DeviceUnavailableError("ReadPixels requires a usable graphics device");

    if (!PixelRegionFits(region, texture->size)) throw ArgumentError("Readback region exceeds the texture");

    if (!texture->CanSample())
    {
        throw StateError("Submit the texture before reading its pixels");
    }

    if (!texture->source.rgba8.empty()) return texture->source.Crop(region);

    try
    {
        return {{region.width, region.height}, ReadImagePixels(*texture->device_owner, texture->attachment.image, texture->layout, region)};
    }
    catch (const VulkanError& error)
    {
        texture->device_owner->ObserveResult(static_cast<VkResult>(error.GetResult()));
        throw;
    }
}

Image TextureView::ReadPixels() const
{
    const PixelSize size = GetSize();
    return ReadPixels({0, 0, size.width, size.height});
}

}

namespace vk_window_lib::detail
{
GraphicsDevice DeviceAccess::Make(std::shared_ptr<VulkanSharedResources> resources)
{
    return GraphicsDevice(std::shared_ptr<void>(std::move(resources)));
}

std::shared_ptr<VulkanSharedResources> DeviceAccess::Get(const GraphicsDevice& device)
{
    return std::static_pointer_cast<VulkanSharedResources>(device.shared_);
}

void DeviceAccess::RequireMainThread(const GraphicsDevice& device)
{
    if (std::shared_ptr<VulkanSharedResources> resources = Get(device)) resources->device_resources->RequireMainThread("GraphicsDevice");
}

std::shared_ptr<VulkanTexture> TextureAccess::GetResource(const TextureView& texture)
{
    return std::static_pointer_cast<VulkanTexture>(texture.resource_);
}
}
