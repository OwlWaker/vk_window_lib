#include <cstdint>
#include <utility>

#include "vulkan/frame_scheduler.hpp"
#include "vulkan/presentation.hpp"

namespace vk_window_lib
{
void WindowPresenter::SetDrawableSize(PixelSize size)
{
    if (size.width == drawable_size_.width && size.height == drawable_size_.height) return;

    drawable_size_ = size;
    InvalidateCanvas();
    RequestRebuild();
    OnDrawableSizeChanged(size);
}

bool WindowPresenter::Prepare(DeviceResources& device, VkRenderPass render_pass)
{
    if (drawable_size_.width <= 0 || drawable_size_.height <= 0) return false;

    if (!PrepareTarget(device, render_pass, drawable_size_, rebuild_required_)) return false;

    rebuild_required_ = false;
    return true;
}

void WindowPresenter::ResizeCanvas(const DeviceResources& device, VkExtent2D extent, VkRenderPass render_pass)
{
    if (extent_.width == extent.width && extent_.height == extent.height) return;

    ImageAttachment next = CreateColorAttachment(device, extent, render_pass);
    std::swap(canvas_, next);
    extent_ = extent;
    InvalidateCanvas();
}

FrameResult WindowPresenter::Submit(const DeviceResources& device, FrameScheduler& frames, bool full_frame)
{
    const VkCommandBuffer cmd = frames.GetCommandBuffer(frames.GetCurrentSlot());
    TransitionImage(cmd, canvas_.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                    VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_TRANSFER_READ_BIT,
                    VK_PIPELINE_STAGE_TRANSFER_BIT);
    frames.RecordPresentationCopy(std::uint64_t(extent_.width) * extent_.height);
    try
    {
        const FrameResult result = Present(device, frames);
        canvas_valid_ = result == FrameResult::Submitted && (full_frame || canvas_valid_);
        return result;
    }
    catch (...)
    {
        InvalidateCanvas();
        RequestRebuild();
        throw;
    }
}
}
