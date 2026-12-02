#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/errors.hpp>

#include "platform.hpp"
#include "input.hpp"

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
bool Application::PollEvents()
{
    impl_->runtime.PollEventsAndPublishInput();
    return !IsQuitRequested();
}
bool Application::IsQuitRequested() const
{
    impl_->runtime.RequireMainThread();
    return impl_->runtime.IsQuitRequested();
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
std::optional<int> Application::GetPrimaryRefreshRate()
{
    auto* monitor = CallWindowApi("glfwGetPrimaryMonitor", &glfwGetPrimaryMonitor);

    if (!monitor) return std::nullopt;

    const auto* mode = CallWindowApi("glfwGetVideoMode", &glfwGetVideoMode, monitor);

    if (!mode) return std::nullopt;

    return mode->refreshRate;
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

namespace
{
bool dispatching_events = false;

void RequireIdleEventLoop()
{
    if (dispatching_events) throw StateError("Cannot poll or wait for events during event dispatch");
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
            observer.reset(CreateApplicationObserver(Application::Wake));
        }
        catch (...)
        {
            glfwTerminate();
            throw;
        }
    }
    ~State()
    {
        // Restore the GLFW application delegate before terminating the GLFW runtime.
        observer.reset();
        glfwTerminate();
    }

    std::unique_ptr<void, decltype(&DestroyApplicationObserver)> observer{nullptr, DestroyApplicationObserver};
    struct RegisteredWindow
    {
        WindowEvents* events;
        std::function<void()> synchronize_drawable_size;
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

bool Runtime::IsQuitRequested() const
{
    return IsApplicationQuitRequested(state_->observer.get());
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
    state_->windows.push_back({&events, std::move(synchronize_drawable_size)});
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
    const auto entry = std::ranges::find(state_->windows, &events, &State::RegisteredWindow::events);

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

void Runtime::PollEventsAndPublishInput() const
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
        window.events->input.PublishSnapshot();
    }
    for (const auto& window : state_->windows)
    {
        try
        {
            window.synchronize_drawable_size();

            // When an exception is already pending this round, keep other windows' deferred errors for a later poll.
            if (!first_error) first_error = window.events->TakeEventError();
        }
        catch (...)
        {
            if (!first_error) first_error = std::current_exception();
        }
    }

    if (first_error) std::rethrow_exception(first_error);
}
}
