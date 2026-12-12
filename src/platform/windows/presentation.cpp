#include <cstdint>
#include <memory>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "vulkan/presentation.hpp"
#include "platform/windows/composition.hpp"
#include "vulkan/surface.hpp"
#include "window.hpp"

namespace vk_window_lib
{
namespace
{
// Only an unavailable compositor permits retrying with a normally redirected HWND.
struct Win32CompositionUnavailable
{
};
}

std::unique_ptr<Window::Impl> Window::Impl::Create(Window& owner, const Window::Options& options)
{
    if (!options.transparent) return std::make_unique<Impl>(owner, options, WindowPresentationPath::OpaqueSurface);

    try
    {
        return std::make_unique<Impl>(owner, options, WindowPresentationPath::NativeComposition);
    }
    catch (const Win32CompositionUnavailable&)
    {
        // Recreate the still-hidden HWND with the redirection bitmap required by a transparent Vulkan surface.
        return std::make_unique<Impl>(owner, options, WindowPresentationPath::TransparentSurface);
    }
}

void SetPresentationWindowHints(WindowPresentationPath path)
{
    CallWindowApi("glfwWindowHint", &glfwWindowHint, GLFW_WIN32_NO_REDIRECTION_BITMAP, path == WindowPresentationPath::NativeComposition);
    CallWindowApi("glfwWindowHint", &glfwWindowHint, GLFW_TRANSPARENT_FRAMEBUFFER, path == WindowPresentationPath::TransparentSurface);
}

std::unique_ptr<WindowPresenter> CreateWindowPresenter(DeviceResources& device, GLFWwindow* window, WindowPresentationPath path, bool vsync)
{
    if (path == WindowPresentationPath::NativeComposition)
    {
        if (std::unique_ptr<Win32Composition> presenter = Win32Composition::TryCreate(device, window, vsync)) return presenter;

        throw Win32CompositionUnavailable{};
    }
    return CreateSurfacePresenter(device, window, path == WindowPresentationPath::TransparentSurface, vsync);
}

VkExtent2D WindowSurface::ChooseExtent(const VkSurfaceCapabilitiesKHR& caps, PixelSize size)
{
    if (caps.currentExtent.width != UINT32_MAX) return caps.currentExtent;

    return ClampSwapchainExtent(caps, size);
}

VkCompositeAlphaFlagBitsKHR WindowSurface::ChooseCompositeAlpha(const VkSurfaceCapabilitiesKHR& caps, bool transparent)
{
    if (!transparent) return ChoosePreferredCompositeAlpha(caps, false);

    if (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR) return VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR;

    if (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR) return VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;

    throw SurfaceError("The Win32 surface has no compatible transparent composition mode");
}
}
