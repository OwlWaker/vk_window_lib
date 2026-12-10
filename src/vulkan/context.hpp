#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include <vk_window_lib/drawing.hpp>

#include "geometry.hpp"

struct GLFWwindow;

namespace vk_window_lib
{
class GraphicsDevice;
class Runtime;
struct VulkanContextState;
struct VulkanSharedResources;

// Coordinates the Vulkan frame lifecycle and access to device resources for a single native window.
class VulkanContext
{
  public:
    // Attaches the window, acquires shared device resources through the runtime, and initializes its frame slots.
    VulkanContext(GLFWwindow* window, bool transparent, bool vsync, const GraphicsDevice& device, Runtime& runtime);
    VulkanContext(const VulkanContext&) = delete;
    ~VulkanContext();
    VulkanContext& operator=(const VulkanContext&) = delete;

    // Reports whether recording started and supplies its clipped pixel region on success.
    BeginFrameResult BeginFrame(std::optional<FramebufferRect> requested, PixelRegion& region);
    PixelRegion BeginTextureFrame(const std::shared_ptr<VulkanTexture>& target);
    // Executes the semantic draw list, submits GPU work, and requests presentation.
    // `full_frame` — Whether the recording covers the whole canvas, which allows the next partial redraw.
    FrameResult SubmitFrame(std::span<const DrawCommand> commands, bool full_frame);
    // Abandons an unsubmitted recording, marking the swapchain and synchronization objects for recovery when needed.
    void AbortFrame() noexcept;

    // Records the physical framebuffer size of the native window.
    void SetDrawableSize(PixelSize size);
    // The current canvas needs one full-frame draw before it can be used for partial redraws.
    void InvalidateCanvas() noexcept;
    // Returns the pixel extent actually used by the swapchain.
    PixelSize GetCanvasSize() const;
    PixelSize GetWindowCanvasSize() const;
    // Checks whether the device, frame slots, and upload state are still usable.
    bool IsUsable() const noexcept;
    // Reads cumulative draw and presentation counters for this window.
    Canvas::Stats GetRenderStats() const;
    // Reads back a canvas region outside a frame as top-left-origin, unmodified sRGB RGBA8.
    std::vector<std::uint8_t> ReadPixels(PixelRegion region) const;

    // Returns the explicit device handle used by this context.
    GraphicsDevice GetDevice() const;

    // Borrows the backend used by per-window text caches.
    VulkanSharedResources& GetSharedResources();

  private:
    // Resolves the requested device; a null handle automatically takes the runtime's shared device.
    static std::shared_ptr<VulkanSharedResources> ResolveSharedResources(Runtime& runtime, const GraphicsDevice& requested);
    // Executes one frame of commands in order, selecting the Vulkan pipeline each draw operation needs.
    void ExecuteDrawList(std::span<const DrawCommand> commands);
    // Records the canvas transition, submits this frame, and hands the acquired image to the present queue.
    FrameResult SubmitActiveFrame(std::span<const DrawCommand> commands, bool full_frame);

    std::unique_ptr<VulkanContextState> state_;
};
}
