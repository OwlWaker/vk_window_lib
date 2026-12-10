#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_set>
#include <vector>

#include <vk_window_lib/drawing.hpp>

#include "platform.hpp"
#include "vulkan/common.hpp"
#include "vulkan/image.hpp"

namespace vk_window_lib
{
struct DeviceResources;
struct VulkanTexture;

typedef std::array<VkDescriptorSet, Shader::max_sources> DrawDescriptorSets;

struct GeometrySlice
{
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceSize offset = 0;
};

// Merges consecutive draw commands with identical state while preserving recording order.
class GeometryBatch
{
  public:
    // Validates that the push constant payload fits in the batch storage.
    static void ValidatePushSize(uint32_t size);
    void Reset(VkRect2D scissor) noexcept;
    // Discards the geometry batch that has not been emitted to the command buffer.
    void Discard() noexcept;

    // Writes the pending geometry draw to the command buffer and returns the number of draws emitted.
    uint64_t Flush(VkCommandBuffer cmd);
    // Merges vertices that can share one draw, or emits the previous batch. Returns the number of draws written to the command buffer.
    uint64_t QueueGeometry(VkCommandBuffer cmd, VkPipeline pipeline, VkPipelineLayout layout, const DrawDescriptorSets& descriptors, VkBuffer buffer,
                           VkDeviceSize offset, VkDeviceSize vertex_bytes, uint32_t vertex_count, const void* push, uint32_t push_size,
                           GeometrySlice indices = {});
    // Emits the previous batch before changing the scissor and returns the number of draws written to the command buffer.
    uint64_t SetScissor(VkCommandBuffer cmd, VkRect2D next);

  private:
    struct PendingGeometry
    {
        VkPipeline pipeline = VK_NULL_HANDLE;
        VkPipelineLayout layout = VK_NULL_HANDLE;
        DrawDescriptorSets descriptors{};
        GeometrySlice indices{};
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceSize offset = 0;
        VkDeviceSize bytes = 0;
        uint32_t count = 0;
        uint32_t push_size = 0;
        alignas(16) std::array<unsigned char, 256> push{};
    } pending_geometry_;

    VkRect2D scissor_ = {{0, 0}, {0, 0}};
    bool scissor_dirty_ = true;
    VkPipeline bound_pipeline_ = VK_NULL_HANDLE;
    VkPipelineLayout bound_layout_ = VK_NULL_HANDLE;
    DrawDescriptorSets bound_descriptors_{};
};

// Rotates in-flight frame slots and manages recording state, draw batching, and synchronization recovery.
struct FrameScheduler
{
    // Rotates in-flight frame slots and manages recording state, draw batching, and synchronization recovery.
    FrameScheduler() = default;
    FrameScheduler(const FrameScheduler&) = delete;
    FrameScheduler& operator=(const FrameScheduler&) = delete;

    // Creates the command pool shared by the frame slots plus each slot's buffers and synchronization objects.
    void Initialize(const DeviceResources& device, uint32_t queue_family);
    // Adds the pixel count of the recorded canvas-to-swapchain copy.
    void RecordPresentationCopy(uint64_t pixels) noexcept;
    // Changes the target pixel clip of the current frame and counts the draws emitted by the clip change.
    void SetScissor(VkRect2D scissor);
    // Appends a vertex span to the current pipeline batch and records the necessary draw commands.
    void QueueGeometry(VkPipeline pipeline, VkPipelineLayout layout, const DrawDescriptorSets& descriptors, VkBuffer buffer, VkDeviceSize offset,
                       VkDeviceSize bytes, uint32_t count, const void* push, uint32_t push_size, GeometrySlice indices = {});
    // Emits the accumulating geometry batch to the current frame command buffer.
    void FlushGeometry();
    // Retains a GPU resource used by this frame until its slot can be recycled safely.
    void RetainResource(const std::shared_ptr<void>& resource);
    // Starts command recording for the current frame slot.
    void BeginRecording();
    // Begins the linear canvas render pass and sets the initial dynamic state.
    void BeginPass(const VkRenderPassBeginInfo& pass, PixelSize size);
    // Ends the current linear canvas render pass.
    void EndPass();
    // Waits for and recycles the frame slot about to be used, restoring synchronization objects when needed.
    void PrepareSlot(VkDevice device);
    // Registers the synchronization recovery requirement right after acquiring a swapchain image.
    void MarkSlotForSyncRecovery() noexcept;
    // Submits one frame with the current slot's fence and rotates to the next slot on success.
    void Submit(VkDevice device, VkQueue queue, const VkSubmitInfo& info);

    // Checks whether there is an active frame that can accept draw commands.
    bool IsActive() const noexcept;
    // Abandons the unsubmitted recording and registers the recovery needed before reuse. Returns whether work was discarded.
    bool AbortRecording(DeviceResources& device) noexcept;
    // Checks whether commands or synchronization resources can no longer be reused safely.
    bool IsInvalid() const noexcept;

    // Returns the index of the frame slot currently used for recording.
    uint32_t GetCurrentSlot() const noexcept;
    // Ends command buffer recording and returns the raw Vulkan result.
    VkResult EndRecording();

    Canvas::Stats GetStats() const noexcept;
    // Reads the physical pixel width and height of this canvas.
    Vec2 GetResolution() const noexcept;
    // Copies vertices into the current frame's staging buffer and returns the resulting buffer slice.
    GeometrySlice AllocateVertices(const DeviceResources& device, const void* data, std::size_t bytes);

    // Borrows the command buffer owned by the given frame slot.
    VkCommandBuffer GetCommandBuffer(uint32_t slot) const noexcept;
    // Borrows the image-available semaphore of the given frame slot.
    VkSemaphore GetImageAvailable(uint32_t slot) const noexcept;

    // Reads the stored command cleanup results.
    const CommandCleanup& GetCleanup() const noexcept;

  private:
    static constexpr int kFramesInFlight = 2;
    static constexpr VkDeviceSize kInitialVertexCapacity = 64 * 1024;

    // Tracks command recording for the current slot, independently of its synchronization recovery.
    enum class Phase
    {
        Idle,
        BeforeRenderPass,
        InRenderPass,
        AfterRenderPass,
        RecordingEnded
    };

    struct FrameSlot
    {
        CommandBufferOwner command_buffer;
        FenceOwner fence;
        SemaphoreOwner image_available;
        BufferAllocation vertex_buffer;
        // Retired vertex buffers referenced by this frame; must be kept until the fence signals.
        std::vector<BufferAllocation> retired_vertex_buffers;
        // Textures and pipelines used by the current frame, released once the frame slot is recycled safely.
        std::unordered_set<std::shared_ptr<void>> retained_resources;
        // Recreates the slot's synchronization objects when an abort or failed submit follows image acquisition.
        bool needs_sync_rebuild = false;
    };

    FrameScheduler& operator=(FrameScheduler&&) = default;

    // Grows the current frame's vertex capacity. Old buffers referenced by recorded commands are kept until the frame ends.
    void ReplaceVertexBuffer(const DeviceResources& device, FrameSlot& slot, VkDeviceSize size);
    // Replaces the acquire semaphore and submit fence when they can no longer be reused safely.
    void RebuildSync(VkDevice device, FrameSlot& slot);
    // Waits for the current frame slot submission to finish, then releases the resources it retained.
    void WaitAndRecycle(VkDevice device);
    // Releases the previous frame's data and references in a slot that can be reused safely.
    void Recycle(FrameSlot& slot);
    // Ends the recording state and advances the current index to the next frame slot.
    void CompleteSubmission() noexcept;

    // Borrows the frame slot for the current index.
    FrameSlot& GetRecordingSlot() noexcept;

    Canvas::Stats stats_;
    GeometryBatch geometry_;
    Vec2 resolution_{};
    // Allocates command buffers for the frame slots; must be released after those buffers.
    CommandPoolOwner command_pool_;
    std::array<FrameSlot, kFramesInFlight> slots_;
    // Frame slot index rotated after a successful submit, independent of the swapchain image index.
    uint32_t recording_slot_ = 0;
    VkDeviceSize vertex_cursor_ = 0;
    Phase phase_ = Phase::Idle;
    CommandCleanup cleanup_;
};

struct DeviceResources;

std::vector<const char*> GetSurfaceExtensions();

// The presentation surface must be released before the native drawable and its window.
struct WindowSurface
{
  private:
    GLFWwindow* window_ = nullptr;
#ifdef __APPLE__
    struct ReleaseLayer
    {
        void operator()(void* object) const noexcept;
    };
    std::unique_ptr<void, ReleaseLayer> layer_;
#endif
  public:
    SurfaceOwner handle;
    void Attach(VkInstance instance, GLFWwindow* window, bool transparent);
    void SetDrawableSize(PixelSize size);
    void OnSwapchainCreated();
};

// Owns the window's presentation surface, swapchain, and a linear canvas independent of the swapchain images.
struct SwapchainResources
{

    // Stores the window's transparency configuration.
    explicit SwapchainResources(bool transparent);
    SwapchainResources(const SwapchainResources&) = delete;
    SwapchainResources& operator=(const SwapchainResources&) = delete;

    // Stores the validated present mode before the swapchain is created.
    void SetPresentMode(VkPresentModeKHR mode) noexcept;
    // Creates the window's Vulkan surface.
    void AttachWindow(VkInstance instance, GLFWwindow* window);
    // Submits the present request for the current image and updates canvas validity.
    // `full_frame` — Whether the submitted recording covers the whole canvas.
    FrameResult Present(VkQueue queue, bool full_frame);
    // Registers a swapchain rebuild request to handle before the next frame acquisition.
    void RequestRebuild() noexcept;
    // Confirms recording started and clears the temporary rebuild flag; a suboptimal acquire defers the surface extent check.
    void MarkFrameRecordingStarted(VkResult acquire_result) noexcept;
    // Synchronizes the native drawable size and requests a rebuild when it changes.
    void SetDrawableSize(PixelSize size);

    // Prepares the surface extent or swapchain for acquisition as needed.
    // Returns false while the surface has no valid size.
    bool PrepareForAcquire(DeviceResources& device, VkQueue queue, VkRenderPass render_pass);

    // Returns the physical width and height actually used by the swapchain.
    VkExtent2D GetExtent() const noexcept;

    // Borrows the linear canvas this window keeps across frames.
    const ImageAttachment& GetCanvas() const;
    // Whether the last presented canvas can serve as the base for a partial redraw.
    bool CanRedrawRegion() const noexcept;
    // Requires the entire canvas to be redrawn first.
    void InvalidateCanvas() noexcept;
    // Borrows the swapchain image acquired this frame.
    VkImage GetCurrentImage() const;

    // Acquires the next swapchain image and records its index.
    VkResult Acquire(VkDevice device, VkSemaphore available);

    // Borrows the render-finished semaphore paired with the current image index.
    VkSemaphore GetRenderFinished() const;

    // Borrows the Vulkan surface handle of this window.
    VkSurfaceKHR GetSurface() const noexcept;

  private:
    // The render-finished semaphore can only be reused after the same image is acquired again.
    struct PresentationImage
    {
        VkImage image = VK_NULL_HANDLE;
        SemaphoreOwner render_finished;
    };

    struct Swapchain
    {
        SwapchainOwner handle;
        std::vector<PresentationImage> images;
    };

    // Creates the swapchain and its resources, replacing the current ones once everything is ready.
    void RebuildSwapchain(DeviceResources& resources, VkQueue queue, VkRenderPass render_pass, const VkSurfaceCapabilitiesKHR& caps,
                          VkExtent2D extent);

    const bool transparent_;
    WindowSurface surface_;
    Swapchain swapchain_;
    VkPresentModeKHR present_mode_ = VK_PRESENT_MODE_FIFO_KHR;
    VkExtent2D swapchain_extent_ = {0, 0};
    ImageAttachment canvas_;
    VkExtent2D canvas_extent_ = {0, 0};
    bool canvas_valid_ = false;

    PixelSize drawable_size_{};
    uint32_t image_index_ = 0;
    // Set when the swapchain is invalid or recording was aborted; a rebuild is required before reuse.
    bool swapchain_dirty_ = false;
    // After a suboptimal result the surface extent must be checked; the swapchain can be reused when it is unchanged.
    bool surface_extent_check_pending_ = false;
};
}
