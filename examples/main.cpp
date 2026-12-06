#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <optional>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/input.hpp>
#include <vk_window_lib/window.hpp>

#include "view.hpp"

class Demo
{
  public:
    explicit Demo(vk_window_lib::Window& window) : window_(window), layout_(window.GetSize()) {}

    bool Frame(vk_window_lib::Application& application)
    {
        auto& input = window_.GetInput();
        while (const auto event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;

            Handle(*event);
        }

        if (input.IsMouseButtonUp(vk_window_lib::Input::MouseButton::Left)) EndGesture();

        if (input.IsHovered()) MovePointer(input.GetMousePosition());

        if (!window_.IsVisible() || window_.IsMinimized())
        {
            application.WaitEvents();
            return true;
        }

        const double now = vk_window_lib::Application::Now();
        if (playing_ && now >= next_tick_)
        {
            board_.Step();
            ScheduleTick(now);
            dirty_ = true;
        }

        if (dirty_) Paint();

        if (dirty_) application.WaitEvents(1.0 / 60.0);

        else if (playing_)
        {
            const double remaining = next_tick_ - vk_window_lib::Application::Now();

            if (remaining > 0) application.WaitEvents(remaining);
        }

        else application.WaitEvents();

        return true;
    }

    void LiveResize()
    {
        Resize(window_.GetSize());

        if (window_.IsVisible() && !window_.IsMinimized()) Paint();
    }

  private:
    void Resize(vk_window_lib::Size size)
    {
        if (size.width <= 0 || size.height <= 0) return;

        layout_ = Layout(size);
        EndGesture();
        dirty_ = true;
    }

    void Paint()
    {
        auto& canvas = window_.GetCanvas();
        const float scale = window_.GetDisplayScale();
        if (scale != prepared_scale_)
        {
            PrepareText(canvas, layout_);
            grid_background_.Reset();
            prepared_scale_ = scale;
        }
        const vk_window_lib::PixelSize size{static_cast<int>(std::ceil(layout_.panel.w * scale)),
                                            static_cast<int>(std::ceil(layout_.panel.h * scale))};
        const auto cached = grid_background_.GetSize();
        if (cached.width != size.width || cached.height != size.height)
        {
            grid_background_ = window_.GetDevice().CreateRenderTexture(size);
            DrawGridBackground(canvas, layout_, grid_background_);
        }
        dirty_ = !Draw(canvas, layout_, grid_background_, board_, pattern_, playing_, speeds[speed_index_].label, pointer_, pressed_);
    }

    void ScheduleTick(double now)
    {
        next_tick_ = now + 1.0 / speeds[speed_index_].generations_per_second;
    }

    void Activate(Control control)
    {
        if (control == Control::None) return;

        EndGesture();
        dirty_ = true;
        if (const auto preset = PresetFor(control))
        {
            pattern_ = *preset;
            control = Control::Reset;
        }
        switch (control)
        {
        case Control::Play:

            playing_ = !playing_;
            ScheduleTick(vk_window_lib::Application::Now());
            break;

        case Control::Step:

            playing_ = false;
            board_.Step();
            break;

        case Control::Reset:

            playing_ = false;
            board_.Load(pattern_);
            break;

        case Control::Speed:

            speed_index_ = (speed_index_ + 1) % speeds.size();
            ScheduleTick(vk_window_lib::Application::Now());
            break;

        default: break;
        }
    }

    void EndGesture()
    {
        if (pressed_ != Control::None) dirty_ = true;

        pressed_ = Control::None;
        painting_ = false;
        previous_cell_.reset();
    }

    void PaintTo(Cell target)
    {
        const Cell start = previous_cell_.value_or(target);
        const int dx = target.x - start.x;
        const int dy = target.y - start.y;
        const int steps = std::max({1, std::abs(dx), std::abs(dy)});
        // Pointer moves can coalesce between event pumps. Fill the cells along the entire stroke.
        for (int i = 0; i <= steps; ++i)
        {
            const int x = start.x + static_cast<int>(std::lround(double(dx * i) / steps));
            const int y = start.y + static_cast<int>(std::lround(double(dy * i) / steps));
            board_.Set({x, y}, brush_alive_);
        }
        previous_cell_ = target;
        dirty_ = true;
    }

    void MovePointer(vk_window_lib::Point position)
    {
        const auto cell = layout_.HitCell(position);

        if (cell != layout_.HitCell(pointer_) || layout_.HitButton(position) != layout_.HitButton(pointer_)) dirty_ = true;

        pointer_ = position;

        if (!cell) previous_cell_.reset();

        else if (painting_ && previous_cell_ != cell) PaintTo(*cell);
    }

    void Handle(const vk_window_lib::Input::Event& event)
    {
        switch (event.type)
        {
        case vk_window_lib::Input::Event::Type::MousePress:

            if (event.button != vk_window_lib::Input::MouseButton::Left) break;

            EndGesture();
            MovePointer(event.position);
            pressed_ = layout_.HitButton(pointer_);
            if (const auto cell = layout_.HitCell(pointer_))
            {
                playing_ = false;
                painting_ = true;
                brush_alive_ = !board_.Alive(*cell);
                PaintTo(*cell);
            }
            dirty_ = true;
            break;

        case vk_window_lib::Input::Event::Type::MouseRelease: {

            if (event.button != vk_window_lib::Input::MouseButton::Left) break;

            MovePointer(event.position);
            const auto control = pressed_;
            EndGesture();

            if (control == layout_.HitButton(pointer_)) Activate(control);

            break;
        }
        case vk_window_lib::Input::Event::Type::PointerMove: MovePointer(event.position); break;
        case vk_window_lib::Input::Event::Type::PointerLeave: MovePointer({-1, -1}); break;
        case vk_window_lib::Input::Event::Type::FocusLost:

            EndGesture();
            MovePointer({-1, -1});
            break;

        case vk_window_lib::Input::Event::Type::KeyPress:

            if (event.super || event.control || event.alt) break;

            if (event.key == vk_window_lib::Input::Key::Space && !event.repeat) Activate(Control::Play);

            else if (event.key == vk_window_lib::Input::Key::Right) Activate(Control::Step);

            break;

        case vk_window_lib::Input::Event::Type::Resized: Resize(event.size); break;
        case vk_window_lib::Input::Event::Type::Refresh:
        case vk_window_lib::Input::Event::Type::Restored:
        case vk_window_lib::Input::Event::Type::FramebufferResized:
        case vk_window_lib::Input::Event::Type::ContentScaleChanged: dirty_ = true; break;
        default: break;
        }
    }

    vk_window_lib::Window& window_;
    Layout layout_;
    Board board_;
    Pattern pattern_ = Pattern::Pulsars;
    std::size_t speed_index_ = 1;
    float prepared_scale_ = 0;
    vk_window_lib::Texture grid_background_;
    bool playing_ = false;
    double next_tick_ = 0;
    bool dirty_ = true;
    vk_window_lib::Point pointer_{-1, -1};
    Control pressed_ = Control::None;
    bool painting_ = false;
    bool brush_alive_ = false;
    std::optional<Cell> previous_cell_;
};

int main()
{
    try
    {
        vk_window_lib::Application application;
        vk_window_lib::Window window({.width = 960, .height = 620, .title = "生命游戏", .size_limits = {.min_width = 650, .min_height = 460}});
        Demo demo(window);
        window.SetLiveResizeCallback([&] { demo.LiveResize(); });
        application.Run([&] { return demo.Frame(application); });
        window.SetLiveResizeCallback({});
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "[ERROR] %s\n", error.what());
        return 1;
    }
}
