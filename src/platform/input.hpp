#pragma once

#include <memory>

#include <vk_window_lib/input.hpp>

struct GLFWwindow;

namespace vk_window_lib
{
// The caller has already validated the button and the owning thread.
bool IsNativeMouseButtonSupported(Input::MouseButton button) noexcept;
// Converts the platform scroll event to logical points or wheel steps.
Point GetNativeScrollDelta(double x, double y, bool& precise);
// Reads the pointer position of the current mouse event within the window's content area.
// `x` — On success, receives the GLFW x coordinate from left to right.
// `y` — On success, receives the GLFW y coordinate from top to bottom.
// Returns true when the current event belongs to the given window and has a valid pointer position.
bool TryGetPointerEventPosition(GLFWwindow* window, double& x, double& y);
// Processes a custom title bar press. Returns true when native dragging consumed the release.
bool HandleNativeTitlebarPress(GLFWwindow* window);

struct TouchObserverRelease
{
    void operator()(void* observer) const noexcept;
};
std::unique_ptr<void, TouchObserverRelease> ObserveNativeTouchInput(GLFWwindow* window);
}
