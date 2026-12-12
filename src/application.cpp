#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/errors.hpp>

#include "input.hpp"
#include "platform/window.hpp"
#include "runtime.hpp"
#include "text.hpp"

namespace vk_window_lib
{
struct Application::Impl
{
    Runtime runtime;
};

Application::Application() : impl_(std::make_unique<Impl>()) {}

Application::~Application()
{
    if (!impl_->runtime.IsMainThread())
    {
        std::fputs("vk_window_lib: Destroy Application on the thread that created it.\n", stderr);
        std::terminate();
    }

    EventDispatchScope::RequireApplicationDestructionAllowed();
}

void Application::Run(const std::function<bool()>& frame)
{
    if (!frame) throw ArgumentError("Frame callback must be callable");

    while (true)
    {
        PumpEvents();

        if (!frame()) return;
    }
}

void Application::PumpEvents()
{
    impl_->runtime.PumpEventsAndPublishInput();
}

void Application::WaitEvents() const
{
    impl_->runtime.WaitEvents(std::nullopt);
}

void Application::WaitEvents(double seconds) const
{
    if (!std::isfinite(seconds) || seconds <= 0) throw ArgumentError("Event wait duration must be finite and positive");

    impl_->runtime.WaitEvents(seconds);
}

void Application::Wake() noexcept
{
    glfwPostEmptyEvent();
    (void)glfwGetError(nullptr);
}

double Application::Now()
{
    return CallWindowApi("glfwGetTime", &glfwGetTime);
}

std::optional<Application::Display> Application::GetPrimaryDisplay() const
{
    std::vector<Display> displays = GetDisplays();

    if (displays.empty()) return std::nullopt;

    return std::move(displays.front());
}

std::vector<Application::Display> Application::GetDisplays() const
{
    impl_->runtime.RequireMainThread();
    return QueryNativeDisplays();
}

ButtonState Application::GamepadSnapshot::GetState(GamepadButton button) const
{
    const std::size_t index = static_cast<std::size_t>(button);

    if (index >= buttons.size()) throw ArgumentError("Invalid gamepad button");

    return buttons[index];
}

bool Application::GamepadSnapshot::IsButtonMapped(GamepadButton button) const
{
    const std::size_t index = static_cast<std::size_t>(button);
    if (index >= mapped_buttons.size()) throw ArgumentError("Invalid gamepad button");
    return mapped_buttons[index];
}

float Application::GamepadSnapshot::GetAxis(GamepadAxis axis) const
{
    const std::size_t index = static_cast<std::size_t>(axis);

    if (index >= axes.size()) throw ArgumentError("Invalid gamepad axis");

    return axes[index];
}

std::span<const Application::GamepadSnapshot> Application::GetGamepadSnapshots() const
{
    return impl_->runtime.GetGamepadSnapshots();
}

std::optional<std::string> Application::GetClipboardText() const
{
    impl_->runtime.RequireMainThread();
    try
    {
        const char* text = CallWindowApi("glfwGetClipboardString", &glfwGetClipboardString, nullptr);

        if (text) return std::string(text);
    }
    catch (const WindowError& error)
    {
        if (error.GetCode() != GLFW_FORMAT_UNAVAILABLE) throw;
    }
    return std::nullopt;
}

void Application::SetClipboardText(std::string_view text) const
{
    impl_->runtime.RequireMainThread();
    std::string copy(text);
    const char* cursor = copy.data();
    const char* end = cursor + copy.size();
    while (cursor != end)
    {
        unsigned int codepoint = 0;
        const char* next = DecodeUtf8(cursor, end, &codepoint);

        const bool invalid = codepoint == 0xfffd && std::string_view(cursor, next) != "\xef\xbf\xbd";

        if (!codepoint || invalid) throw ArgumentError("Clipboard text must be UTF-8 without NUL");

        cursor = next;
    }
    CallWindowApi("glfwSetClipboardString", &glfwSetClipboardString, nullptr, copy.c_str());
}

namespace
{
bool dispatching_events = false;

void RequireIdleEventLoop()
{
    if (dispatching_events || RenderCallbackScope::IsActive()) throw StateError("Cannot pump or wait during event dispatch or a Render callback");
}
}

EventDispatchScope::EventDispatchScope() noexcept : was_dispatching_(std::exchange(dispatching_events, true)) {}

EventDispatchScope::~EventDispatchScope()
{
    dispatching_events = was_dispatching_;
}

void EventDispatchScope::RequireWindowDestructionAllowed() noexcept
{
    if (!dispatching_events) return;

    std::fputs("vk_window_lib: Destroy Window after native event dispatch. Handle CloseRequested in the main loop.\n", stderr);
    std::terminate();
}

void EventDispatchScope::RequireApplicationDestructionAllowed() noexcept
{
    if (!dispatching_events) return;

    std::fputs("vk_window_lib: Destroy Application after native event dispatch.\n", stderr);
    std::terminate();
}

struct Runtime::State
{
    State()
    {
        if (!glfwInit())
        {
            CheckWindowApi("glfwInit");
            throw WindowError("Cannot initialize GLFW");
        }
        try
        {
            CheckWindowApi("glfwInit");
        }
        catch (...)
        {
            glfwTerminate();
            throw;
        }
    }
    ~State()
    {
        glfwTerminate();
    }

    struct RegisteredWindow
    {
        std::reference_wrapper<WindowEvents> events;
        std::function<void()> synchronize_drawable_size;

        void FinishEventPump(std::exception_ptr& first_error) const noexcept
        {
            try
            {
                synchronize_drawable_size();
            }
            catch (...)
            {
                if (!first_error) first_error = std::current_exception();
            }

            // Leave this window's deferred callback error queued if this event pump already has an error to report.
            if (!first_error) first_error = events.get().TakeEventError();
        }
    };
    // GLFW can recycle a slot between two pumps, even for a device with exactly the same name.
    inline static std::array<std::uint64_t, GLFW_JOYSTICK_LAST + 1> connection_generation{};
    std::array<std::uint64_t, GLFW_JOYSTICK_LAST + 1> sampled_generation{};
    std::vector<Application::GamepadSnapshot> gamepads;

    bool tracking_gamepads = false;

    void PublishGamepads()
    {
        if (!tracking_gamepads)
        {
            CallWindowApi(
                "glfwSetJoystickCallback", &glfwSetJoystickCallback, +[](int id, int) { ++connection_generation[static_cast<std::size_t>(id)]; });
            tracking_gamepads = true;
        }
        std::vector<Application::GamepadSnapshot> next;
        std::array<std::uint64_t, GLFW_JOYSTICK_LAST + 1> generations = sampled_generation;
        for (int id = GLFW_JOYSTICK_1; id <= GLFW_JOYSTICK_LAST; ++id)
        {
            const std::size_t slot = static_cast<std::size_t>(id);
            const std::uint64_t generation = connection_generation[slot];
            GLFWgamepadstate sample{};

            if (!CallWindowApi("glfwGetGamepadState", &glfwGetGamepadState, id, &sample)) continue;

            const char* name = CallWindowApi("glfwGetGamepadName", &glfwGetGamepadName, id);

            if (!name || generation != connection_generation[slot]) continue;

            Application::GamepadSnapshot& pad = next.emplace_back();
            pad.id = id;
            pad.name = name;
            static_assert(static_cast<int>(Application::GamepadButton::Count) == GLFW_GAMEPAD_BUTTON_LAST + 1);
            static_assert(static_cast<int>(Application::GamepadAxis::Count) == GLFW_GAMEPAD_AXIS_LAST + 1);
            std::ranges::copy(sample.axes, pad.axes.begin());
            const unsigned int button_mask = CallWindowApi("glfwGetGamepadButtonMask", &glfwGetGamepadButtonMask, id);
            const std::vector<Application::GamepadSnapshot>::iterator previous = std::ranges::find(gamepads, id, &Application::GamepadSnapshot::id);
            const bool continuous = previous != gamepads.end() && generation == sampled_generation[slot];
            for (std::size_t i = 0; i < pad.buttons.size(); ++i)
            {
                pad.mapped_buttons[i] = (button_mask & (1u << i)) != 0;
                const bool down = sample.buttons[i] == GLFW_PRESS;
                pad.buttons[i].down = down;
                if (continuous)
                {
                    pad.buttons[i].pressed = down && !previous->buttons[i].down;
                    pad.buttons[i].released = !down && previous->buttons[i].down;
                }
            }
            generations[slot] = generation;
        }
        gamepads.swap(next);
        sampled_generation = generations;
    }

    std::vector<RegisteredWindow> windows;
    std::weak_ptr<VulkanSharedResources> shared_vulkan_resources;
    const std::thread::id owner_thread = std::this_thread::get_id();
};

Runtime::Runtime()
{
    // The global entry point looks up the runtime through a weak reference; the windows and Application determine its actual lifetime.
    static std::mutex mutex;
    static std::weak_ptr<State> current;
    const std::lock_guard lock(mutex);
    state_ = current.lock();
    if (state_ && std::this_thread::get_id() != state_->owner_thread)
    {
        throw ThreadError("Window events must be used on the main thread");
    }
    if (!state_)
    {
        state_ = std::make_shared<State>();
        current = state_;
    }
}

std::shared_ptr<VulkanSharedResources> Runtime::AcquireSharedVulkanResources() const
{
    return state_->shared_vulkan_resources.lock();
}

void Runtime::PublishSharedVulkanResources(std::shared_ptr<VulkanSharedResources> resources)
{
    state_->shared_vulkan_resources = std::move(resources);
}

uint64_t Runtime::NextDeviceGeneration()
{
    // Device generations identify handles across runtime-state recreation, so keep the counter process-wide.
    static std::atomic<uint64_t> next_generation{1};
    return next_generation.fetch_add(1, std::memory_order_relaxed);
}

void Runtime::RegisterWindow(WindowEvents& events, std::function<void()> synchronize_drawable_size)
{
    RequireMainThread();
    state_->windows.push_back({events, std::move(synchronize_drawable_size)});
}

void Runtime::RequireMainThread() const
{
    if (std::this_thread::get_id() != state_->owner_thread) throw ThreadError("Window events must be used on the main thread");
}

bool Runtime::IsMainThread() const noexcept
{
    return std::this_thread::get_id() == state_->owner_thread;
}

void Runtime::UnregisterWindow(WindowEvents& events) noexcept
{
    const std::vector<State::RegisteredWindow>::iterator entry =
        std::ranges::find_if(state_->windows, [&](const State::RegisteredWindow& window) { return &window.events.get() == &events; });

    if (entry != state_->windows.end()) state_->windows.erase(entry);
}

void Runtime::WaitEvents(std::optional<double> timeout) const
{
    RequireMainThread();
    RequireIdleEventLoop();
    const EventDispatchScope dispatch;

    if (!timeout) CallWindowApi("glfwWaitEvents", &glfwWaitEvents);

    else CallWindowApi("glfwWaitEventsTimeout", &glfwWaitEventsTimeout, *timeout);
}

std::span<const Application::GamepadSnapshot> Runtime::GetGamepadSnapshots() const
{
    RequireMainThread();
    return state_->gamepads;
}

void Runtime::PumpEventsAndPublishInput() const
{
    RequireMainThread();
    RequireIdleEventLoop();
    const EventDispatchScope dispatch;
    std::exception_ptr first_error;
    try
    {
        CallWindowApi("glfwPollEvents", &glfwPollEvents);
    }
    catch (...)
    {
        first_error = std::current_exception();
    }
    try
    {
        state_->PublishGamepads();
    }
    catch (...)
    {
        if (!first_error) first_error = std::current_exception();
    }
    // Publish all snapshots first so a size synchronization or callback failure in one window cannot block input for the others.
    for (const State::RegisteredWindow& window : state_->windows)
    {
        try
        {
            window.events.get().PublishSnapshot();
        }
        catch (...)
        {
            if (!first_error) first_error = std::current_exception();
        }
    }
    for (const State::RegisteredWindow& window : state_->windows)
    {
        window.FinishEventPump(first_error);
    }

    if (first_error) std::rethrow_exception(first_error);
}

void CheckWindowApi(const char* operation)
{
    const char* description = nullptr;
    const int code = glfwGetError(&description);
    if (code != GLFW_NO_ERROR)
    {
        const char* message = description;

        if (!message) message = "Unknown window error";

        throw WindowError(std::string(operation) + ": " + message + " (GLFW " + std::to_string(code) + ")", code);
    }
}

}
