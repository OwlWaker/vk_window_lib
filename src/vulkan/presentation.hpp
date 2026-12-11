#pragma once

#include <memory>

#include <vk_window_lib/drawing.hpp>

#include "vulkan/image.hpp"

struct GLFWwindow;

namespace vk_window_lib
{
struct DeviceResources;
struct FrameScheduler;
// The native window hints and its presenter must describe the same path.
enum class WindowPresentationPath
{
    OpaqueSurface,
    TransparentSurface,
    NativeComposition
};
void SetPresentationWindowHints(WindowPresentationPath path);

// Owns the persistent linear canvas. Each window selects its presentation backend once, before its first frame.
class WindowPresenter
{
  public:
    virtual ~WindowPresenter() = default;
    void SetDrawableSize(PixelSize size);
    bool Prepare(DeviceResources& device, VkRenderPass render_pass);
    // Starts command recording after the frame slot has been recycled. A surface can defer the frame during acquisition.
    virtual bool BeginRecording(const DeviceResources& device, FrameScheduler& frames) = 0;
    FrameResult Submit(const DeviceResources& device, FrameScheduler& frames, bool full_frame);

    VkExtent2D GetExtent() const noexcept
    {
        return extent_;
    }
    const ImageAttachment& GetCanvas() const noexcept
    {
        return canvas_;
    }
    bool CanRedrawRegion() const noexcept
    {
        return canvas_valid_;
    }
    void InvalidateCanvas() noexcept
    {
        canvas_valid_ = false;
    }
    void RequestRebuild() noexcept
    {
        rebuild_required_ = true;
    }

  protected:
    void ResizeCanvas(const DeviceResources& device, VkExtent2D extent, VkRenderPass render_pass);

  private:
    virtual void OnDrawableSizeChanged(PixelSize) {}
    virtual bool PrepareTarget(DeviceResources& device, VkRenderPass render_pass, PixelSize size, bool rebuild) = 0;
    // Submits the linear canvas in transfer-source layout to this backend.
    virtual FrameResult Present(const DeviceResources& device, FrameScheduler& frames) = 0;

    ImageAttachment canvas_;
    VkExtent2D extent_{};
    PixelSize drawable_size_{};
    bool canvas_valid_ = false;
    bool rebuild_required_ = true;
};

std::unique_ptr<WindowPresenter> CreateWindowPresenter(DeviceResources& device, GLFWwindow* window, WindowPresentationPath path, bool vsync);
}
