#include "input.hpp"
#include "platform/input.hpp"
#include "platform/window.hpp"

#ifdef VK_WINDOW_LIB_HAS_INTERACTION_CONTEXT
#include <algorithm>
#include <bit>
#include <numbers>
#include <vector>
#include <windows.h>
#include <commctrl.h>
#include <interactioncontext.h>

namespace vk_window_lib
{
namespace
{
// These APIs are newer than the minimum Windows 11 SDK. Opt in per HWND
// only when both contact history and the extended gesture recognizer exist.
using RegisterPad = BOOL(WINAPI*)(HWND, BOOL);
using ReadFrames = BOOL(WINAPI*)(UINT32, UINT32*, UINT32*, POINTER_TOUCH_INFO*);
using ProcessFrames = HRESULT(WINAPI*)(HINTERACTIONCONTEXT, UINT32, UINT32, const POINTER_TYPE_INFO*);
// WM_STOPINERTIA and WM_ENDINERTIA are absent from earlier SDK headers.
constexpr UINT kStopInertia = 0x023B;
constexpr UINT kEndInertia = 0x023C;

struct Touchpad
{
    HWND hwnd;
    WindowEvents& events;
    RegisterPad enable;
    ReadFrames read;
    ProcessFrames process;
    RegisterPad report_inertia;
    HINTERACTIONCONTEXT context = nullptr;
    UINT_PTR timer = 0;
    bool registered = false;
    std::vector<POINTER_TOUCH_INFO> history{};
    std::vector<POINTER_TYPE_INFO> frames{};

    void EndInertia()
    {
        if (!timer) return;
        KillTimer(hwnd, timer);
        timer = 0;
        report_inertia(hwnd, FALSE);
    }

    ~Touchpad()
    {
        EndInertia();
        if (registered) enable(hwnd, FALSE);
        RemoveWindowSubclass(hwnd, Procedure, 1);
        if (context) DestroyInteractionContext(context);
    }

    static void CALLBACK Output(void* data, const INTERACTION_CONTEXT_OUTPUT* output)
    {
        Touchpad& pad = *static_cast<Touchpad*>(data);
        if (output->interactionId != INTERACTION_ID_MANIPULATION) return;
        const INTERACTION_FLAGS flags = output->interactionFlags;
        if ((flags & (INTERACTION_FLAG_CANCEL | INTERACTION_FLAG_END)) || !(flags & INTERACTION_FLAG_INERTIA)) pad.EndInertia();
        else if (!pad.timer && pad.report_inertia)
        {
            pad.timer = SetTimer(pad.hwnd, reinterpret_cast<UINT_PTR>(&pad), 16, nullptr);
            if (pad.timer) pad.report_inertia(pad.hwnd, TRUE);
        }
        if (flags & INTERACTION_FLAG_CANCEL) return;

        const MANIPULATION_TRANSFORM& delta = output->arguments.manipulation.delta;
        const UINT dpi = GetDpiForWindow(pad.hwnd);
        if (dpi && (delta.translationX || delta.translationY))
        {
            const float points = 96.0f / dpi;
            pad.events.OnPreciseScroll({delta.translationX * points, delta.translationY * points});
        }
        if (delta.scale > 0 && delta.scale != 1) pad.events.OnGesture(Input::Event::Type::Magnify, delta.scale - 1);
        if (delta.rotation != 0) pad.events.OnGesture(Input::Event::Type::Rotate, -delta.rotation * 180.0f / std::numbers::pi_v<float>);
    }

    bool Process(UINT32 id)
    {
        POINTER_INFO info{};
        if (!GetPointerInfo(id, &info) || info.pointerType != PT_TOUCHPAD) return false;
        UINT32 count = 0, pointers = 0;
        if (!read(id, &count, &pointers, nullptr) || !count || !pointers) return false;
        history.resize(std::size_t(count) * pointers);
        if (!read(id, &count, &pointers, history.data()) || !count || !pointers || std::size_t(count) * pointers > history.size()) return false;
        frames.resize(std::size_t(count) * pointers);
        for (std::size_t i = 0; i < frames.size(); ++i)
        {
            frames[i].type = PT_TOUCHPAD;
            frames[i].touchInfo = history[i];
        }

        if (FAILED(process(context, count, pointers, frames.data())))
        {
            StopInteractionContext(context);
            return false;
        }
        // Screen coordinates are the stationary pointer anchor. Only himetric
        // coordinates describe individual contacts on the physical pad.
        RECT device{}, screen{};
        if (GetPointerDeviceRects(info.sourceDevice, &device, &screen) && device.right > device.left && device.bottom > device.top)
        {
            // Native history is newest first. Deliver contacts in chronological order.
            for (UINT32 frame = count; frame-- > 0;)
            {
                for (UINT32 index = 0; index < pointers; ++index)
                {
                    const POINTER_INFO& contact = history[std::size_t(frame) * pointers + index].pointerInfo;
                    const POINTER_FLAGS flags = contact.pointerFlags;
                    Input::Event::Type type = Input::Event::Type::TouchMoved;
                    if (flags & POINTER_FLAG_CANCELED) type = Input::Event::Type::TouchCancelled;
                    else if (flags & POINTER_FLAG_DOWN) type = Input::Event::Type::TouchBegan;
                    else if (flags & POINTER_FLAG_UP) type = Input::Event::Type::TouchEnded;
                    const POINT p = contact.ptHimetricLocation;
                    const float x = float(p.x - device.left) / float(device.right - device.left);
                    const float y = float(p.y - device.top) / float(device.bottom - device.top);
                    events.OnTouch(type, {contact.pointerId, Input::TouchSurface::Trackpad, {std::clamp(x, 0.0f, 1.0f), std::clamp(y, 0.0f, 1.0f)}});
                }
            }
        }
        SkipPointerFrameMessages(id);
        return true;
    }

    static LRESULT CALLBACK Procedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data)
    {
        Touchpad& pad = *reinterpret_cast<Touchpad*>(data);
        if (msg == WM_POINTERDOWN || msg == WM_POINTERUPDATE || msg == WM_POINTERUP)
        {
            try
            {
                if (pad.Process(GET_POINTERID_WPARAM(wp))) return 0;
            }
            catch (...)
            {
                // If frame allocation fails, let Windows deliver compatibility wheel messages.
                StopInteractionContext(pad.context);
            }
        }
        if (msg == WM_TIMER && pad.timer && wp == pad.timer)
        {
            if (FAILED(ProcessInertiaInteractionContext(pad.context))) pad.EndInertia();
            return 0;
        }
        if (msg == WM_KILLFOCUS || msg == kStopInertia || msg == kEndInertia)
        {
            pad.EndInertia();
            StopInteractionContext(pad.context);
        }
        return DefSubclassProc(hwnd, msg, wp, lp);
    }

    bool Initialize()
    {
        if (!enable || !read || !process || FAILED(CreateInteractionContext(&context))) return false;
        decltype(INTERACTION_CONTEXT_CONFIGURATION::enable) flags =
            INTERACTION_CONFIGURATION_FLAG_MANIPULATION | INTERACTION_CONFIGURATION_FLAG_MANIPULATION_TRANSLATION_X |
            INTERACTION_CONFIGURATION_FLAG_MANIPULATION_TRANSLATION_Y | INTERACTION_CONFIGURATION_FLAG_MANIPULATION_SCALING |
            INTERACTION_CONFIGURATION_FLAG_MANIPULATION_ROTATION;
        if (report_inertia) flags |= INTERACTION_CONFIGURATION_FLAG_MANIPULATION_TRANSLATION_INERTIA;
        const INTERACTION_CONTEXT_CONFIGURATION config{INTERACTION_ID_MANIPULATION, flags};
        if (FAILED(RegisterOutputCallbackInteractionContext(context, Output, this)) ||
            FAILED(SetInteractionConfigurationInteractionContext(context, 1, &config)) ||
            FAILED(SetPropertyInteractionContext(context, INTERACTION_CONTEXT_PROPERTY_MEASUREMENT_UNITS, 1)) ||
            FAILED(SetPropertyInteractionContext(context, INTERACTION_CONTEXT_PROPERTY_FILTER_POINTERS, FALSE)) ||
            !SetWindowSubclass(hwnd, Procedure, 1, reinterpret_cast<DWORD_PTR>(this)))
            return false;

        registered = enable(hwnd, TRUE) != FALSE;
        return registered;
    }
};
}

void TouchObserverRelease::operator()(void* observer) const noexcept
{
    delete static_cast<Touchpad*>(observer);
}

std::unique_ptr<void, TouchObserverRelease> ObserveNativeTouchInput(GLFWwindow* window)
{
    const HMODULE user = GetModuleHandleW(L"user32.dll");
    const HMODULE ninput = GetModuleHandleW(L"ninput.dll");
    WindowEvents* events = static_cast<WindowEvents*>(glfwGetWindowUserPointer(window));
    if (!user || !ninput || !events) return {};
    // Microsoft documents ordinal 2507 for builds that don't export the API by name.
    FARPROC process = GetProcAddress(ninput, "ProcessPointerFramesInteractionContext2");
    if (!process) process = GetProcAddress(ninput, MAKEINTRESOURCEA(2507));
    std::unique_ptr<Touchpad> pad(new Touchpad{
        static_cast<HWND>(GetNativeWindowHandle(window)), *events, std::bit_cast<RegisterPad>(GetProcAddress(user, "RegisterTouchpadCapableWindow")),
        std::bit_cast<ReadFrames>(GetProcAddress(user, "GetPointerFrameTouchpadInfoHistory")), std::bit_cast<ProcessFrames>(process),
        std::bit_cast<RegisterPad>(GetProcAddress(user, "ReportWindowContentInertia"))});
    if (!pad->Initialize()) return {};
    return std::unique_ptr<void, TouchObserverRelease>(pad.release());
}
}
#else
namespace vk_window_lib
{
void TouchObserverRelease::operator()(void*) const noexcept {}
std::unique_ptr<void, TouchObserverRelease> ObserveNativeTouchInput(GLFWwindow*)
{
    return {};
}
}
#endif
