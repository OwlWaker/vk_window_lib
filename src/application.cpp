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
#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/errors.hpp>

#include "input.hpp"
#include "runtime.hpp"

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

Rect Application::GetPrimaryWorkArea()
{
    auto* monitor = CallWindowApi("glfwGetPrimaryMonitor", &glfwGetPrimaryMonitor);

    if (!monitor) throw WindowError("Cannot query the primary monitor");

    int x = 0, y = 0, width = 0, height = 0;
    CallWindowApi("glfwGetMonitorWorkarea", &glfwGetMonitorWorkarea, monitor, &x, &y, &width, &height);

    if (width <= 0 || height <= 0) throw WindowError("Invalid primary monitor work area");

    return {static_cast<float>(x), static_cast<float>(y), static_cast<float>(width), static_cast<float>(height)};
}

std::optional<int> Application::GetPrimaryRefreshRate()
{
    auto* monitor = CallWindowApi("glfwGetPrimaryMonitor", &glfwGetPrimaryMonitor);

    if (!monitor) return std::nullopt;

    const auto* mode = CallWindowApi("glfwGetVideoMode", &glfwGetVideoMode, monitor);

    if (!mode) return std::nullopt;

    return mode->refreshRate;
}

namespace
{
bool dispatching_events = false;

void RequireIdleEventLoop()
{
    if (dispatching_events) throw StateError("Cannot pump or wait for events during event dispatch");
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
    const auto entry = std::ranges::find_if(state_->windows, [&](const auto& window) { return &window.events.get() == &events; });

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
    // Publish all snapshots first so a size synchronization or callback failure in one window cannot block input for the others.
    for (const auto& window : state_->windows)
    {
        window.events.get().input.PublishSnapshot();
    }
    for (const auto& window : state_->windows)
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

void* GetCheckedCocoaWindow(GLFWwindow* window)
{
    return CallWindowApi("glfwGetCocoaWindow", &glfwGetCocoaWindow, window);
}
}
