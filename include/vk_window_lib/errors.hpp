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

// Common base for library errors.
class Error : public std::runtime_error
{
  public:
    explicit Error(const std::string& message) : std::runtime_error(message) {}
    explicit Error(const char* message) : std::runtime_error(message) {}

    const char* what() const noexcept override
    {
        if (cleanup_message_.empty()) return std::runtime_error::what();

        return cleanup_message_.c_str();
    }

  private:
    friend struct detail::ErrorAccess;
    std::string cleanup_message_;
};

// The call violates an API precondition on arguments, state, call order, or the calling thread.
class UsageError : public Error
{
  public:
    explicit UsageError(const std::string& message) : Error(message) {}
    explicit UsageError(const char* message) : Error(message) {}
};

// General error for an invalid argument value or combination of arguments.
class ArgumentError : public UsageError
{
  public:
    explicit ArgumentError(const std::string& message) : UsageError(message) {}
    explicit ArgumentError(const char* message) : UsageError(message) {}
};

// The operation is unavailable in the current object or frame state.
class StateError : public UsageError
{
  public:
    explicit StateError(const std::string& message) : UsageError(message) {}
    explicit StateError(const char* message) : UsageError(message) {}
};

// The operation requires the thread that owns the relevant window runtime or graphics device.
class ThreadError : public UsageError
{
  public:
    explicit ThreadError(const std::string& message) : UsageError(message) {}
    explicit ThreadError(const char* message) : UsageError(message) {}
};

// A font argument or glyph precondition failed.
class FontUsageError : public UsageError
{
  public:
    explicit FontUsageError(const std::string& message) : UsageError(message) {}
    explicit FontUsageError(const char* message) : UsageError(message) {}
};

// Font size, alignment, layout options, or atlas configuration are invalid.
class FontConfigurationError : public FontUsageError
{
  public:
    explicit FontConfigurationError(const std::string& message) : FontUsageError(message) {}
    explicit FontConfigurationError(const char* message) : FontUsageError(message) {}
};

// Required glyphs must be explicitly cached before drawing or measuring ink.
class GlyphCacheMissError : public FontUsageError
{
  public:
    explicit GlyphCacheMissError(const std::string& message) : FontUsageError(message) {}
    explicit GlyphCacheMissError(const char* message) : FontUsageError(message) {}
};

// The font cannot provide a required glyph.
class GlyphUnavailableError : public FontUsageError
{
  public:
    explicit GlyphUnavailableError(const std::string& message) : FontUsageError(message) {}
    explicit GlyphUnavailableError(const char* message) : FontUsageError(message) {}
};

// Texture dimensions, a pixel range or an upload buffer are invalid.
class TextureUsageError : public ArgumentError
{
  public:
    explicit TextureUsageError(const std::string& message) : ArgumentError(message) {}
    explicit TextureUsageError(const char* message) : ArgumentError(message) {}
};

// The texture, shader or font belongs to a different graphics device.
class DeviceMismatchError : public UsageError
{
  public:
    explicit DeviceMismatchError(const std::string& message) : UsageError(message) {}
    explicit DeviceMismatchError(const char* message) : UsageError(message) {}
};

// The graphics backend cannot complete an operation.
class GraphicsError : public Error
{
  public:
    explicit GraphicsError(const std::string& message) : Error(message) {}
    explicit GraphicsError(const char* message) : Error(message) {}
};

// GLSL compilation or shader interface error; the message identifies the stage.
class ShaderError : public GraphicsError
{
  public:
    explicit ShaderError(const std::string& message) : GraphicsError(message) {}
};

// The device or its configuration cannot support the requested graphics operation.
class DeviceUnavailableError : public GraphicsError
{
  public:
    explicit DeviceUnavailableError(const std::string& message) : GraphicsError(message) {}
    explicit DeviceUnavailableError(const char* message) : GraphicsError(message) {}
};

// The native surface or its presentation capabilities are unavailable.
class SurfaceError : public GraphicsError
{
  public:
    explicit SurfaceError(const std::string& message) : GraphicsError(message) {}
    explicit SurfaceError(const char* message) : GraphicsError(message) {}
};

// A native compositor device was removed or reset. Recreate the affected window.
// This does not imply that the shared Vulkan device was lost.
class CompositionDeviceLostError : public SurfaceError
{
  public:
    CompositionDeviceLostError(const std::string& message, std::int32_t code) : SurfaceError(message), code_(code) {}
    std::int32_t GetCode() const noexcept
    {
        return code_;
    }

  private:
    std::int32_t code_;
};

// The shared upload context cannot continue after a failed operation.
class UploadError : public GraphicsError
{
  public:
    explicit UploadError(const std::string& message) : GraphicsError(message) {}
    explicit UploadError(const char* message) : GraphicsError(message) {}
};

// The graphics backend cannot allocate compatible memory.
class GraphicsMemoryError : public GraphicsError
{
  public:
    explicit GraphicsMemoryError(const std::string& message) : GraphicsError(message) {}
    explicit GraphicsMemoryError(const char* message) : GraphicsError(message) {}
};

// The platform font engine or glyph atlas cannot complete an operation.
class FontError : public Error
{
  public:
    explicit FontError(const std::string& message) : Error(message) {}
    explicit FontError(const char* message) : Error(message) {}
};

// The font source or one of its font instances could not be loaded.
class FontLoadError : public FontError
{
  public:
    explicit FontLoadError(const std::string& message) : FontError(message) {}
    explicit FontLoadError(const char* message) : FontError(message) {}
};

// The platform could not shape a text run.
class FontLayoutError : public FontError
{
  public:
    explicit FontLayoutError(const std::string& message) : FontError(message) {}
    explicit FontLayoutError(const char* message) : FontError(message) {}
};

// The glyph bitmap could not be rasterized.
class FontRasterizationError : public FontError
{
  public:
    explicit FontRasterizationError(const std::string& message) : FontError(message) {}
    explicit FontRasterizationError(const char* message) : FontError(message) {}
};

// A glyph exceeds the atlas page size or the font source cannot register another face.
class FontCapacityError : public FontError
{
  public:
    explicit FontCapacityError(const std::string& message) : FontError(message) {}
    explicit FontCapacityError(const char* message) : FontError(message) {}
};

// The source image could not be read or decoded.
class ImageError : public Error
{
  public:
    explicit ImageError(const std::string& message) : Error(message) {}
    explicit ImageError(const char* message) : Error(message) {}
};

// The image source could not be opened.
class ImageOpenError : public ImageError
{
  public:
    explicit ImageOpenError(const std::string& message) : ImageError(message) {}
    explicit ImageOpenError(const char* message) : ImageError(message) {}
};

// The image data could not be decoded or converted.
class ImageDecodeError : public ImageError
{
  public:
    explicit ImageDecodeError(const std::string& message) : ImageError(message) {}
    explicit ImageDecodeError(const char* message) : ImageError(message) {}
};

// The decoded image cannot be represented with supported dimensions.
class ImageFormatError : public ImageError
{
  public:
    explicit ImageFormatError(const std::string& message) : ImageError(message) {}
    explicit ImageFormatError(const char* message) : ImageError(message) {}
};

// Native window operation failed. A zero code means GLFW supplied no result.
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

// Graphics operation failed with a raw VkResult value.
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

// Vulkan reported device loss. Create new windows and resources on a new device.
class DeviceLostError : public VulkanError
{
  public:
    DeviceLostError(const std::string& message, std::int32_t result) : VulkanError(message, result) {}
};
}
