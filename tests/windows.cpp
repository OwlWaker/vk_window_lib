// Exercise the same include order as a Win32 application.
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>

#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <type_traits>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/image.hpp>
#include <vk_window_lib/window.hpp>
#include "input.hpp"

using namespace vk_window_lib;
static_assert(std::is_member_function_pointer_v<decltype(&Frame::DrawText)>);

namespace
{
void Check(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

void CheckInput()
{
    glfwDefaultWindowHints();
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    std::unique_ptr<GLFWwindow, decltype(&glfwDestroyWindow)> handle(glfwCreateWindow(100, 100, "Input test", nullptr, nullptr), glfwDestroyWindow);
    Check(handle != nullptr, "GLFW input window");
    WindowEvents events(handle.get(), 64);
    events.OnPreciseScroll({1.25f, -2.5f});
    events.OnScroll(0.5, -1);
    events.PublishSnapshot();
    const Input::ScrollDelta scroll = events.input.GetSnapshot().GetScrollDelta();
    Check(scroll.precise_points.x == 1.25f && scroll.precise_points.y == -2.5f, "precise input units");
    Check(scroll.wheel_steps.x == 0.5f && scroll.wheel_steps.y == -1, "fractional wheel units");

    using Type = Input::Event::Type;
    using Surface = Input::TouchSurface;
    events.OnTouch(Type::TouchBegan, {1, Surface::Screen, {0, 0}});
    events.OnTouch(Type::TouchBegan, {1, Surface::Trackpad, {0.5f, 0.5f}});
    events.OnTouch(Type::TouchBegan, {2, Surface::Screen, {10, 0}});
    events.OnTouch(Type::TouchMoved, {2, Surface::Screen, {20, 0}});
    events.OnTouch(Type::TouchMoved, {2, Surface::Screen, {0, 20}});
    events.OnTouch(Type::TouchMoved, {1, Surface::Trackpad, {0.25f, 0.5f}});
    events.OnFocus(GLFW_FALSE);
    int began = 0, cancelled = 0, magnified = 0, rotated = 0;
    Input::Event e{};
    while (events.NextEvent(e))
    {
        if (e.type == Type::TouchBegan) ++began;
        if (e.type == Type::TouchCancelled) ++cancelled;
        if (e.type == Type::Magnify)
        {
            ++magnified;
            Check(e.gesture_delta == 1, "pinch scale");
        }
        if (e.type == Type::Rotate)
        {
            ++rotated;
            Check(std::abs(e.gesture_delta + 90) < 0.001f, "rotation direction");
        }
    }
    Check(began == 3 && cancelled == 3 && magnified == 1 && rotated == 1, "mixed touch surfaces");
    Application::GamepadSnapshot snapshot{};
    snapshot.mapped_buttons[0] = true;
    Check(snapshot.IsButtonMapped(Application::GamepadButton::A) && !snapshot.IsButtonMapped(Application::GamepadButton::Guide),
          "gamepad capabilities");
}

void CheckFrame(Window& window, const WindowFrameOptions& options, COLORREF expected)
{
    Canvas& canvas = window.GetCanvas();
    FrameResult result = FrameResult::Retry;
    for (int i = 0; i < 5 && result == FrameResult::Retry; ++i)
        result = canvas.Render(options, [](Frame&) {});
    Check(result == FrameResult::Submitted, "frame submission");
    const Image pixel = canvas.ReadPixels({0, 0, 1, 1});
    Check(pixel.rgba8.size() == 4 && std::abs(int(pixel.rgba8[0]) - GetRValue(expected)) <= 1 &&
              std::abs(int(pixel.rgba8[1]) - GetGValue(expected)) <= 1 && std::abs(int(pixel.rgba8[2]) - GetBValue(expected)) <= 1 &&
              pixel.rgba8[3] == 255,
          "background readback");
}

void CheckWindow(Window::Options options)
{
    Window window(options);
    const HWND hwnd = static_cast<HWND>(window.GetNativeHandle());
    Check(!window.IsMinimized() && !window.IsMaximized(), "initial state");
    window.Restore();
    Check(!window.IsVisible(), "Restore showed a hidden window");
    Check(window.GetInput().IsMouseButtonSupported(Input::MouseButton::Button5) &&
              !window.GetInput().IsMouseButtonSupported(Input::MouseButton::Button6),
          "mouse button capabilities");
    std::cout << "Trackpad observer = " << window.GetInput().IsTrackpadInputSupported() << '\n';

    HIGHCONTRASTW contrast{};
    contrast.cbSize = sizeof(contrast);
    Check(SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) != FALSE, "contrast query");
    DWORD light = 1, size = sizeof(light);
    const bool dark = !(contrast.dwFlags & HCF_HIGHCONTRASTON) &&
                      RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme",
                                   RRF_RT_REG_DWORD, nullptr, &light, &size) == ERROR_SUCCESS &&
                      !light;
    COLORREF expected = RGB(32, 32, 32);

    if (!dark) expected = GetSysColor(COLOR_WINDOW);

    BOOL title_dark = FALSE;
    Check(SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &title_dark, sizeof(title_dark))) && (title_dark != FALSE) == dark,
          "DWM title bar");
    std::cout << "Dark title = " << title_dark << ", background = " << window.GetDefaultBackground().r << '\n';
    window.ShowWithoutActivating();
    CheckFrame(window, {}, expected);
    ValidateRect(hwnd, nullptr);
    SendMessageW(hwnd, WM_THEMECHANGED, 0, 0);
    Check(GetUpdateRect(hwnd, nullptr, FALSE) != FALSE, "theme change did not request a redraw");
    SendMessageW(hwnd, WM_SETTINGCHANGE, 0, 0);
    CheckFrame(window, {.background = Color{1, 0, 0, 1}}, RGB(255, 0, 0));
    CheckFrame(window, {}, expected);
    window.Hide();
}

void CheckBackdrop(Window::Options options)
{
    options.transparent = true;
    Window window(options);
    Check(window.GetDefaultBackground().a == 0, "transparent clear");
    using Material = Window::Backdrop::Material;
    using Effect = Window::BackdropSupport::Effect;
    for (Material material : {Material::Glass, Material::Menu, Material::Sidebar, Material::Titlebar, Material::None})
    {
        Window::Backdrop request;
        request.material = material;
        request.corner_radius = 47;
        window.SetBackdrop(request);
        const Window::BackdropSupport support = window.GetBackdropSupport();
        const bool acrylic = material == Material::Glass || material == Material::Menu;
        const bool none = material == Material::None;
        Check(support.effect == (none ? Effect::None : acrylic ? Effect::DesktopAcrylic : Effect::Mica), "effect mapping");
        Check(!support.corner_radius && !support.tint && !support.interactive && !support.within_window && !support.emphasized &&
                  !support.clear_glass && !support.state,
              "DWM options");
        Check(window.GetBackdrop().corner_radius == 47 && window.GetBackdrop().material == material, "request lost");
        DWM_SYSTEMBACKDROP_TYPE actual{};
        Check(SUCCEEDED(DwmGetWindowAttribute(static_cast<HWND>(window.GetNativeHandle()), DWMWA_SYSTEMBACKDROP_TYPE, &actual, sizeof(actual))) &&
                  actual == (none      ? DWMSBT_NONE
                             : acrylic ? DWMSBT_TRANSIENTWINDOW
                                       : DWMSBT_MAINWINDOW),
              "DWM effect");
    }
}
}

int main()
try
{
    Application app;
    Window::Options options;
    options.visible = options.focus_on_show = false;
    options.width = 180;
    options.height = 120;
    options.position = Point{-30000, -30000};
    CheckWindow(options);
    CheckBackdrop(options);
    CheckInput();
    const Image image{{2, 1}, {32, 64, 128, 128, 9, 8, 7, 0}};
    Check(Image::Decode(image.EncodePng()).rgba8 == image.rgba8, "PNG alpha round trip");
}
catch (const std::exception& e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
