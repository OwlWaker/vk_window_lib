#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <utility>

#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/image.hpp>

#include "geometry.hpp"
#include "platform/image.hpp"

namespace vk_window_lib
{
std::size_t CheckedImageByteCount(std::size_t width, std::size_t height)
{
    if (!width || !height || width > static_cast<std::size_t>(std::numeric_limits<int>::max()) / 4 / height)
    {
        throw ImageFormatError("Image dimensions exceed the supported RGBA8 size");
    }
    return width * height * 4;
}

static std::size_t PixelBytes(PixelSize size)
{
    return CheckedImageByteCount(static_cast<std::size_t>(size.width), static_cast<std::size_t>(size.height));
}

static void RequirePixels(const Image& image)
{
    if (PixelBytes(image.size) != image.rgba8.size()) throw ImageFormatError("Image dimensions do not match the RGBA8 data");
}

static Image FinishDecoding(DecodedImage decoded)
{
    Image& image = decoded.image;
    const int orientation = decoded.orientation;
    RequirePixels(image);
    std::vector<std::uint8_t>& pixels = image.rgba8;
    const std::size_t width = static_cast<std::size_t>(image.size.width);
    const std::size_t height = static_cast<std::size_t>(image.size.height);
    if (orientation < 2 || orientation > 8) return std::move(image);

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
    return {{static_cast<int>(destination_width), static_cast<int>(destination_height)}, std::move(rotated)};
}

Image Image::Load(std::string_view path)
{
    if (path.empty() || path.find('\0') != path.npos) throw ArgumentError("Image path must not be empty or contain NUL");

    return FinishDecoding(LoadNativeImage(path));
}

Image Image::Decode(std::span<const std::uint8_t> encoded)
{
    if (encoded.empty()) throw ArgumentError("Invalid encoded image size");

    return FinishDecoding(DecodeNativeImage(encoded));
}

Image Image::Crop(PixelRegion region) const
{
    RequirePixels(*this);

    if (!PixelRegionFits(region, size)) throw ArgumentError("Crop region exceeds the image");

    Image result{{region.width, region.height}, {}};
    result.rgba8.resize(PixelBytes(result.size));
    const std::size_t row_bytes = std::size_t(region.width) * 4;
    for (int row = 0; row < region.height; ++row)
    {
        const std::size_t offset = (std::size_t(row + region.y) * size.width + region.x) * 4;
        std::copy_n(rgba8.data() + offset, row_bytes, result.rgba8.data() + std::size_t(row) * row_bytes);
    }
    return result;
}

Image Image::ResizeNearest(PixelSize destination) const
{
    RequirePixels(*this);
    Image result{destination, {}};
    result.rgba8.resize(PixelBytes(destination));
    for (int y = 0; y < destination.height; ++y)
    {
        const long long source_y = (2LL * y + 1) * size.height / (2LL * destination.height);
        for (int x = 0; x < destination.width; ++x)
        {
            const long long source_x = (2LL * x + 1) * size.width / (2LL * destination.width);
            const long long offset = (source_y * size.width + source_x) * 4;
            std::copy_n(rgba8.data() + offset, 4, result.rgba8.data() + (std::size_t(y) * destination.width + x) * 4);
        }
    }
    return result;
}

std::vector<std::uint8_t> Image::EncodePng() const
{
    RequirePixels(*this);
    return EncodeNativePng(*this);
}

void Image::SavePng(std::string_view path) const
{
    if (path.empty() || path.find('\0') != path.npos) throw ArgumentError("Invalid PNG output path");

    const std::vector<std::uint8_t> encoded = EncodePng();
    std::filesystem::path destination;
    try
    {
        destination = std::filesystem::path(std::u8string(path.begin(), path.end()));
    }
    catch (const std::filesystem::filesystem_error&)
    {
        throw ImageOpenError("Invalid PNG output path");
    }

    std::random_device random;
    std::filesystem::path temporary;
    std::unique_ptr<std::FILE, decltype(&std::fclose)> file(nullptr, std::fclose);
    for (int attempt = 0; attempt < 16 && !file; ++attempt)
    {
        temporary = destination.parent_path() / (".vk-window-" + std::to_string(random()) + ".tmp");

        if (temporary == destination) continue;

        file.reset(OpenNativePngOutput(temporary));
        if (!file && errno != EEXIST) throw ImageOpenError("Cannot open PNG output");
    }

    if (!file) throw ImageOpenError("Cannot reserve a temporary PNG file");

    // Replace the destination only after all bytes have reached a closed file.
    const bool written = std::fwrite(encoded.data(), 1, encoded.size(), file.get()) == encoded.size();
    const bool closed = std::fclose(file.release()) == 0;
    std::error_code error;

    if (written && closed) std::filesystem::rename(temporary, destination, error);

    if (!written || !closed || error)
    {
        std::filesystem::remove(temporary, error);
        throw ImageError("Cannot finish writing the PNG output");
    }
}

Image::LoadTask::LoadTask(std::future<Image> result) noexcept : result_(std::move(result)) {}

Image::LoadTask Image::LoadAsync(std::string path)
{
    return LoadTask(std::async(std::launch::async, [path = std::move(path)] { return Image::Load(path); }));
}

bool Image::LoadTask::IsValid() const noexcept
{
    return result_.valid();
}

bool Image::LoadTask::IsReady() const
{
    if (!IsValid()) throw StateError("The image load task is empty or consumed");

    return result_.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

Image Image::LoadTask::Wait()
{
    if (!IsValid()) throw StateError("The image load task is empty or consumed");

    return result_.get();
}

std::optional<Image> Image::LoadTask::TryTake()
{
    if (!IsReady()) return std::nullopt;

    return Wait();
}
}
