#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>

namespace vk_window_lib
{
namespace detail
{
struct ErrorAccess;
}

/** @brief Common base for library errors. */
class Error : public std::runtime_error
{
  public:
    using std::runtime_error::runtime_error;

    const char* what() const noexcept override
    {
        if (cleanup_message_.empty()) return std::runtime_error::what();

        return cleanup_message_.c_str();
    }

  private:
    friend struct detail::ErrorAccess;
    std::string cleanup_message_;
};

/** @brief An invalid argument, state, or call order. */
class UsageError : public Error
{
  public:
    using Error::Error;
};

/** @brief A parameter is invalid or outside its accepted range. */
class ArgumentError : public UsageError
{
  public:
    using UsageError::UsageError;
};

/** @brief The operation is unavailable in the current object or frame state. */
class StateError : public UsageError
{
  public:
    using UsageError::UsageError;
};

/** @brief The operation requires the thread that owns the window runtime. */
class ThreadError : public UsageError
{
  public:
    using UsageError::UsageError;
};

/** @brief A font argument or glyph precondition failed. */
class FontUsageError : public UsageError
{
  public:
    using UsageError::UsageError;
};

/** @brief Font size, alignment, layout options, or atlas configuration are invalid. */
class FontConfigurationError : public FontUsageError
{
  public:
    using FontUsageError::FontUsageError;
};

/** @brief Required glyphs must be explicitly cached before drawing or measuring ink. */
class GlyphCacheMissError : public FontUsageError
{
  public:
    using FontUsageError::FontUsageError;
};

/** @brief The font cannot provide a required glyph. */
class GlyphUnavailableError : public FontUsageError
{
  public:
    using FontUsageError::FontUsageError;
};

/** @brief A texture handle, pixel range, or pixel buffer is invalid. */
class TextureUsageError : public UsageError
{
  public:
    using UsageError::UsageError;
};

/** @brief The texture belongs to a different graphics device. */
class DeviceMismatchError : public TextureUsageError
{
  public:
    using TextureUsageError::TextureUsageError;
};

/** @brief The graphics backend cannot complete an operation. */
class GraphicsError : public Error
{
  public:
    using Error::Error;
};

/** @brief The device or its configuration cannot support the requested graphics operation. */
class DeviceUnavailableError : public GraphicsError
{
  public:
    using GraphicsError::GraphicsError;
};

/** @brief The native surface or its presentation capabilities are unavailable. */
class SurfaceError : public GraphicsError
{
  public:
    using GraphicsError::GraphicsError;
};

/** @brief The shared upload context cannot continue after a failed operation. */
class UploadError : public GraphicsError
{
  public:
    using GraphicsError::GraphicsError;
};

/** @brief The graphics backend cannot allocate compatible memory. */
class GraphicsMemoryError : public GraphicsError
{
  public:
    using GraphicsError::GraphicsError;
};

/** @brief The platform font engine or glyph atlas cannot complete an operation. */
class FontError : public Error
{
  public:
    using Error::Error;
};

/** @brief The font source or one of its font instances could not be loaded. */
class FontLoadError : public FontError
{
  public:
    using FontError::FontError;
};

/** @brief The platform could not shape a text run. */
class FontLayoutError : public FontError
{
  public:
    using FontError::FontError;
};

/** @brief The glyph bitmap could not be rasterized. */
class FontRasterizationError : public FontError
{
  public:
    using FontError::FontError;
};

/** @brief The requested glyphs exceed the configured atlas budget. */
class FontCapacityError : public FontError
{
  public:
    using FontError::FontError;
};

/** @brief The source image could not be read or decoded. */
class ImageError : public Error
{
  public:
    using Error::Error;
};

/** @brief The image source could not be opened. */
class ImageOpenError : public ImageError
{
  public:
    using ImageError::ImageError;
};

/** @brief The image data could not be decoded or converted. */
class ImageDecodeError : public ImageError
{
  public:
    using ImageError::ImageError;
};

/** @brief The decoded image cannot be represented with supported dimensions. */
class ImageFormatError : public ImageError
{
  public:
    using ImageError::ImageError;
};

/** @brief Native window operation failed. A zero code means GLFW supplied no result. */
class WindowError : public Error
{
  public:
    WindowError(const std::string& message, int code = 0) : Error(message), code_(code) {}

    int GetCode() const noexcept
    {
        return code_;
    }

  private:
    int code_;
};

/** @brief Graphics operation failed with a raw VkResult value. */
class VulkanError : public GraphicsError
{
  public:
    VulkanError(const std::string& message, std::int32_t result) : GraphicsError(message), result_(result) {}

    std::int32_t GetResult() const noexcept
    {
        return result_;
    }

  private:
    std::int32_t result_;
};

/** @brief Vulkan reported device loss. Create new windows and resources on a new device. */
class DeviceLostError : public VulkanError
{
  public:
    using VulkanError::VulkanError;
};
}
