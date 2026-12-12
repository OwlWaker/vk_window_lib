#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <optional>

#include <vk_window_lib/application.hpp>
#include <vk_window_lib/input.hpp>
#include <vk_window_lib/window.hpp>

#include "view.hpp"

// Demo handles input, advances the board on a timer and asks DemoView to repaint when needed.
class Demo
{
  public:
    explicit Demo(vk_window_lib::Window& window) : window_(window), layout_(window.GetSize()), view_(window)
    {
        window_.SetLiveResizeCallback([this] { LiveResize(); });
    }

    ~Demo()
    {
        window_.SetLiveResizeCallback({});
    }

    Demo(const Demo&) = delete;
    Demo& operator=(const Demo&) = delete;

    bool Frame(vk_window_lib::Application& application)
    {
        // Process events in order, then check the snapshot for the current mouse button state.
        vk_window_lib::Input& input = window_.GetInput();
        while (const std::optional<vk_window_lib::Input::Event> event = input.NextEvent())
        {
            if (event->type == vk_window_lib::Input::Event::Type::CloseRequested) return false;

            Handle(*event);
        }

        if (!input.GetSnapshot().GetState(vk_window_lib::Input::MouseButton::Left).down) EndGesture();

        SyncPointer();

        if (!window_.IsVisible() || window_.IsMinimized())
        {
            application.WaitEvents();
            return true;
        }

        const double now = vk_window_lib::Application::Now();
        if (controls_.playing && now >= next_tick_)
        {
            board_.Step();
            ScheduleTick(now);
            dirty_ = true;
        }

        if (dirty_) Paint();

        if (dirty_) application.WaitEvents(1.0 / 60.0);

        else if (controls_.playing)
        {
            const double remaining = next_tick_ - vk_window_lib::Application::Now();

            if (remaining > 0) application.WaitEvents(remaining);
        }

        else application.WaitEvents();

        return true;
    }

  private:
    void LiveResize()
    {
        Resize(window_.GetSize());
        const vk_window_lib::Input& input = window_.GetInput();

        if (input.QueryHoveredNow()) MovePointer(input.QueryMousePositionNow());

        else MovePointer({-1, -1});

        if (window_.IsVisible() && !window_.IsMinimized()) Paint();
    }

    void Resize(vk_window_lib::Size size)
    {
        if (size.width <= 0 || size.height <= 0) return;

        layout_ = Layout(size);
        EndGesture();
        dirty_ = true;
    }

    void Paint()
    {
        dirty_ = !view_.Draw(layout_, board_, controls_);
    }

    void ScheduleTick(double now)
    {
        next_tick_ = now + 1.0 / speeds[controls_.speed_index].generations_per_second;
    }

    void Activate(Control control)
    {
        if (control == Control::None) return;

        EndGesture();
        dirty_ = true;
        if (const std::optional<Pattern> preset = PresetFor(control))
        {
            controls_.pattern = *preset;
            control = Control::Reset;
        }
        switch (control)
        {
        case Control::Play:

            controls_.playing = !controls_.playing;
            ScheduleTick(vk_window_lib::Application::Now());
            break;

        case Control::Step:

            controls_.playing = false;
            board_.Step();
            break;

        case Control::Reset:

            controls_.playing = false;
            board_.Load(controls_.pattern);
            break;

        case Control::Speed:

            controls_.speed_index = (controls_.speed_index + 1) % speeds.size();
            ScheduleTick(vk_window_lib::Application::Now());
            break;

        default: break;
        }
    }

    void EndGesture()
    {
        if (controls_.pressed != Control::None) dirty_ = true;

        controls_.pressed = Control::None;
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

    void SyncPointer()
    {
        const vk_window_lib::Input& input = window_.GetInput();

        if (input.GetSnapshot().IsHovered()) MovePointer(input.GetSnapshot().GetMousePosition());

        else MovePointer({-1, -1});
    }

    void MovePointer(vk_window_lib::Point position)
    {
        const std::optional<Cell> cell = layout_.HitCell(position);
        const Control button = layout_.HitButton(position);

        if (cell != controls_.hovered_cell || button != controls_.hovered_button) dirty_ = true;

        controls_.hovered_cell = cell;
        controls_.hovered_button = button;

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
            controls_.pressed = controls_.hovered_button;
            if (const std::optional<Cell> cell = controls_.hovered_cell)
            {
                controls_.playing = false;
                painting_ = true;
                brush_alive_ = !board_.Alive(*cell);
                PaintTo(*cell);
            }
            dirty_ = true;
            break;

        case vk_window_lib::Input::Event::Type::MouseRelease: {

            if (event.button != vk_window_lib::Input::MouseButton::Left) break;

            MovePointer(event.position);
            const Control control = controls_.pressed;
            EndGesture();

            if (control == controls_.hovered_button) Activate(control);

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
        case vk_window_lib::Input::Event::Type::ContentScaleChanged: Resize(window_.GetSize()); break;
        case vk_window_lib::Input::Event::Type::Refresh:
        case vk_window_lib::Input::Event::Type::Restored:
        case vk_window_lib::Input::Event::Type::FramebufferResized: dirty_ = true; break;
        default: break;
        }
    }

    vk_window_lib::Window& window_;
    Layout layout_;
    Board board_;
    DemoView view_;
    Controls controls_;
    double next_tick_ = 0;
    bool dirty_ = true;
    bool painting_ = false;
    bool brush_alive_ = false;
    std::optional<Cell> previous_cell_;
};

int main()
{
    try
    {
        // Application pumps events. The window owns the input queue and canvas borrowed by Demo.
        vk_window_lib::Application application;
        vk_window_lib::Window window({.width = 960, .height = 620, .title = "生命游戏", .size_limits = {.minimum = {{650, 460}}}});
        Demo demo(window);
        application.Run([&] { return demo.Frame(application); });
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "[ERROR] %s\n", error.what());
        return 1;
    }
}