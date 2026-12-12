#include <cstdint>
#include <exception>
#include <string>
#include <string_view>
#include <utility>

#include <vk_window_lib/errors.hpp>

#include "vulkan/common.hpp"

namespace vk_window_lib::detail
{
// Attaches backend cleanup diagnostics to a library error without exposing the storage in the public ABI.
struct ErrorAccess
{
    static void SetCleanupMessage(Error& error, std::string message)
    {
        error.cleanup_message_ = std::move(message);
    }
};
}

namespace vk_window_lib
{
const char* VkResultName(VkResult result) noexcept
{
    switch (result)
    {
    case VK_SUCCESS: return "VK_SUCCESS";
    case VK_NOT_READY: return "VK_NOT_READY";
    case VK_TIMEOUT: return "VK_TIMEOUT";
    case VK_EVENT_SET: return "VK_EVENT_SET";
    case VK_EVENT_RESET: return "VK_EVENT_RESET";
    case VK_INCOMPLETE: return "VK_INCOMPLETE";
    case VK_ERROR_OUT_OF_HOST_MEMORY: return "VK_ERROR_OUT_OF_HOST_MEMORY";
    case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
    case VK_ERROR_INITIALIZATION_FAILED: return "VK_ERROR_INITIALIZATION_FAILED";
    case VK_ERROR_DEVICE_LOST: return "VK_ERROR_DEVICE_LOST";
    case VK_ERROR_MEMORY_MAP_FAILED: return "VK_ERROR_MEMORY_MAP_FAILED";
    case VK_ERROR_LAYER_NOT_PRESENT: return "VK_ERROR_LAYER_NOT_PRESENT";
    case VK_ERROR_EXTENSION_NOT_PRESENT: return "VK_ERROR_EXTENSION_NOT_PRESENT";
    case VK_ERROR_FEATURE_NOT_PRESENT: return "VK_ERROR_FEATURE_NOT_PRESENT";
    case VK_ERROR_INCOMPATIBLE_DRIVER: return "VK_ERROR_INCOMPATIBLE_DRIVER";
    case VK_ERROR_TOO_MANY_OBJECTS: return "VK_ERROR_TOO_MANY_OBJECTS";
    case VK_ERROR_FORMAT_NOT_SUPPORTED: return "VK_ERROR_FORMAT_NOT_SUPPORTED";
    case VK_ERROR_FRAGMENTED_POOL: return "VK_ERROR_FRAGMENTED_POOL";
    case VK_ERROR_OUT_OF_POOL_MEMORY: return "VK_ERROR_OUT_OF_POOL_MEMORY";
    case VK_ERROR_SURFACE_LOST_KHR: return "VK_ERROR_SURFACE_LOST_KHR";
    case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR: return "VK_ERROR_NATIVE_WINDOW_IN_USE_KHR";
    case VK_SUBOPTIMAL_KHR: return "VK_SUBOPTIMAL_KHR";
    case VK_ERROR_OUT_OF_DATE_KHR: return "VK_ERROR_OUT_OF_DATE_KHR";
    default: return "VK_RESULT_UNKNOWN";
    }
}

[[noreturn]] static void ThrowVulkanFailure(const std::string& message, VkResult result)
{
    if (result == VK_ERROR_DEVICE_LOST) throw DeviceLostError(message, static_cast<std::int32_t>(result));

    throw VulkanError(message, static_cast<std::int32_t>(result));
}

void Check(VkResult result, std::string_view operation)
{
    if (result == VK_SUCCESS) return;

    ThrowVulkanFailure(std::string(operation) + " (" + VkResultName(result) + ", VkResult " + std::to_string(static_cast<int32_t>(result)) + ")",
                       result);
}

bool CommandCleanup::HasFailed() const noexcept
{
    return end_result != VK_SUCCESS || reset_result != VK_SUCCESS;
}

std::string CommandCleanup::Describe(std::string_view owner) const
{
    std::string detail(owner);
    detail += " cancellation failed";
    if (end_result != VK_SUCCESS)
    {
        detail +=
            "; vkEndCommandBuffer: " + std::string(VkResultName(end_result)) + " (VkResult " + std::to_string(static_cast<int32_t>(end_result)) + ")";
    }
    if (reset_result != VK_SUCCESS)
    {
        detail += "; vkResetCommandBuffer: " + std::string(VkResultName(reset_result)) + " (VkResult " +
                  std::to_string(static_cast<int32_t>(reset_result)) + ")";
    }
    return detail;
}

void CommandCleanup::RequireUsable(std::string_view owner) const
{
    if (!HasFailed()) return;

    VkResult result = reset_result;

    if (end_result != VK_SUCCESS) result = end_result;

    if (end_result == VK_ERROR_DEVICE_LOST || reset_result == VK_ERROR_DEVICE_LOST) result = VK_ERROR_DEVICE_LOST;

    ThrowVulkanFailure(Describe(owner), result);
}

[[noreturn]] void CommandCleanup::Rethrow(std::string_view owner) const
{
    const std::exception_ptr original = std::current_exception();

    if (!HasFailed()) std::rethrow_exception(original);

    try
    {
        std::rethrow_exception(original);
    }
    catch (Error& error)
    {
        try
        {
            detail::ErrorAccess::SetCleanupMessage(error, std::string(error.what()) + "; " + Describe(owner));
        }
        catch (...)
        {
            std::rethrow_exception(original);
        }
        throw;
    }
    catch (...)
    {
        std::rethrow_exception(original);
    }
}
}
