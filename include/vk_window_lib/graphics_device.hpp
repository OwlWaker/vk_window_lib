#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
class Shader;
class Texture;
class TextureView;
class RenderTexture;
struct Image;
class Renderer;
struct VulkanShader;

namespace detail
{
struct DeviceAccess;
}

// Shared-ownership graphics device handle. The device is created by the first window and can later be passed explicitly to other windows or used to
// create textures.
class GraphicsDevice
{
  public:
    // Cumulative uploads across all windows and textures on this device.
    struct UploadStats
    {
        // Staged texture and glyph bytes, including alignment padding.
        std::uint64_t texture_upload_bytes = 0;
        // Upload batches submitted to the device queue.
        std::uint64_t upload_submissions = 0;
        // Milliseconds spent waiting for upload fences.
        double upload_wait_ms = 0;
    };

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
    // Reads cumulative upload counters on the device's owning thread. An empty handle raises StateError.
    UploadStats GetUploadStats() const;
    // Returns the device identity generation; an empty handle returns 0.
    std::uint64_t GetGeneration() const noexcept;
    // Determines whether two handles reference the same device.
    bool IsSameDevice(const GraphicsDevice& other) const noexcept;
    // Checks resource ownership and sampling readiness on the device thread.
    bool CanSample(const TextureView& texture) const;

    Texture CreateTexture(const Image& image, bool generate_mipmaps = false) const;
    // Submits straight sRGB RGBA8 pixels for premultiplied linear sampling and retains the original bytes for readback.
    Texture CreateTexture(PixelSize size, std::span<const std::uint8_t> rgba8, bool generate_mipmaps = false) const;
    // Creates a single-level drawing target in physical pixels. Submit its first frame before sampling it.
    RenderTexture CreateRenderTexture(PixelSize size) const;
    // Compiles GLSL shade() and optional vertex() functions for DrawShader on this device.
    Shader CreateShader(std::string_view fragment, std::string_view vertex = {}) const;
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

// A copyable handle to a compiled 2D graphics pipeline on one graphics device.
class Shader
{
  public:
    static constexpr std::size_t max_sources = 4;

    // Four GLSL vec4 values, copied into each draw command.
    typedef std::array<std::array<float, 4>, 4> Parameters;

    Shader() noexcept = default;
    bool IsValid() const noexcept
    {
        return resource_ != nullptr;
    }

    // Returns the creating device by value. An empty shader returns an empty device.
    GraphicsDevice GetDevice() const noexcept;

  private:
    friend class GraphicsDevice;
    friend class Renderer;
    std::shared_ptr<VulkanShader> resource_;
};
}
