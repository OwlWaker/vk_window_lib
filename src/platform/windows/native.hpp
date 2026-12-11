#pragma once

#include <windows.h>

struct GLFWwindow;

namespace vk_window_lib
{
// Private links between the Win32 window procedure, pointer input and swapchain.
void HandleTouchMessage(HWND hwnd, GLFWwindow* window, UINT dpi, UINT message, WPARAM wparam);
void MarkWindowDrawable(GLFWwindow* window);
}
