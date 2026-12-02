#include <chrono>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/graphics_device.hpp>
#include <vk_window_lib/texture.hpp>

#include "texture.hpp"
#include "image.hpp"
#include "vulkan/device.hpp"
#include "vulkan/image.hpp"
#include "vulkan/resources.hpp"

namespace vk_window_lib
{
Texture::Texture(GraphicsDevice device, std::shared_ptr<void> resource) noexcept : device_(std::move(device)), resource_(std::move(resource))
{
}

bool Texture::IsValid() const noexcept
{
    return resource_ != nullptr;
}

const GraphicsDevice& Texture::GetDevice() const noexcept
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
    if (!IsValid()) return false;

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

void Texture::Reset() noexcept
{
    resource_.reset();
    device_ = GraphicsDevice{};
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
}

namespace vk_window_lib::detail
{
std::shared_ptr<VulkanTexture> TextureAccess::GetResource(const Texture& texture)
{
    return std::static_pointer_cast<VulkanTexture>(texture.resource_);
}
}
