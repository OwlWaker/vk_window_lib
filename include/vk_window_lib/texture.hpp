#pragma once

#include <cstdint>
#include <memory>
#include <span>

#include <vk_window_lib/graphics_device.hpp>
#include <vk_window_lib/image.hpp>

namespace vk_window_lib
{
namespace detail
{
struct TextureAccess;
}

// A shared, read-only sampling handle. Copies retain both the image and its device.
class TextureView
{
  public:
    TextureView() noexcept = default;
    bool IsValid() const noexcept;
    PixelSize GetSize() const;
    GraphicsDevice GetDevice() const noexcept;
    Image ReadPixels(PixelRegion region) const;
    Image ReadPixels() const;

  private:
    friend class GraphicsDevice;
    friend struct detail::TextureAccess;
    TextureView(GraphicsDevice device, std::shared_ptr<void> resource) noexcept;
    GraphicsDevice device_;
    std::shared_ptr<void> resource_;
};

// Shared uploaded pixels. Pending sampling commands protect them against updates.
class Texture
{
  public:
    Texture() noexcept = default;
    operator TextureView() const noexcept
    {
        return view_;
    }
    bool IsValid() const noexcept
    {
        return view_.IsValid();
    }
    explicit operator bool() const noexcept
    {
        return IsValid();
    }
    PixelSize GetSize() const
    {
        return view_.GetSize();
    }
    GraphicsDevice GetDevice() const noexcept
    {
        return view_.GetDevice();
    }
    Image ReadPixels(PixelRegion region) const
    {
        return view_.ReadPixels(region);
    }
    Image ReadPixels() const
    {
        return view_.ReadPixels();
    }
    void Reset() noexcept
    {
        view_ = {};
    }
    void Update(PixelRegion region, std::span<const std::uint8_t> rgba8);

  private:
    friend class GraphicsDevice;
    explicit Texture(const TextureView& view) noexcept : view_(view) {}
    TextureView view_;
};

// Shared render target. Rendering replaces its contents on successful submission.
class RenderTexture
{
  public:
    RenderTexture() noexcept = default;
    operator TextureView() const noexcept
    {
        return view_;
    }
    bool IsValid() const noexcept
    {
        return view_.IsValid();
    }
    explicit operator bool() const noexcept
    {
        return IsValid();
    }
    PixelSize GetSize() const
    {
        return view_.GetSize();
    }
    GraphicsDevice GetDevice() const noexcept
    {
        return view_.GetDevice();
    }
    Image ReadPixels(PixelRegion region) const
    {
        return view_.ReadPixels(region);
    }
    Image ReadPixels() const
    {
        return view_.ReadPixels();
    }
    void Reset() noexcept
    {
        view_ = {};
    }

  private:
    friend class GraphicsDevice;
    explicit RenderTexture(const TextureView& view) noexcept : view_(view) {}
    TextureView view_;
};
}
