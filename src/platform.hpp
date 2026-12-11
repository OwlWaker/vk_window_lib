#pragma once

#include <memory>
#include <vector>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/types.hpp>
#include <vk_window_lib/window.hpp>

struct GLFWwindow;

namespace vk_window_lib
{
// The native window hints and its presenter must describe the same path.
enum class WindowPresentationPath
{
    OpaqueSurface,
    TransparentSurface,
    DirectComposition
};
void SetPresentationWindowHints(WindowPresentationPath path);

void* GetNativeWindowHandle(GLFWwindow* window);
// GLFW units per logical point in client coordinates and virtual desktop coordinates.
float GetClientCoordinateScale(GLFWwindow* window);
float GetScreenCoordinateScale();
void SetNativeClientSize(GLFWwindow* window, int width, int height);
void SetNativeClientPosition(GLFWwindow* window, int x, int y);
void SetNativeSizeLimits(GLFWwindow* window, const Window::SizeLimits& limits);

// Queries the native fullscreen state.
bool IsNativeWindowFullscreen(GLFWwindow* window);
std::vector<Application::Display> QueryNativeDisplays();
void SetNativeWindowFullscreen(GLFWwindow* window, std::size_t display_index, bool enabled);
// Determines whether native interactive resizing is active.
bool IsNativeWindowLiveResizing(GLFWwindow* window);

// Converts the platform scroll event to logical points or wheel steps.
Point GetNativeScrollDelta(double x, double y, bool& precise);
// Reads the pointer position of the current mouse event within the window's content area.
// `x` — On success, receives the GLFW x coordinate from left to right.
// `y` — On success, receives the GLFW y coordinate from top to bottom.
// Returns true when the current event belongs to the given window and has a valid pointer position.
bool TryGetPointerEventPosition(GLFWwindow* window, double& x, double& y);
// Resolves the window background to straight sRGB under its effective appearance.
Color GetNativeWindowBackground(GLFWwindow* window);
// Reads the native display scale for logical point to pixel conversion.
float GetNativeDisplayScale(GLFWwindow* window);
// Processes a custom title bar press. Returns true when native dragging consumed the release.
bool HandleNativeTitlebarPress(GLFWwindow* window);

struct TouchObserverRelease
{
    void operator()(void* observer) const noexcept;
};
std::unique_ptr<void, TouchObserverRelease> ObserveNativeTouchInput(GLFWwindow* window);

// Releases an owned native backdrop view on platforms that use one.
struct BackdropRelease
{
    void operator()(void* view) const noexcept;
};

// Applies creation-time appearance options to the native window created by GLFW.
void ConfigureWindowStyle(GLFWwindow* window, const Window::Options& options);
// Installs or removes the native backdrop, preserving the previous effect on failure.
void ApplyNativeBackdrop(GLFWwindow* window, const Window::Backdrop& backdrop, std::unique_ptr<void, BackdropRelease>& current);
}
