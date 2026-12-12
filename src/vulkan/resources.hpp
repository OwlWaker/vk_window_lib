#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>

#include <vk_window_lib/drawing.hpp>
#include <vk_window_lib/graphics_device.hpp>

#include "shader_inputs.hpp"
#include "vulkan/common.hpp"
#include "vulkan/device.hpp"

namespace vk_window_lib
{
struct DeviceResources;
struct VulkanTexture;

// Pipelines share shader stages and differ only in their fixed-function blending.
struct BlendPipelines
{
    std::array<PipelineOwner, 3> modes{};

    VkPipeline Get(Canvas::BlendMode mode) const noexcept
    {
        return modes[static_cast<std::size_t>(mode)].Get();
    }
};

struct VulkanShader
{
    // The device and its shared layouts must outlive the pipeline.
    GraphicsDevice device;
    BlendPipelines pipeline;
    Shader::Format format = Shader::Format::Native;
};

struct ShaderUniform
{
    Vec2 target_size;
    // Preserve the canvas shader ABI. All sampled color images now use premultiplied storage.
    float premultiplied = 1;
    std::uint32_t premultiplied_sources = (1u << Shader::max_sources) - 1;
    detail::ShaderPayload parameters;
};

static_assert(offsetof(ShaderUniform, parameters) == 16 && sizeof(ShaderUniform) == 80);

// Reusable upload command buffer, staging capacity, and in-flight resources.
struct UploadSlot
{
    // The signaled state means the previous GPU upload batch for this slot has finished.
    FenceOwner upload_fence;
    BufferAllocation staging_buffer;
    CommandBufferOwner upload_command;
    // Whether the slot has an upload submission that has not been reclaimed yet.
    bool upload_pending = false;
    // Original layouts for rollback. The keys retain textures until the slot fence signals.
    std::unordered_map<std::shared_ptr<VulkanTexture>, VkImageLayout> original_layouts;
};

// Uploads textures and glyph atlases using rotating staging slots.
class UploadContext
{
  public:
    // Uploads textures and glyph atlases using rotating staging slots.
    UploadContext() = default;
    UploadContext(const UploadContext&) = delete;
    UploadContext& operator=(const UploadContext&) = delete;

    // Allocates rotating command buffers from the borrowed pool and creates a fence for each upload slot.
    void Initialize(VkDevice device, VkCommandPool pool);
    // Switches to a reusable slot and starts recording upload commands.
    void Begin(DeviceResources& device);
    // Copies the region pixels into the staging buffer and records the matching atlas region upload.
    void QueueTextureRegion(DeviceResources& device, const std::shared_ptr<VulkanTexture>& texture, PixelRegion region,
                            std::span<const unsigned char> pixels);
    // Records mip chain generation for textures whose full base level was uploaded in the current batch.
    void QueueMipmaps(DeviceResources& device, const std::shared_ptr<VulkanTexture>& texture);
    // Submits the batch to the shared queue. Advance waits only when a busy slot must be reused.
    void End(DeviceResources& device);
    // Cancels unsubmitted commands and restores the original image layouts when safe.
    void Abort(DeviceResources& device) noexcept;
    // Refuses further use when an earlier command cleanup error was left behind.
    void RequireUsable() const;

    // Checks whether commands or synchronization resources can no longer be reused safely.
    bool IsInvalid() const noexcept;

    GraphicsDevice::UploadStats GetStats() const noexcept;

    // Reads the stored command cleanup results.
    const CommandCleanup& GetCleanup() const noexcept;

  private:
    // Advances the current upload slot, waiting only for the in-flight slot about to be reused.
    void Advance(DeviceResources& device);
    // Submits staging copies to the queue and starts the next recording slot immediately when needed.
    void Submit(DeviceResources& device, bool restart);
    // Waits for the current slot's in-flight upload before allowing reuse.
    void WaitPending(DeviceResources& device, UploadSlot& slot);

    // Replaces a fence left by a failed submission with an initially signaled fence.
    VkResult RebuildFence(VkDevice device);

    UploadSlot current_;
    UploadSlot spare_[2];
    unsigned next_slot_ = 0;
    bool upload_batch_active_ = false;
    bool upload_recording_ = false;
    // Image state cannot be confirmed after a wait or synchronization failure, so reuse is forbidden.
    bool upload_state_invalid_ = false;
    CommandCleanup cleanup_;
    VkDeviceSize upload_cursor_ = 0;
    GraphicsDevice::UploadStats stats_;
};

// Owns the render pass, layouts, and graphics pipelines. Destruction releases layout-dependent pipelines first.
class PipelineResources
{
  public:
    // Owns the render pass, layouts, and graphics pipelines. Destruction releases layout-dependent pipelines first.
    PipelineResources() = default;
    PipelineResources(const PipelineResources&) = delete;
    PipelineResources& operator=(const PipelineResources&) = delete;

    // Creates the linear canvas render pass and all draw pipelines, publishing them at once on success.
    void Initialize(VkDevice device, VkFormat format, VkDescriptorSetLayout font_set_layout);
    BlendPipelines CreateShaderPipeline(VkDevice device, std::span<const uint32_t> fragment, std::span<const uint32_t> vertex) const;

    // Checks whether the render pass required for drawing has been created.
    bool IsReady() const noexcept;

    VkRenderPass GetRenderPass() const noexcept
    {
        return render_pass_.Get();
    }
    VkPipelineLayout GetShapeLayout() const noexcept
    {
        return shape_layout_.Get();
    }
    VkPipelineLayout GetFontLayout() const noexcept
    {
        return font_layout_.Get();
    }
    VkPipeline GetMeshPipeline(Canvas::BlendMode blend) const noexcept
    {
        return mesh_pipeline_.Get(blend);
    }
    VkPipeline GetCoveragePipeline(Canvas::BlendMode blend) const noexcept
    {
        return coverage_pipeline_.Get(blend);
    }
    VkPipeline GetShapePipeline(Canvas::BlendMode blend) const noexcept
    {
        return shape_pipeline_.Get(blend);
    }
    VkPipeline GetFontPipeline(Canvas::BlendMode blend) const noexcept
    {
        return font_pipeline_.Get(blend);
    }
    VkPipeline GetTexturePipeline(Canvas::BlendMode blend) const noexcept
    {
        return texture_pipeline_.Get(blend);
    }

  private:
    PipelineResources& operator=(PipelineResources&&) = default;

    // Creates a render pass that clears the linear canvas and preserves its contents for later image transitions.
    void CreateRenderPass(VkDevice device, VkFormat format);
    // Creates the shared layouts and draw pipelines from the embedded SPIR-V.
    void CreatePipelines(VkDevice device, VkDescriptorSetLayout font_set_layout);
    // Stores the creating device for the Vulkan resource deleters.
    void BindDevice(VkDevice parent);

    RenderPassOwner render_pass_;
    PipelineLayoutOwner shape_layout_;
    PipelineLayoutOwner font_layout_;
    BlendPipelines coverage_pipeline_;
    BlendPipelines shape_pipeline_;
    BlendPipelines font_pipeline_;
    BlendPipelines texture_pipeline_;
    BlendPipelines mesh_pipeline_;
};

struct GlyphUpload;

// Vulkan instance, logical device, descriptors, upload slots, and draw pipelines shared by all windows on the main thread.
struct VulkanSharedResources
{
    // Owns the instance, logical device, and sampling descriptor resources.
    const std::shared_ptr<DeviceResources> device_resources = std::make_shared<DeviceResources>();
    // Render pass and all graphics pipelines that depend on the device and canvas format.
    PipelineResources pipelines;
    // Shared source for procedural shaders, allocated on the first custom shader creation.
    std::shared_ptr<VulkanTexture> white_texture;
    std::shared_ptr<VulkanTexture> GetWhiteTexture();
    // Shared command pool, released after its upload command buffers.
    CommandPoolOwner upload_pool;
    // Upload slot shared by all windows and textures.
    UploadContext uploads;
    // Identity incremented on each device creation, used to diagnose exposed device handles.
    const uint64_t generation;

    explicit VulkanSharedResources(uint64_t device_generation);
    // Waits for the device to stop, then destroys shared resources in reverse member order.
    ~VulkanSharedResources();

    // Reports whether the device and the shared resources can accept work.
    GraphicsDevice::Status GetStatus() const noexcept;
    // Creates the shared upload command pool and initializes the upload context.
    void InitializeUploads();
    // Uploads straight sRGB RGBA8 and retains the original bytes only for exact readback.
    std::shared_ptr<VulkanTexture> CreateTexture(PixelSize size, std::span<const unsigned char> rgba8, bool generate_mipmaps,
                                                 GraphicsDevice::TextureReadback readback);
    std::shared_ptr<VulkanTexture> CreateRenderTexture(PixelSize size);
    // Submits a region update and rebuilds the available mip chain.
    void UpdateTexture(const std::shared_ptr<VulkanTexture>& texture, PixelRegion region, std::span<const unsigned char> rgba8);
    // Creates one single-channel atlas page on the shared device.
    std::shared_ptr<VulkanTexture> CreateAtlas(PixelSize size);
    // Uploads prepared glyph coverage as one batch.
    void SubmitUploads(std::span<const GlyphUpload> uploads);
};
}
