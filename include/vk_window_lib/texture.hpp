#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include <vk_window_lib/graphics_device.hpp>
#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
class GraphicsDevice;

namespace detail
{
struct TextureAccess;
}

// Shared-ownership GPU texture handle. Copies do not copy pixels; GPU resources are reclaimed when the last handle is destroyed or Reset.
class Texture
{
  public:
    class LoadTask;

    // Constructs an empty handle with IsValid false.
    Texture() noexcept = default;

    // Queries whether the handle holds drawable texture resources.
    bool IsValid() const noexcept;
    // Reads the texture's pixel size. An empty handle returns a zero size.
    PixelSize GetSize() const;
    // Reads the device that created the texture. An empty handle returns an empty device.
    const GraphicsDevice& GetDevice() const noexcept;
    // Replaces one region of the texture with RGBA8 pixels and rebuilds the mip chain when needed.
    // `region` — Target pixel region, which must lie entirely inside the texture.
    // `rgba8` — Tightly packed RGBA8 pixels with the origin at the region's top-left.
    // Throws UsageError if the texture is invalid, the region is out of bounds, or the pixel count does not match.
    // Throws Error if the upload failed.
    void Update(PixelRegion region, std::span<const std::uint8_t> rgba8);
    // Releases the reference held by this handle; the GPU texture is reclaimed when the last handle is reset or destroyed.
    void Reset() noexcept;

    // Equivalent to IsValid.
    explicit operator bool() const noexcept
    {
        return IsValid();
    }

  private:
    friend class GraphicsDevice;
    friend struct detail::TextureAccess;

    // Constructs a texture handle from a GraphicsDevice and an internal shared backend object.
    Texture(GraphicsDevice device, std::shared_ptr<void> resource) noexcept;

    GraphicsDevice device_;
    std::shared_ptr<void> resource_;
};

// One-shot task that decodes an image in the background and uploads it as a texture on the calling thread.
class Texture::LoadTask
{
  public:
    // Constructs an empty task.
    LoadTask() noexcept;
    ~LoadTask();
    LoadTask(const LoadTask&) = delete;
    LoadTask& operator=(const LoadTask&) = delete;
    // Transfers task ownership.
    LoadTask(LoadTask&& other) noexcept;
    LoadTask& operator=(LoadTask&& other) noexcept;

    // Starts decoding in the background. Pass the destination device when taking the result.
    static LoadTask Start(std::string path, bool generate_mipmaps = false);

    // Queries whether the task holds a background decode.
    bool IsValid() const noexcept;
    // Queries whether decoding has completed, without waiting or rethrowing decode exceptions.
    bool IsReady() const;
    // Waits for decoding to complete and creates the texture on the calling thread.
    // Throws Error if decoding or texture creation failed.
    Texture Wait(const GraphicsDevice& device);
    // Creates the texture if decoding has completed, otherwise returns an empty value.
    // Throws Error if decoding or texture creation failed.
    std::optional<Texture> TryTake(const GraphicsDevice& device);

  private:
    struct Impl;

    explicit LoadTask(std::unique_ptr<Impl> impl) noexcept;

    std::unique_ptr<Impl> impl_;
};
}
