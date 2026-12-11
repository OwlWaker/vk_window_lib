#include <memory>
#include <span>
#include <vector>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "platform.hpp"
#include "vulkan/device.hpp"
#include "vulkan/presentation.hpp"
#include "vulkan/surface.hpp"
#include "window.hpp"

namespace vk_window_lib
{
std::unique_ptr<Window::Impl> Window::Impl::Create(Window& owner, const Window::Options& options)
{
    auto path = WindowPresentationPath::OpaqueSurface;

    if (options.transparent) path = WindowPresentationPath::TransparentSurface;

    return std::make_unique<Impl>(owner, options, path);
}

void SetPresentationWindowHints(WindowPresentationPath path)
{
    CallWindowApi("glfwWindowHint", &glfwWindowHint, GLFW_TRANSPARENT_FRAMEBUFFER, path == WindowPresentationPath::TransparentSurface);
}

std::unique_ptr<WindowPresenter> CreateWindowPresenter(DeviceResources& device, GLFWwindow* window, WindowPresentationPath path, bool vsync)
{
    return CreateSurfacePresenter(device, window, path == WindowPresentationPath::TransparentSurface, vsync);
}

void AppendNativeDeviceExtensions(VkPhysicalDevice, std::span<const VkExtensionProperties>, std::vector<const char*>&) {}

VkExtent2D WindowSurface::ChooseExtent(const VkSurfaceCapabilitiesKHR& caps, PixelSize size)
{
    // During live resize, the GLFW notification can precede the Core Animation layer bounds change.
    return ClampSwapchainExtent(caps, size);
}

VkCompositeAlphaFlagBitsKHR WindowSurface::ChooseCompositeAlpha(const VkSurfaceCapabilitiesKHR& caps, bool transparent)
{
    return ChoosePreferredCompositeAlpha(caps, transparent);
}
}
