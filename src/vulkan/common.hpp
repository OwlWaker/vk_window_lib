#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <vulkan/vulkan_core.h>

#include <vk_window_lib/errors.hpp>
#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
template <typename Handle, typename Parent, void (VKAPI_PTR *Destroy)(Parent, Handle, const VkAllocationCallbacks*)> struct VulkanHandleDeleter
{
    Parent parent{};

    void operator()(Handle handle) const noexcept
    {
        if (handle != VK_NULL_HANDLE) (void)Destroy(parent, handle, nullptr);
    }
};

template <typename Handle, void (VKAPI_PTR *Destroy)(Handle, const VkAllocationCallbacks*)> struct VulkanSelfHandleDeleter
{
    void operator()(Handle handle) const noexcept
    {
        if (handle != VK_NULL_HANDLE) (void)Destroy(handle, nullptr);
    }
};

// Owns a Vulkan handle exclusively. The device or pool borrowed by the deleter must be created earlier and released later.
template <typename Handle, typename Deleter> class VulkanHandleOwner
{
  public:
    VulkanHandleOwner() = default;
    explicit VulkanHandleOwner(Deleter deleter) : deleter_(deleter) {}
    VulkanHandleOwner(const VulkanHandleOwner&) = delete;
    VulkanHandleOwner& operator=(const VulkanHandleOwner&) = delete;

    VulkanHandleOwner(VulkanHandleOwner&& other) noexcept : handle_(std::exchange(other.handle_, VK_NULL_HANDLE)), deleter_(other.deleter_) {}

    VulkanHandleOwner& operator=(VulkanHandleOwner&& other) noexcept
    {
        if (this != std::addressof(other))
        {
            Reset();
            handle_ = std::exchange(other.handle_, VK_NULL_HANDLE);
            deleter_ = other.deleter_;
        }
        return *this;
    }

    ~VulkanHandleOwner()
    {
        Reset();
    }

    Handle Get() const noexcept
    {
        return handle_;
    }

    operator Handle() const noexcept
    {
        return handle_;
    }

    explicit operator bool() const noexcept
    {
        return handle_ != VK_NULL_HANDLE;
    }

    // Destroys the current handle, then returns an output address for a Vulkan creation function.
    // To keep existing resources when creation fails, receive the new handle in a temporary owner first.
    Handle* Put() noexcept
    {
        Reset();
        return &handle_;
    }

    void Reset(Handle handle = VK_NULL_HANDLE) noexcept
    {
        if (handle_ != handle)
        {
            deleter_(handle_);
            handle_ = handle;
        }
    }

    void SetDeleter(Deleter deleter) noexcept
    {
        deleter_ = deleter;
    }

  private:
    Handle handle_ = VK_NULL_HANDLE;
    Deleter deleter_{};
};

// Returns the atlas descriptor to the pool that actually allocated it.
struct VulkanDescriptorSetDeleter
{
    VkDevice device = VK_NULL_HANDLE;
    VkDescriptorPool pool = VK_NULL_HANDLE;

    void operator()(VkDescriptorSet set) const noexcept;
};

// Returns the command buffer to its command pool.
struct VulkanCommandBufferDeleter
{
    VkDevice device = VK_NULL_HANDLE;
    VkCommandPool pool = VK_NULL_HANDLE;

    void operator()(VkCommandBuffer command_buffer) const noexcept;
};

typedef VulkanHandleOwner<VkInstance, VulkanSelfHandleDeleter<VkInstance, vkDestroyInstance>> InstanceOwner;
typedef VulkanHandleOwner<VkDevice, VulkanSelfHandleDeleter<VkDevice, vkDestroyDevice>> DeviceOwner;
typedef VulkanHandleOwner<VkSurfaceKHR, VulkanHandleDeleter<VkSurfaceKHR, VkInstance, vkDestroySurfaceKHR>> SurfaceOwner;
typedef VulkanHandleOwner<VkRenderPass, VulkanHandleDeleter<VkRenderPass, VkDevice, vkDestroyRenderPass>> RenderPassOwner;
typedef VulkanHandleOwner<VkPipelineLayout, VulkanHandleDeleter<VkPipelineLayout, VkDevice, vkDestroyPipelineLayout>> PipelineLayoutOwner;
typedef VulkanHandleOwner<VkPipeline, VulkanHandleDeleter<VkPipeline, VkDevice, vkDestroyPipeline>> PipelineOwner;
typedef VulkanHandleOwner<VkDescriptorSetLayout, VulkanHandleDeleter<VkDescriptorSetLayout, VkDevice, vkDestroyDescriptorSetLayout>>
    DescriptorSetLayoutOwner;
typedef VulkanHandleOwner<VkDescriptorPool, VulkanHandleDeleter<VkDescriptorPool, VkDevice, vkDestroyDescriptorPool>> DescriptorPoolOwner;
typedef VulkanHandleOwner<VkSampler, VulkanHandleDeleter<VkSampler, VkDevice, vkDestroySampler>> SamplerOwner;
typedef VulkanHandleOwner<VkCommandPool, VulkanHandleDeleter<VkCommandPool, VkDevice, vkDestroyCommandPool>> CommandPoolOwner;
typedef VulkanHandleOwner<VkFence, VulkanHandleDeleter<VkFence, VkDevice, vkDestroyFence>> FenceOwner;
typedef VulkanHandleOwner<VkSemaphore, VulkanHandleDeleter<VkSemaphore, VkDevice, vkDestroySemaphore>> SemaphoreOwner;
typedef VulkanHandleOwner<VkBuffer, VulkanHandleDeleter<VkBuffer, VkDevice, vkDestroyBuffer>> BufferOwner;
typedef VulkanHandleOwner<VkDeviceMemory, VulkanHandleDeleter<VkDeviceMemory, VkDevice, vkFreeMemory>> MemoryOwner;
typedef VulkanHandleOwner<VkSwapchainKHR, VulkanHandleDeleter<VkSwapchainKHR, VkDevice, vkDestroySwapchainKHR>> SwapchainOwner;
typedef VulkanHandleOwner<VkImageView, VulkanHandleDeleter<VkImageView, VkDevice, vkDestroyImageView>> ImageViewOwner;
typedef VulkanHandleOwner<VkFramebuffer, VulkanHandleDeleter<VkFramebuffer, VkDevice, vkDestroyFramebuffer>> FramebufferOwner;
typedef VulkanHandleOwner<VkImage, VulkanHandleDeleter<VkImage, VkDevice, vkDestroyImage>> ImageOwner;
typedef VulkanHandleOwner<VkDescriptorSet, VulkanDescriptorSetDeleter> DescriptorSetOwner;
typedef VulkanHandleOwner<VkCommandBuffer, VulkanCommandBufferDeleter> CommandBufferOwner;

struct alignas(8) Vec2
{
    float x = 0.0f;
    float y = 0.0f;
};

struct alignas(16) Vec4
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 0.0f;
};

// Matches the primitive mode values used by the fragment shader.
enum class ShapeMode : int32_t
{
    Rect = 0,
    Line = 1,
};

// Push constant block laid out to match the shape fragment shader.
struct ShapeUniform
{
    Vec2 resolution{};
    Vec2 rect_pos{};
    Vec2 rect_size{};
    // Explicitly zeroed alignment padding so geometry batches can be compared byte by byte.
    Vec2 padding{};
    Vec4 radius{};
    Vec4 color{};
    Vec4 border_color{};
    float border_width = 0.0f;
    std::int32_t segments = 1;
    Vec2 line_p0{};
    Vec2 line_p1{};
    float thickness = 0.0f;
    ShapeMode mode = ShapeMode::Rect;
    Vec2 control1{};
    Vec2 control2{};
};

// Push constant block laid out to match the coverage vertex and fragment shaders.
struct CoverageUniform
{
    Vec2 resolution{};
    // Keeps the color at byte 48 of the push constant block.
    std::array<Vec2, 5> padding{};
    Vec4 color{};
};

// Push constant block laid out to match the text vertex and fragment shaders.
struct TextUniform
{
    Vec2 resolution{};
    // When non-zero, the texture fragment shader uses the nearest-neighbor sampler.
    float use_nearest = 0.0f;
    float restrict_source = 0.0f;
    Vec4 text_color{};
    Vec4 uv_bounds{};
};

static_assert(sizeof(CoverageUniform) == 64, "CoverageUniform must match the coverage.* push_constant blocks");
static_assert(offsetof(CoverageUniform, color) == 48, "CoverageUniform::color offset");
static_assert(offsetof(TextUniform, text_color) == 16, "TextUniform::text_color offset");
static_assert(sizeof(ShapeUniform) == 128, "ShapeUniform must match shape.frag push_constant block");
static_assert(offsetof(ShapeUniform, mode) == 108, "ShapeUniform::mode offset");
static_assert(sizeof(TextUniform) == 48, "TextUniform must match the texture push_constant block");

// Converts a framebuffer pixel region to Vulkan's offset and extent.
inline VkRect2D ToVulkanRect(PixelRegion region)
{
    return {{region.x, region.y}, {static_cast<uint32_t>(region.width), static_cast<uint32_t>(region.height)}};
}

// Maps common Vulkan results to the constant names used in diagnostics.
const char* VkResultName(VkResult result) noexcept;

// Validates that a Vulkan call succeeded.
// Throws VulkanError if the return value is not VK_SUCCESS.
void Check(VkResult result, std::string_view operation);

// Retains the Vulkan results of the end and reset operations performed when a command is aborted.
struct CommandCleanup
{
    // Refuses further use when an earlier command cleanup error was left behind.
    void RequireUsable(std::string_view owner) const;
    // Rethrows the primary exception inside a handler, appending the stored cleanup diagnostics.
    [[noreturn]] void Rethrow(std::string_view owner) const;

    // Checks whether ending or resetting the command failed during cleanup.
    bool HasFailed() const noexcept;

    // Builds diagnostic text containing each cleanup result.
    std::string Describe(std::string_view owner) const;
    VkResult end_result = VK_SUCCESS;
    VkResult reset_result = VK_SUCCESS;
};

// Sentinel returned when no memory type matches.
constexpr uint32_t kNoMemoryType = UINT32_MAX;

// Owns a buffer, the device memory bound to it, and an optional CPU mapping.
struct BufferAllocation
{
    // Owns a buffer, the device memory bound to it, and an optional CPU mapping.
    BufferAllocation() = default;
    // Owns a buffer, the device memory bound to it, and an optional CPU mapping.
    BufferAllocation(VkDevice device, VkDeviceSize capacity);
    BufferAllocation(const BufferAllocation&) = delete;
    BufferAllocation& operator=(const BufferAllocation&) = delete;
    // Owns a buffer, the device memory bound to it, and an optional CPU mapping.
    BufferAllocation(BufferAllocation&& other) noexcept;
    BufferAllocation& operator=(BufferAllocation&& other) noexcept;
    ~BufferAllocation();

    // Releases the existing CPU mapping.
    void ReleaseMapping() noexcept;
    // Device memory bound to the buffer; destroyed after buffer.
    MemoryOwner memory;
    // Buffer bound to memory; destroyed before the device memory.
    BufferOwner buffer;
    // Mapped address of host-visible memory; the destructor unmaps it first.
    void* mapped = nullptr;
    VkDevice device = VK_NULL_HANDLE;
    VkDeviceSize capacity = 0;
};

// Finds a memory type that matches both the type bit mask and the required properties.
uint32_t FindMemoryType(VkPhysicalDevice physical, uint32_t type_bits, VkMemoryPropertyFlags props);

// Creates a buffer with device memory that meets the requirements, mapping it when host visible.
BufferAllocation CreateBuffer(VkPhysicalDevice physical, VkDevice device, VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags props);
}
