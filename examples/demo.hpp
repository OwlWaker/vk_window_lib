#pragma once

class Demo
{

  public:
    explicit Demo(vk_window_lib::Size size) : size_(size), view_(size_, page_, PanePreference(), dark_, calculator_, history_) {}

    void HandleEvent(const vk_window_lib::Input::Event& event)
    {
        switch (event.type)
        {
        case vk_window_lib::Input::Event::Type::PointerMove: UpdatePointer(event.position); break;

        case vk_window_lib::Input::Event::Type::MousePress:

            if (event.button == vk_window_lib::Input::MouseButton::Left)
            {
                UpdatePointer(event.position);
                SetControlState(pressed_, hovered_);
                SetControlState(focused_, {});
            }
            break;

        case vk_window_lib::Input::Event::Type::MouseRelease:

            if (event.button == vk_window_lib::Input::MouseButton::Left)
            {
                UpdatePointer(event.position);
                const Action pressed = pressed_;
                SetControlState(pressed_, {});

                if (pressed == hovered_) Activate(pressed);
            }
            break;

        case vk_window_lib::Input::Event::Type::PointerLeave:

            pointer_.reset();
            SetControlState(hovered_, {});
            SetControlState(pressed_, {});
            break;

        case vk_window_lib::Input::Event::Type::FocusLost:

            SetControlState(pressed_, {});
            SetControlState(focused_, {});
            break;

        case vk_window_lib::Input::Event::Type::KeyPress: HandleKey(event); break;

        case vk_window_lib::Input::Event::Type::TextInput:

            if (page_ == Page::Calculator && event.codepoint < 128)
            {
                const char command = static_cast<char>(event.codepoint);

                if (std::string_view("0123456789.+-*/=").find(command) != std::string_view::npos)
                {
                    SetControlState(focused_, {});
                    Compute(command);
                }
            }
            break;

        case vk_window_lib::Input::Event::Type::Resized: Resize(event.size); break;
        case vk_window_lib::Input::Event::Type::FramebufferResized:
        case vk_window_lib::Input::Event::Type::ContentScaleChanged:
        case vk_window_lib::Input::Event::Type::Refresh:
        case vk_window_lib::Input::Event::Type::Restored:
        case vk_window_lib::Input::Event::Type::Maximized:
        case vk_window_lib::Input::Event::Type::Unmaximized: InvalidateAll(); break;

        default: break;
        }
    }

    bool NeedsRedraw() const
    {
        return redraw_all_ || damage_.has_value();
    }

    void Draw(vk_window_lib::Canvas& canvas, float scale)
    {
        if (!NeedsRedraw()) return;

        view_.PrepareText(canvas, scale);
        const vk_window_lib::Color background = view_.GetBackdrop();

        // Combine this round's event changes and present once. Fall back to a full frame when the previous canvas is invalid.
        if (damage_ && !canvas.RedrawRegion(*damage_, background)) InvalidateAll();

        if (redraw_all_ && !canvas.Redraw(background)) return;

        view_.Draw(canvas, hovered_, pressed_, focused_, damage_);
        canvas.Present();
        redraw_all_ = canvas.NeedsPresentationRetry();
        damage_.reset();
    }

  private:
    void InvalidateAll()
    {
        redraw_all_ = true;
        damage_.reset();
    }

    void Invalidate(vk_window_lib::Rect bounds)
    {
        if (redraw_all_ || bounds.w <= 0 || bounds.h <= 0) return;

        bounds = OutsetForAntialiasing(bounds);
        if (damage_)
        {
            const float left = std::min(bounds.x, damage_->x);
            const float top = std::min(bounds.y, damage_->y);
            bounds = {left, top, std::max(bounds.GetRight(), damage_->GetRight()) - left, std::max(bounds.GetBottom(), damage_->GetBottom()) - top};
        }
        damage_ = bounds;
    }

    void InvalidateControl(Action action)
    {
        if (redraw_all_ || action == Action{}) return;

        const auto& controls = view_.GetControls();
        const auto control = std::ranges::find(controls, action, &View::Control::action);

        if (control != controls.end()) Invalidate(control->button.bounds);
    }

    void SetControlState(Action& current, Action next)
    {
        if (current == next) return;

        InvalidateControl(current);
        InvalidateControl(next);
        current = next;
    }

    void Resize(vk_window_lib::Size size)
    {
        if (size.width <= 0 || size.height <= 0 || (size.width == size_.width && size.height == size_.height)) return;

        size_ = size;
        pressed_ = {};
        InvalidateAll();
        RebuildView();
    }

    bool& PanePreference()
    {
        if (size_.width >= kExpandedPaneWidth) return wide_pane_open_;

        return narrow_pane_open_;
    }

    void UpdatePointer(vk_window_lib::Point point)
    {
        pointer_ = point;
        SetControlState(hovered_, view_.HitTest(point));
    }

    void RebuildView()
    {
        view_ = View(size_, page_, PanePreference(), dark_, calculator_, history_);
        const auto& controls = view_.GetControls();
        if (std::ranges::none_of(controls, [&](const View::Control& control) { return control.action == focused_; })) focused_ = {};

        if (pointer_) UpdatePointer(*pointer_);
    }

    void MoveFocus(bool backward)
    {
        const auto& controls = view_.GetControls();
        const auto current = std::ranges::find(controls, focused_, &View::Control::action);

        if (backward)
        {
            auto next = controls.end();

            if (current != controls.begin() && current != controls.end()) next = current;

            SetControlState(focused_, std::prev(next)->action);
        }
        else
        {
            auto next = controls.begin();

            if (current != controls.end() && std::next(current) != controls.end()) next = std::next(current);

            SetControlState(focused_, next->action);
        }
    }

    void HandleKey(const vk_window_lib::Input::Event& event)
    {
        if (event.super || event.control || event.alt) return;

        if (event.key == vk_window_lib::Input::Key::Tab)
        {
            if (!event.repeat) MoveFocus(event.shift);

            return;
        }

        if ((event.key == vk_window_lib::Input::Key::Enter || event.key == vk_window_lib::Input::Key::Space) && focused_ != Action{})
        {
            if (!event.repeat) Activate(focused_);

            return;
        }

        if (page_ != Page::Calculator) return;

        switch (event.key)
        {
        case vk_window_lib::Input::Key::Escape: Compute('C'); break;
        case vk_window_lib::Input::Key::Backspace: Compute('\b'); break;
        case vk_window_lib::Input::Key::Enter:
            if (!event.repeat) Compute('=');
            break;
        default: break;
        }
    }

    void Compute(char command)
    {
        const Calculator previous = calculator_;
        auto result = calculator_.Press(command);
        const bool display_changed = previous.Display() != calculator_.Display() || previous.Expression() != calculator_.Expression() ||
                                     previous.HasError() != calculator_.HasError();

        if (!display_changed && !result) return;

        if (display_changed) Invalidate(view_.GetCalculatorDisplayBounds());

        for (const auto& control : view_.GetControls())
        {
            if (control.action.command != Command::Key) continue;

            const char key = kKeys[control.action.index].command;

            if (previous.IsPending(key) != calculator_.IsPending(key)) Invalidate(control.button.bounds);
        }

        if (result)
        {
            SetControlState(pressed_, {});
            Invalidate(view_.GetRecentResultsBounds());

            if (history_.size() == kHistoryLimit) history_.pop_back();

            history_.insert(history_.begin(), std::move(*result));
        }

        // Rebuild so the page layout stays consistent when the expression, key selection state, or recent results change.
        RebuildView();
    }

    void Activate(Action action)
    {
        switch (action.command)
        {
        case Command::None: return;
        case Command::TogglePane: PanePreference() = !PanePreference(); break;
        case Command::Calculator: page_ = Page::Calculator; break;
        case Command::History:
        case Command::OpenHistory: page_ = Page::History; break;
        case Command::Settings: page_ = Page::Settings; break;
        case Command::ClearHistory: history_.clear(); break;
        case Command::Light: dark_ = false; break;
        case Command::Dark: dark_ = true; break;

        case Command::Key: Compute(kKeys[action.index].command); return;

        case Command::Result:

            calculator_.Restore(history_[action.index].value);
            page_ = Page::Calculator;
            focused_ = {};
            break;
        }

        InvalidateAll();
        RebuildView();
    }

    vk_window_lib::Size size_;
    Page page_ = Page::Calculator;
    bool wide_pane_open_ = true;
    bool narrow_pane_open_ = false;
    bool dark_ = false;
    Calculator calculator_;
    std::vector<Result> history_;
    View view_;
    std::optional<vk_window_lib::Point> pointer_;
    Action hovered_;
    Action pressed_;
    Action focused_;
    std::optional<vk_window_lib::Rect> damage_;
    bool redraw_all_ = true;
};
