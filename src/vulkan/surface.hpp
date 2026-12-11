#pragma once

#include <memory>
#include <vector>

#include "vulkan/common.hpp"

struct GLFWwindow;

namespace vk_window_lib
{
struct DeviceResources;
class WindowPresenter;

// The Vulkan surface is released before the native drawable that backs it.
struct WindowSurface
{
    void Attach(VkInstance instance, GLFWwindow* window, bool transparent);
    void SetDrawableSize(PixelSize size);
    void OnSwapchainCreated();
    static VkExtent2D ChooseExtent(const VkSurfaceCapabilitiesKHR& caps, PixelSize size);
    static VkCompositeAlphaFlagBitsKHR ChooseCompositeAlpha(const VkSurfaceCapabilitiesKHR& caps, bool transparent);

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
};

std::vector<const char*> GetSurfaceExtensions();
VkExtent2D ClampSwapchainExtent(const VkSurfaceCapabilitiesKHR& caps, PixelSize size);
VkCompositeAlphaFlagBitsKHR ChoosePreferredCompositeAlpha(const VkSurfaceCapabilitiesKHR& caps, bool transparent);
std::unique_ptr<WindowPresenter> CreateSurfacePresenter(DeviceResources& device, GLFWwindow* window, bool transparent, bool vsync);
}
