#pragma once

#include <memory>
#include <optional>

#include <vk_window_lib/types.hpp>

namespace vk_window_lib
{
/**
 * @brief Installs the AppKit application delegate observer.
 * @param wake Function called when a quit request arrives.
 * @return Owning reference released by DestroyApplicationObserver.
 */
void* CreateApplicationObserver(void (*wake)());
/** @brief Restores the original AppKit application delegate and releases the observer. Must be called before GLFW shuts down. */
void DestroyApplicationObserver(void* observer);
/** @brief Reads the application quit flag stored by the observer. */
bool IsApplicationQuitRequested(void* observer);
/** @brief Determines fullscreen from the NSWindow style mask. */
bool IsNativeWindowFullscreen(void* native_window);
/** @brief Determines whether AppKit is in an interactive resize loop. */
bool IsNativeWindowLiveResizing(void* native_window);

/** @brief Queries whether the current AppKit scroll event provides precise deltas. */
bool IsPreciseScrollEvent();
/**
 * @brief Reads the pointer position of the current mouse event within the window's content area.
 * @param[out] x On success, receives the logical x coordinate from left to right.
 * @param[out] y On success, receives the logical y coordinate from top to bottom.
 * @return True when the current event belongs to the given window and has a valid pointer position.
 */
bool TryGetPointerEventPosition(void* native_window, double& x, double& y);
/** @brief Reads the window's backingScaleFactor for logical point to pixel conversion. */
float GetNativeDisplayScale(void* native_window);
/** @brief Lets AppKit drag the given window with the current left-button press. Returns false when fullscreen or when the event does not match. */
bool BeginNativeWindowDrag(void* native_window);
/** @brief Queries whether the current AppKit left-button event is a double click. */
bool IsCurrentEventDoubleClick(void* native_window);
/** @brief Performs maximize (zoom), minimize or nothing according to the system "double-click the title bar" preference. */
void PerformNativeTitlebarDoubleClick(void* native_window);

/** @brief Sends release to an Objective-C reference owned by a C++ owner. */
struct ObjcRelease
{
    void operator()(void* object) const noexcept;
};

/** @brief Removes the backdrop effect from the view hierarchy and releases the Objective-C reference. */
struct BackdropRelease
{
    void operator()(void* view) const noexcept;
};

using MetalLayer = std::unique_ptr<void, ObjcRelease>;

/** @brief Attaches a new CAMetalLayer to GLFW's existing content view and returns an owning reference. */
MetalLayer CreateWindowMetalLayer(void* native_window);
/** @brief Sets the pixel format matching the Vulkan swapchain and the window transparency attributes. */
void ConfigureMetalLayer(void* layer, bool transparent);
/** @brief Keeps the previous frame at its original size during window resize, pinned to the top-left corner. */
void PreserveMetalLayerContentsSize(void* layer);
/** @brief Updates drawableSize from framebuffer pixels and contentsScale separately from the window scale. */
void SetMetalLayerSize(void* layer, int width, int height, void* native_window);


/** @brief Native window style fields applied after GLFW creates the NSWindow. */
struct NativeWindowStyle
{
    bool title_visible = true;
    bool window_controls_visible = true;
    bool full_size_content = false;
    bool decorated = true;
    bool allow_fullscreen = true;
    bool shadow = true;
};

/** @brief Backdrop material values understood by the macOS platform layer. */
enum class NativeBackdropMaterial
{
    None,
    Titlebar,
    Selection,
    Menu,
    Popover,
    Sidebar,
    HeaderView,
    Sheet,
    WindowBackground,
    HudWindow,
    FullScreenUI,
    ToolTip,
    ContentBackground,
    UnderWindowBackground,
    UnderPageBackground,
    Glass,
};

/** @brief Backdrop activation state understood by the macOS platform layer. */
enum class NativeBackdropState
{
    FollowsWindowActiveState,
    Active,
    Inactive,
};

/** @brief Platform-facing window backdrop description. */
struct NativeBackdrop
{
    NativeBackdropMaterial material = NativeBackdropMaterial::None;
    bool within_window = false;
    NativeBackdropState state = NativeBackdropState::FollowsWindowActiveState;
    bool emphasized = false;
    float corner_radius = 0.0f;
    bool clear_glass = false;
    std::optional<Color> tint = std::nullopt;
    bool interactive = false;
};

/**
 * @brief Modifies the creation-time style of an existing NSWindow while keeping GLFW's native view and delegate.
 * @param transparent_framebuffer Whether a transparent framebuffer is used, which determines whether the system title bar is hidden.
 */
void ConfigureWindowStyle(void* native_window, const NativeWindowStyle& style, bool transparent_framebuffer);
/** @brief Creates and inserts a backdrop effect view below the content view. @return Owning reference released by BackdropRelease. */
void* CreateWindowBackdrop(void* native_window, const NativeBackdrop& backdrop);
}
