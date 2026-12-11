#pragma once

#include <memory>
#include <vector>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/types.hpp>
#include <vk_window_lib/window.hpp>

struct GLFWwindow;

namespace vk_window_lib
{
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

// Resolves the window background to straight sRGB under its effective appearance.
Color GetNativeWindowBackground(GLFWwindow* window);
// Reads the native display scale for logical point to pixel conversion.
float GetNativeDisplayScale(GLFWwindow* window);
// Releases an owned native backdrop view on platforms that use one.
struct BackdropRelease
{
    void operator()(void* view) const noexcept;
};

// Applies creation-time appearance options to the native window created by GLFW.
void ConfigureWindowStyle(GLFWwindow* window, const Window::Options& options);
// Installs or removes the native backdrop, preserving the previous effect on failure.
void ApplyNativeBackdrop(GLFWwindow* window, const Window::Backdrop& backdrop, std::unique_ptr<void, BackdropRelease>& current);
Window::BackdropSupport GetNativeBackdropSupport(Window::Backdrop::Material material);
}
