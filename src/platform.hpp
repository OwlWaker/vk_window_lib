#pragma once

#include <memory>

#include <vk_window_lib/types.hpp>
#include <vk_window_lib/window.hpp>

namespace vk_window_lib
{
// Determines fullscreen from the NSWindow style mask.
bool IsNativeWindowFullscreen(void* native_window);
// Determines whether AppKit is in an interactive resize loop.
bool IsNativeWindowLiveResizing(void* native_window);

// Queries whether the current AppKit scroll event provides precise deltas.
bool IsPreciseScrollEvent();
// Reads the pointer position of the current mouse event within the window's content area.
// `x` — On success, receives the logical x coordinate from left to right.
// `y` — On success, receives the logical y coordinate from top to bottom.
// Returns true when the current event belongs to the given window and has a valid pointer position.
bool TryGetPointerEventPosition(void* native_window, double& x, double& y);
// Resolves the window background to straight sRGB under its effective appearance.
Color GetNativeWindowBackground(void* native_window);
// Reads the window's backingScaleFactor for logical point to pixel conversion.
float GetNativeDisplayScale(void* native_window);
// Lets AppKit drag the given window with the current left-button press. Returns false when fullscreen or when the event does not match.
bool BeginNativeWindowDrag(void* native_window);
// Queries whether the current AppKit left-button event is a double click.
bool IsCurrentEventDoubleClick(void* native_window);
// Performs maximize (zoom), minimize or nothing according to the system "double-click the title bar" preference.
void PerformNativeTitlebarDoubleClick(void* native_window);

// Sends release to an Objective-C reference owned by a C++ owner.
struct ObjcRelease
{
    void operator()(void* object) const noexcept;
};

// Removes the backdrop effect from the view hierarchy and releases the Objective-C reference.
struct BackdropRelease
{
    void operator()(void* view) const noexcept;
};

typedef std::unique_ptr<void, ObjcRelease> MetalLayer;

// Attaches a new CAMetalLayer to GLFW's existing content view and returns an owning reference.
MetalLayer CreateWindowMetalLayer(void* native_window);
// Sets the pixel format matching the Vulkan swapchain and the window transparency attributes.
void ConfigureMetalLayer(void* layer, bool transparent);
// Keeps the previous frame at its original size during window resize, pinned to the top-left corner.
void PreserveMetalLayerContentsSize(void* layer);
// Updates drawableSize from framebuffer pixels and contentsScale separately from the window scale.
void SetMetalLayerSize(void* layer, int width, int height, void* native_window);

// Applies creation-time appearance options to the NSWindow created by GLFW.
void ConfigureWindowStyle(void* native_window, const Window::Options& options);
// Creates and inserts a backdrop effect view below the content view.
// Returns an owning reference released by BackdropRelease.
void* CreateWindowBackdrop(void* native_window, const Window::Backdrop& backdrop);
}
