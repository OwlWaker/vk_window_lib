#include <vulkan/vulkan_core.h>

#include "input.hpp"
#include "platform/windows/native.hpp"
#include "vulkan/surface.hpp"

namespace vk_window_lib
{
// A Win32 Vulkan surface borrows the HWND and needs no additional drawable.
void WindowSurface::ReleaseDrawable::operator()(void*) const noexcept {}

std::vector<const char*> GetSurfaceExtensions()
{
    uint32_t count = 0;
    const char** names = glfwGetRequiredInstanceExtensions(&count);
    if (!names || !count)
    {
        (void)glfwGetError(nullptr);
        throw SurfaceError("No Vulkan Win32 surface extensions are available");
    }
    return {names, names + count};
}

void WindowSurface::Attach(VkInstance instance, GLFWwindow* window, bool transparent)
{
    if (transparent && !CallWindowApi("glfwGetWindowAttrib", &glfwGetWindowAttrib, window, GLFW_TRANSPARENT_FRAMEBUFFER))
    {
        throw SurfaceError("Window composition does not support framebuffer transparency");
    }
    window_ = window;
    handle.SetDeleter({instance});
    const VkResult result = glfwCreateWindowSurface(instance, window, nullptr, handle.Put());

    if (result != VK_SUCCESS) (void)glfwGetError(nullptr);

    Check(result, "Cannot create the Win32 surface");
}

void WindowSurface::SetDrawableSize(PixelSize) {}
void WindowSurface::OnSwapchainCreated()
{
    MarkWindowDrawable(window_);
}
}
