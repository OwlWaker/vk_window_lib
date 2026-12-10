#pragma once

#include <cstdint>
#include <future>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
// Editable, tightly packed, top-left-origin straight sRGB RGBA8 pixels.
struct Image
{
    class LoadTask;

    PixelSize size{};
    std::vector<std::uint8_t> rgba8;

    static Image Load(std::string_view path);
    static LoadTask LoadAsync(std::string path);
    static Image Decode(std::span<const std::uint8_t> encoded);
    Image Crop(PixelRegion region) const;
    Image ResizeNearest(PixelSize destination) const;
    std::vector<std::uint8_t> EncodePng() const;
    void SavePng(std::string_view path) const;
};

// One-shot background CPU decode. Releasing a running task can wait for its worker.
class Image::LoadTask
{
  public:
    LoadTask() noexcept = default;
    bool IsValid() const noexcept;
    bool IsReady() const;
    Image Wait();
    std::optional<Image> TryTake();

  private:
    friend struct Image;
    explicit LoadTask(std::future<Image> result) noexcept;
    std::future<Image> result_;
};
}
