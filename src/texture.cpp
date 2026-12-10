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
void ApplyImageOrientation(std::vector<std::uint8_t>& pixels, std::size_t& width, std::size_t& height, int orientation)
{
    if (orientation < 2 || orientation > 8) return;

    const bool swaps_axes = orientation >= 5;
    std::size_t destination_width = width;
    std::size_t destination_height = height;

    if (swaps_axes)
    {
        destination_width = height;
        destination_height = width;
    }
    std::vector<std::uint8_t> rotated(pixels.size());

    for (std::size_t y = 0; y < destination_height; ++y)
    {
        for (std::size_t x = 0; x < destination_width; ++x)
        {
            std::size_t source_x = x;
            std::size_t source_y = y;

            switch (orientation)
            {
            case 2: source_x = width - 1 - x; break;
            case 3:
                source_x = width - 1 - x;
                source_y = height - 1 - y;
                break;
            case 4: source_y = height - 1 - y; break;
            case 5:
                source_x = y;
                source_y = x;
                break;
            case 6:
                source_x = y;
                source_y = height - 1 - x;
                break;
            case 7:
                source_x = width - 1 - y;
                source_y = height - 1 - x;
                break;
            case 8:
                source_x = width - 1 - y;
                source_y = x;
                break;
            default: break;
            }

            const std::size_t destination_index = (y * destination_width + x) * 4;
            const std::size_t source_index = (source_y * width + source_x) * 4;

            std::copy_n(pixels.begin() + static_cast<std::ptrdiff_t>(source_index), 4,
                        rotated.begin() + static_cast<std::ptrdiff_t>(destination_index));
        }
    }
    pixels = std::move(rotated);
    width = destination_width;
    height = destination_height;
}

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
    const auto resources = detail::DeviceAccess::Get(*this);

    if (!resources) return GraphicsDevice::Status::Unavailable;

    return resources->GetStatus();
}

GraphicsDevice::UploadStats GraphicsDevice::GetUploadStats() const
{
    const auto resources = detail::DeviceAccess::Get(*this);

    if (!resources) throw StateError("GetUploadStats requires a valid graphics device");

    resources->device_resources->RequireMainThread("GetUploadStats");
    return resources->uploads.GetStats();
}

std::uint64_t GraphicsDevice::GetGeneration() const noexcept
{
    const auto resources = detail::DeviceAccess::Get(*this);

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

    const auto resource = detail::TextureAccess::GetResource(texture);
    return resource && resource->CanSample();
}

Texture GraphicsDevice::LoadTexture(std::string_view path, bool generate_mipmaps) const
{
    if (!shared_) throw StateError("GraphicsDevice is not valid");

    RequireMainThread();

    if (!IsUsable()) throw DeviceUnavailableError("GraphicsDevice is not usable");

    const Image image = Image::Load(path);
    return CreateTexture(image, generate_mipmaps);
}

Texture GraphicsDevice::CreateTexture(const Image& image, bool generate_mipmaps) const
{
    return CreateTexture(image.size, image.rgba8, generate_mipmaps);
}

Texture GraphicsDevice::CreateTexture(PixelSize size, std::span<const std::uint8_t> rgba8, bool generate_mipmaps) const
{
    const auto resources = detail::DeviceAccess::Get(*this);

    if (!resources) throw StateError("GraphicsDevice is not valid");

    RequireMainThread();

    if (!IsUsable()) throw DeviceUnavailableError("GraphicsDevice is not usable");

    return Texture(TextureView(*this, resources->CreateTexture(size, rgba8, generate_mipmaps)));
}

RenderTexture GraphicsDevice::CreateRenderTexture(PixelSize size) const
{
    const auto resources = detail::DeviceAccess::Get(*this);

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
    const auto resource = detail::TextureAccess::GetResource(*this);

    if (!resource) return {};

    return resource->size;
}

void Texture::Update(PixelRegion region, std::span<const std::uint8_t> rgba8)
{
    const auto resource = detail::TextureAccess::GetResource(view_);
    const auto resources = detail::DeviceAccess::Get(GetDevice());

    if (!resource || !resources) throw StateError("Texture::Update requires a valid texture");

    detail::DeviceAccess::RequireMainThread(GetDevice());
    resources->UpdateTexture(resource, region, rgba8);
}

Image TextureView::ReadPixels(PixelRegion region) const
{
    const auto texture = detail::TextureAccess::GetResource(*this);

    if (!texture) throw StateError("ReadPixels requires a valid texture");

    detail::DeviceAccess::RequireMainThread(device_);

    if (!device_.IsUsable()) throw DeviceUnavailableError("ReadPixels requires a usable graphics device");

    if (!PixelRegionFits(region, texture->size)) throw ArgumentError("Readback region exceeds the texture");

    if (!texture->CanSample())
    {
        throw StateError("Submit the texture before reading its pixels");
    }

    try
    {
        return {{region.width, region.height},
                ReadImagePixels(*texture->device_owner, texture->attachment.image, texture->layout, texture->bytes_per_pixel, region)};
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
    if (auto resources = Get(device)) resources->device_resources->RequireMainThread("GraphicsDevice");
}

std::shared_ptr<VulkanTexture> TextureAccess::GetResource(const TextureView& texture)
{
    return std::static_pointer_cast<VulkanTexture>(texture.resource_);
}
}
