#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
class Texture;

namespace detail
{
struct DeviceAccess;
}

// Shared-ownership graphics device handle. The device is created by the first window and can later be passed explicitly to other windows or used to
// create textures.
class GraphicsDevice
{
  public:
    // Availability status of a shared device handle.
    enum class Status
    {
        // Empty handle, initialization not finished, or resources no longer usable.
        Unavailable,
        // The device, shared pipelines, and upload context can submit work.
        Ready,
        // The device reported loss; old textures and windows cannot migrate to a new device.
        Lost
    };

    // Constructs an empty device handle with IsValid false.
    GraphicsDevice() noexcept = default;

    // Queries whether the handle references device resources.
    bool IsValid() const noexcept;
    // Queries whether the device and shared pipelines can still submit work.
    bool IsUsable() const noexcept;
    // Queries the device status; Lost means old windows must be destroyed and a new device created.
    Status GetStatus() const noexcept;
    // Returns the device identity generation; an empty handle returns 0.
    std::uint64_t GetGeneration() const noexcept;
    // Determines whether two handles reference the same device.
    bool IsSameDevice(const GraphicsDevice& other) const noexcept;
    // Determines whether this device is usable and the texture was created by the same device.
    bool CanUse(const Texture& texture) const noexcept;

    // Creates an RGBA8 sRGB texture on the device and submits a pixel upload.
    Texture CreateTexture(PixelSize size, std::span<const std::uint8_t> rgba8, bool generate_mipmaps = false) const;
    // Decodes an image file and creates a texture on the device.
    Texture LoadTexture(std::string_view path, bool generate_mipmaps = false) const;

  private:
    friend struct detail::DeviceAccess;

    // Constructs a device handle from an internal shared backend object.
    explicit GraphicsDevice(std::shared_ptr<void> shared) noexcept;
    // Rejects work from threads other than the device owner.
    void RequireMainThread() const;

    std::shared_ptr<void> shared_;
};
}
