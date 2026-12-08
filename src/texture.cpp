#include <algorithm>
#include <chrono>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <future>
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

bool GraphicsDevice::CanUse(const Texture& texture) const noexcept
{
    return IsUsable() && texture.IsValid() && IsSameDevice(texture.GetDevice());
}

Texture GraphicsDevice::LoadTexture(std::string_view path, bool generate_mipmaps) const
{
    if (!shared_) throw StateError("GraphicsDevice is not valid");

    RequireMainThread();

    if (!IsUsable()) throw DeviceUnavailableError("GraphicsDevice is not usable");

    const DecodedImage image = LoadImageFile(path);
    return CreateTexture(image.size, image.rgba8, generate_mipmaps);
}

Texture GraphicsDevice::CreateTexture(PixelSize size, std::span<const std::uint8_t> rgba8, bool generate_mipmaps) const
{
    const auto resources = detail::DeviceAccess::Get(*this);

    if (!resources) throw StateError("GraphicsDevice is not valid");

    RequireMainThread();

    if (!IsUsable()) throw DeviceUnavailableError("GraphicsDevice is not usable");

    return Texture(*this, resources->CreateTexture(size, rgba8, generate_mipmaps));
}

Texture GraphicsDevice::CreateRenderTexture(PixelSize size) const
{
    const auto resources = detail::DeviceAccess::Get(*this);

    if (!resources) throw StateError("CreateRenderTexture requires a valid graphics device");

    RequireMainThread();

    if (!IsUsable()) throw DeviceUnavailableError("CreateRenderTexture requires a usable graphics device");

    return Texture(*this, resources->CreateRenderTexture(size));
}

Texture::Texture(GraphicsDevice device, std::shared_ptr<void> resource) noexcept : device_(std::move(device)), resource_(std::move(resource)) {}

bool Texture::IsValid() const noexcept
{
    return resource_ != nullptr;
}

GraphicsDevice Texture::GetDevice() const noexcept
{
    return device_;
}

PixelSize Texture::GetSize() const
{
    const auto resource = detail::TextureAccess::GetResource(*this);

    if (!resource) return {};

    return resource->size;
}

void Texture::Update(PixelRegion region, std::span<const std::uint8_t> rgba8)
{
    const auto resource = detail::TextureAccess::GetResource(*this);
    const auto resources = detail::DeviceAccess::Get(device_);

    if (!resource || !resources) throw TextureUsageError("Texture::Update requires a valid texture");

    detail::DeviceAccess::RequireMainThread(device_);
    resources->UpdateTexture(resource, region, rgba8);
}

void Texture::Reset() noexcept
{
    resource_.reset();
    device_ = GraphicsDevice{};
}

struct Texture::LoadTask::Impl
{
    explicit Impl(std::string path, bool generate_mipmaps)
        : future(std::async(std::launch::async, [path = std::move(path)] { return LoadImageFile(path); })), generate_mipmaps(generate_mipmaps)
    {
    }

    std::future<DecodedImage> future;
    bool generate_mipmaps;
};

Texture::LoadTask::LoadTask() noexcept = default;
Texture::LoadTask::~LoadTask() = default;
Texture::LoadTask::LoadTask(LoadTask&& other) noexcept = default;
Texture::LoadTask& Texture::LoadTask::operator=(LoadTask&& other) noexcept = default;

Texture::LoadTask::LoadTask(std::unique_ptr<Impl> impl) noexcept : impl_(std::move(impl)) {}

Texture::LoadTask Texture::LoadTask::Start(std::string path, bool generate_mipmaps)
{
    return LoadTask(std::make_unique<Impl>(std::move(path), generate_mipmaps));
}

bool Texture::LoadTask::IsValid() const noexcept
{
    return impl_ && impl_->future.valid();
}

bool Texture::LoadTask::IsReady() const
{
    if (!IsValid()) throw StateError("Texture::LoadTask is not valid");

    return impl_->future.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

Texture Texture::LoadTask::Wait(const GraphicsDevice& device)
{
    if (!IsValid()) throw StateError("Texture::LoadTask is not valid");

    if (!device.IsValid()) throw StateError("Texture::LoadTask requires a valid graphics device");

    detail::DeviceAccess::RequireMainThread(device);

    if (!device.IsUsable()) throw DeviceUnavailableError("Texture::LoadTask requires a usable graphics device");

    DecodedImage image = impl_->future.get();
    return device.CreateTexture(image.size, image.rgba8, impl_->generate_mipmaps);
}

std::optional<Texture> Texture::LoadTask::TryTake(const GraphicsDevice& device)
{
    if (!IsReady()) return std::nullopt;

    return Wait(device);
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

std::shared_ptr<VulkanTexture> TextureAccess::GetResource(const Texture& texture)
{
    return std::static_pointer_cast<VulkanTexture>(texture.resource_);
}
}
