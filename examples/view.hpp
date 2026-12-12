#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <vk_window_lib/drawing.hpp>
#include <vk_window_lib/texture.hpp>
#include <vk_window_lib/window.hpp>

#include "life.hpp"

// Identifies the action associated with a button.
enum class Control
{
    None,
    Pulsars,
    GliderGun,
    Blank,
    Play,
    Step,
    Reset,
    Speed
};

inline std::optional<Pattern> PresetFor(Control control)
{
    switch (control)
    {
    case Control::Pulsars: return Pattern::Pulsars;
    case Control::GliderGun: return Pattern::GliderGun;
    case Control::Blank: return Pattern::Blank;
    default: return std::nullopt;
    }
}

// Pairs an action with its clickable bounds and label.
struct Button
{
    Control control;
    vk_window_lib::Rect bounds;
    std::string_view label;
};

constexpr vk_window_lib::Color Rgb(unsigned int hex, float alpha = 1.0f)
{
    return {static_cast<float>((hex >> 16) & 255) / 255, static_cast<float>((hex >> 8) & 255) / 255, static_cast<float>(hex & 255) / 255, alpha};
}

inline constexpr vk_window_lib::Color ink = Rgb(0x365847), muted = Rgb(0x53625a);
inline constexpr vk_window_lib::Color dark_ink = Rgb(0xd6eddd), dark_muted = Rgb(0xb6c8bd);
inline constexpr vk_window_lib::Color field = Rgb(0x192e27), lattice = Rgb(0x85a58e, 0.12f), live = Rgb(0xc4f48a);
inline constexpr vk_window_lib::Color rule = Rgb(0x819388, 0.40f);
inline constexpr vk_window_lib::Color button_text = Rgb(0x162a20, 0.97f);
inline constexpr unsigned int button_tint = 0xc0cfc4;
inline constexpr vk_window_lib::Color button_fill = Rgb(button_tint, 0.53f);
inline constexpr vk_window_lib::Color button_hover_fill = Rgb(button_tint, 0.70f);
inline constexpr vk_window_lib::Color button_pressed_fill = Rgb(button_tint, 0.85f);
inline constexpr vk_window_lib::Color preset_selected_fill = Rgb(0x9dca9e, 0.66f);
inline constexpr vk_window_lib::Color play_text = Rgb(0xf4fff7, 0.96f);
inline constexpr vk_window_lib::Color play_fill = Rgb(0x235845, 0.93f);
inline constexpr vk_window_lib::Color play_hover_fill = Rgb(0x306b54, 0.95f);
inline constexpr vk_window_lib::Color play_pressed_fill = Rgb(0x172f28, 0.95f);
inline constexpr vk_window_lib::Color cell_hover_outline = Rgb(0xffffff, 0.78f);

// Describes how to position, align and color a line of text.
struct Caption
{
    vk_window_lib::Rect bounds;
    std::string_view text;
    float size;
    vk_window_lib::Color color;
    vk_window_lib::Canvas::Align align = vk_window_lib::Canvas::Align::Left;
};

// Computes drawing bounds and maps pointer positions back to buttons and cells.
struct Layout
{
    explicit Layout(vk_window_lib::Size size)
    {
        constexpr float margin = 24;
        constexpr float panel_top = 120;
        const float right = size.width - margin;
        const float footer = size.height - 58;
        divider = {margin, 64, right - margin, 1};
        panel = {margin, panel_top, right - margin, footer - 16 - panel_top};
        generation = {right - 182, 24, 96, 36};
        population = {right - 76, generation.y, 76, generation.h};
        captions = {{{{margin, 12, 250, 50}, "康威生命游戏", 34, ink},
                     {{generation.x, 8, generation.w, 19}, "代数", 13, muted},
                     {{population.x, 8, population.w, 19}, "活细胞", 13, muted},
                     {{right - 265, 74, 265, 32}, "点击或拖动格子以绘制和擦除", 15, muted, vk_window_lib::Canvas::Align::Right}}};
        cell_size = std::min((panel.w - 24) / Board::columns, (panel.h - 24) / Board::rows);
        const float width = Board::columns * cell_size;
        const float height = Board::rows * cell_size;
        grid = {panel.GetCenterX() - width / 2, panel.GetCenterY() - height / 2, width, height};
        buttons = {{{Control::Pulsars, {margin, 74, 84, 32}, "脉冲星"},
                    {Control::GliderGun, {margin + 90, 74, 104, 32}, "滑翔机枪"},
                    {Control::Blank, {margin + 200, 74, 72, 32}, "空白"},
                    {Control::Play, {margin, footer, 112, 38}, "播放"},
                    {Control::Step, {margin + 122, footer, 80, 38}, "单步"},
                    {Control::Reset, {margin + 212, footer, 80, 38}, "重置"},
                    {Control::Speed, {right - 124, footer, 124, 38}, {}}}};
    }

    Control HitButton(vk_window_lib::Point position) const
    {
        for (const Button& button : buttons)
        {
            if (button.bounds.Contains(position)) return button.control;
        }
        return Control::None;
    }

    std::optional<Cell> HitCell(vk_window_lib::Point position) const
    {
        if (!grid.Contains(position)) return std::nullopt;

        const int x = static_cast<int>((position.x - grid.x) / cell_size);
        const int y = static_cast<int>((position.y - grid.y) / cell_size);
        return Cell{std::min(x, Board::columns - 1), std::min(y, Board::rows - 1)};
    }

    vk_window_lib::Rect CellBounds(Cell cell) const
    {
        return {grid.x + cell.x * cell_size, grid.y + cell.y * cell_size, cell_size, cell_size};
    }

    vk_window_lib::Rect divider, panel, grid, generation, population;
    float cell_size;
    std::array<Caption, 4> captions{};
    std::array<Button, 7> buttons{};
};

inline constexpr float counter_size = 26;
inline constexpr float button_text_size = 16;
inline constexpr std::string_view pause_label = "暂停";

// Pairs a simulation rate with the label shown on the speed button.
struct Speed
{
    int generations_per_second;
    std::string_view label;
};

inline constexpr std::array<Speed, 3> speeds{{{2, "2 代 / 秒"}, {6, "6 代 / 秒"}, {12, "12 代 / 秒"}}};

// Tracks the preset, playback settings and current pointer interaction.
struct Controls
{
    Pattern pattern = Pattern::Pulsars;
    std::size_t speed_index = 1;
    bool playing = false;
    std::optional<Cell> hovered_cell;
    Control hovered_button = Control::None;
    Control pressed = Control::None;
};

inline void PrepareText(vk_window_lib::Canvas& canvas, const Layout& layout)
{
    for (const Caption& caption : layout.captions)
    {
        canvas.CacheText(caption.text, {.size = caption.size});
    }
    for (const Button& button : layout.buttons)
    {
        if (!button.label.empty()) canvas.CacheText(button.label, {.size = button_text_size});
    }
    canvas.CacheText(pause_label, {.size = button_text_size});
    for (const Speed& speed : speeds)
    {
        canvas.CacheText(speed.label, {.size = button_text_size});
    }
    canvas.CacheText("0123456789", {.size = counter_size});
}

inline void DrawCaption(vk_window_lib::Frame& frame, const Caption& caption)
{
    const vk_window_lib::Point origin{caption.bounds.x, caption.bounds.GetCenterY() - caption.size / 2};
    frame.DrawText(origin, caption.bounds.w, caption.text, caption.color, {.size = caption.size}, caption.align);
}

inline void DrawGridBackground(vk_window_lib::Frame& frame, const Layout& layout)
{
    const vk_window_lib::Rect grid{layout.grid.x - layout.panel.x, layout.grid.y - layout.panel.y, layout.grid.w, layout.grid.h};
    frame.DrawRoundedRect({0, 0, layout.panel.w, layout.panel.h}, 12, field);
    for (int x = 0; x <= Board::columns; ++x)
    {
        frame.DrawRect({grid.x + x * layout.cell_size, grid.y, 1, grid.h + 1}, lattice);
    }
    for (int y = 0; y <= Board::rows; ++y)
    {
        frame.DrawRect({grid.x, grid.y + y * layout.cell_size, grid.w + 1, 1}, lattice);
    }
}

inline void DrawCells(vk_window_lib::Frame& frame, const Layout& layout, const Board& board, std::optional<Cell> hovered)
{
    for (int y = 0; y < Board::rows; ++y)
    {
        for (int x = 0; x < Board::columns; ++x)
        {
            if (!board.Alive({x, y})) continue;

            const vk_window_lib::Rect box = layout.CellBounds({x, y});
            frame.DrawRoundedRect({box.x + 1, box.y + 1, box.w - 1, box.h - 1}, 2, live);
        }
    }

    if (hovered) frame.DrawRoundedOutline(layout.CellBounds(*hovered), 2, cell_hover_outline, 1);
}

inline void DrawButton(vk_window_lib::Frame& frame, const Button& button, const Controls& controls)
{
    const bool hot = controls.hovered_button == button.control;
    const bool pressed = hot && controls.pressed == button.control;
    vk_window_lib::Color fill = button_fill;
    Caption caption{button.bounds, button.label, button_text_size, button_text, vk_window_lib::Canvas::Align::Center};

    if (button.control == Control::Speed) caption.text = speeds[controls.speed_index].label;

    if (button.control == Control::Play)
    {
        fill = play_fill;

        if (pressed) fill = play_pressed_fill;

        else if (hot) fill = play_hover_fill;

        caption.bounds.x += 13;
        caption.bounds.w -= 13;
        caption.color = play_text;

        if (controls.playing) caption.text = pause_label;
    }

    else if (pressed) fill = button_pressed_fill;

    else if (hot) fill = button_hover_fill;

    else if (PresetFor(button.control) == controls.pattern) fill = preset_selected_fill;

    frame.DrawRoundedRect(button.bounds, 8, fill, {.color = rule});
    if (button.control == Control::Play)
    {
        const float x = button.bounds.x + 23, y = button.bounds.GetCenterY();
        if (controls.playing)
        {
            frame.DrawRect({x, y - 5, 3, 10}, play_text);
            frame.DrawRect({x + 5, y - 5, 3, 10}, play_text);
        }

        else frame.DrawTriangle({x, y - 6}, {x + 9, y}, {x, y + 6}, play_text);
    }
    DrawCaption(frame, caption);
}

// Caches the grid and glyphs, then draws the board and controls onto the window canvas.
class DemoView
{
  public:
    explicit DemoView(vk_window_lib::Window& window) : window_(window) {}

    bool Draw(const Layout& layout, const Board& board, const Controls& controls)
    {
        if (layout.panel.w <= 0 || layout.panel.h <= 0) return false;

        vk_window_lib::Canvas& canvas = window_.GetCanvas();
        PrepareResources(canvas, layout);
        const vk_window_lib::Color background = window_.GetDefaultBackground();
        const bool dark = 2 * background.r + 5 * background.g + background.b < 4;
        vk_window_lib::Color counter_color = ink;

        if (dark) counter_color = dark_ink;

        // Frame records this redraw. The caller keeps the window dirty until Canvas reports Submitted.
        const vk_window_lib::FrameResult result = canvas.Render([&](vk_window_lib::Frame& frame) {
            frame.DrawRect(layout.divider, rule);
            frame.DrawTexture(layout.panel, grid_background_, {.source_pixels = grid_source_pixels_});
            DrawCells(frame, layout, board, controls.hovered_cell);
            for (std::size_t i = 0; i < layout.captions.size(); ++i)
            {
                Caption caption = layout.captions[i];

                if (dark && i == 0) caption.color = dark_ink;

                else if (dark) caption.color = dark_muted;

                DrawCaption(frame, caption);
            }
            DrawCaption(frame, {layout.generation, std::to_string(board.Generation()), counter_size, counter_color});
            DrawCaption(frame, {layout.population, std::to_string(board.Population()), counter_size, counter_color});
            for (const Button& button : layout.buttons)
            {
                DrawButton(frame, button, controls);
            }
        });
        return result == vk_window_lib::FrameResult::Submitted;
    }

  private:
    void PrepareResources(vk_window_lib::Canvas& canvas, const Layout& layout)
    {
        const float scale = window_.GetDisplayScale();
        const vk_window_lib::PixelRect source{0, 0, layout.panel.w * scale, layout.panel.h * scale};

        if (scale != prepared_scale_) PrepareText(canvas, layout);

        else if (source.width == grid_source_pixels_.width && source.height == grid_source_pixels_.height) return;

        // Round up the allocation, but sample only the panel's exact extent at fractional display scales.
        const vk_window_lib::PixelSize pixels{static_cast<int>(std::ceil(source.width)), static_cast<int>(std::ceil(source.height))};
        vk_window_lib::RenderTexture texture = window_.GetDevice().CreateRenderTexture(pixels);
        (void)canvas.Render(texture, [&](vk_window_lib::Frame& frame) { DrawGridBackground(frame, layout); });
        grid_background_ = std::move(texture);
        grid_source_pixels_ = source;
        prepared_scale_ = scale;
    }

    vk_window_lib::Window& window_;
    vk_window_lib::RenderTexture grid_background_;
    vk_window_lib::PixelRect grid_source_pixels_;
    float prepared_scale_ = 0;
};
