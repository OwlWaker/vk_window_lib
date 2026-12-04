#include <algorithm>
#include <cstdio>
#include <exception>
#include <iterator>
#include <optional>
#include <string_view>
#include <vector>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/window.hpp>
#include <vk_window_lib/input.hpp>

#include "view.hpp"
#include "demo.hpp"

vk_window_lib::Rect MakeTitlebarRegion(vk_window_lib::Size size)
{
    constexpr float kTitlebarLeft = 80;
    return {kTitlebarLeft, 0, size.width - kTitlebarLeft, kTitlebarHeight};
}

int main()
{
    try
    {
        vk_window_lib::Application application;
        vk_window_lib::Window window({.width = 1040,
                                      .height = 678,
                                      .title = "Sum Studio",
                                      .size_limits = {.min_width = 610, .min_height = 580},
                                      .backdrop = {.material = vk_window_lib::Window::Backdrop::Material::Glass}});
        const vk_window_lib::Size initial_size = window.GetSize();
        Demo demo(initial_size);
        window.SetTitlebarRegion(MakeTitlebarRegion(initial_size));

        // AppKit's live resize loop never returns to the main loop; redraw synchronously in the native size callback.
        window.SetLiveResizeCallback([&] {
            const vk_window_lib::Size size = window.GetSize();
            if (size.width <= 0 || size.height <= 0) return;

            window.SetTitlebarRegion(MakeTitlebarRegion(size));
            demo.HandleEvent({.type = vk_window_lib::Input::Event::Type::Resized, .size = size});

            if (window.IsPresentable()) demo.Draw(window.GetCanvas(), window.GetDisplayScale());
        });

        bool running = true;

        constexpr double kRetryDelay = 1.0 / 60.0;
        while (running && application.PollEvents())
        {
            vk_window_lib::Input::Event event;
            while (window.GetInput().PollEvent(event))
            {
                if (event.type == vk_window_lib::Input::Event::Type::CloseRequested)
                {
                    running = false;
                    break;
                }

                if (event.type == vk_window_lib::Input::Event::Type::Resized) window.SetTitlebarRegion(MakeTitlebarRegion(event.size));

                demo.HandleEvent(event);
            }
            if (!running) break;

            if (!demo.NeedsRedraw() || !window.IsPresentable())
            {
                application.WaitEvents();
                continue;
            }

            demo.Draw(window.GetCanvas(), window.GetDisplayScale());

            if (demo.NeedsRedraw()) application.WaitEvents(kRetryDelay);
        }
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "[ERROR] %s\n", error.what());
        return 1;
    }
}
