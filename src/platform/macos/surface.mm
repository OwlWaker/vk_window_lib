#import <AppKit/AppKit.h>
#import <QuartzCore/CAMetalLayer.h>
#import <QuartzCore/QuartzCore.h>

#include <vulkan/vulkan_core.h>
#include <vulkan/vulkan_metal.h>

#include "platform/window.hpp"
#include "vulkan/surface.hpp"

namespace vk_window_lib
{
std::vector<const char*> GetSurfaceExtensions()
{
    return {VK_KHR_SURFACE_EXTENSION_NAME, VK_EXT_METAL_SURFACE_EXTENSION_NAME};
}

void WindowSurface::ReleaseDrawable::operator()(void* object) const noexcept
{
    [(id)object release];
}

void WindowSurface::Attach(VkInstance instance, GLFWwindow* window, bool transparent)
{
    @autoreleasepool
    {
        window_ = window;
        NSView* view = [(NSWindow*)GetNativeWindowHandle(window) contentView];

        if (!view) throw WindowError("The window has no content view");

        drawable_.reset([[CAMetalLayer alloc] init]);
        CAMetalLayer* layer = static_cast<CAMetalLayer*>(drawable_.get());

        if (!layer) throw WindowError("Cannot create the CAMetalLayer");

        layer.contentsScale = GetNativeDisplayScale(window);
        view.wantsLayer = YES;
        view.layer = layer;

        handle.SetDeleter({instance});
        VkMetalSurfaceCreateInfoEXT info{};
        info.sType = VK_STRUCTURE_TYPE_METAL_SURFACE_CREATE_INFO_EXT;
        info.pLayer = layer;
        Check(vkCreateMetalSurfaceEXT(instance, &info, nullptr, handle.Put()), "Cannot create the Metal surface");
        layer.pixelFormat = MTLPixelFormatBGRA8Unorm_sRGB;
        layer.framebufferOnly = NO;
        layer.opaque = !transparent;
    }
}

void WindowSurface::OnSwapchainCreated()
{
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    static_cast<CAMetalLayer*>(drawable_.get()).contentsGravity = kCAGravityTopLeft;
    [CATransaction commit];
}

void WindowSurface::SetDrawableSize(PixelSize size)
{
    CAMetalLayer* layer = static_cast<CAMetalLayer*>(drawable_.get());
    CGSize drawable_size = CGSizeZero;

    if (size.width > 0 && size.height > 0) drawable_size = CGSizeMake(size.width, size.height);

    layer.contentsScale = GetNativeDisplayScale(window_);
    layer.drawableSize = drawable_size;
}
}
