#pragma once

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <string_view>

#include <vk_window_lib/drawing.hpp>
#include <vk_window_lib/texture.hpp>

#include "life.hpp"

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

struct Button
{
    Control control;
    vk_window_lib::Rect bounds;
    std::string_view label;
};

struct Layout
{
    explicit Layout(vk_window_lib::Size size)
    {
        constexpr float margin = 24;
        const float right = size.width - margin;
        const float footer = size.height - 58;
        panel = {margin, 120, size.width - 2 * margin, footer - 136};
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
        for (const auto& button : buttons)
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

    vk_window_lib::Rect panel, grid;
    float cell_size;
    std::array<Button, 7> buttons{};
};

constexpr vk_window_lib::Color Rgb(unsigned int hex)
{
    return {static_cast<float>((hex >> 16) & 255) / 255, static_cast<float>((hex >> 8) & 255) / 255, static_cast<float>(hex & 255) / 255, 1};
}

inline constexpr auto paper = Rgb(0xf5f5ed), ink = Rgb(0x172f28), muted = Rgb(0x50645a), rule = Rgb(0xc9d1c5);
inline constexpr auto field = Rgb(0x192e27), lattice = Rgb(0x32483e), live = Rgb(0xc4f48a), accent = Rgb(0x235845);

struct Caption
{
    vk_window_lib::Rect bounds;
    std::string_view text;
    float size;
    vk_window_lib::Color color;
    vk_window_lib::Canvas::Align align = vk_window_lib::Canvas::Align::Left;
};

inline constexpr float counter_size = 26;
inline constexpr float button_text_size = 16;
inline constexpr std::string_view pause_label = "暂停";

struct Speed
{
    int generations_per_second;
    std::string_view label;
};

inline constexpr std::array<Speed, 3> speeds{{{2, "2 代 / 秒"}, {6, "6 代 / 秒"}, {12, "12 代 / 秒"}}};

inline std::array<Caption, 4> FixedCaptions(const Layout& layout)
{
    const float right = layout.panel.GetRight();
    return {{{{24, 12, 250, 50}, "康威生命游戏", 34, ink},
             {{right - 182, 8, 96, 19}, "代数", 13, muted},
             {{right - 76, 8, 76, 19}, "活细胞", 13, muted},
             {{right - 265, 74, 265, 32}, "点击或拖动格子以绘制和擦除", 15, muted, vk_window_lib::Canvas::Align::Right}}};
}

inline void PrepareText(vk_window_lib::Canvas& canvas, const Layout& layout)
{
    for (const auto& caption : FixedCaptions(layout))
    {
        canvas.CacheText(caption.text, caption.size);
    }
    for (const auto& button : layout.buttons)
    {
        if (!button.label.empty()) canvas.CacheText(button.label, button_text_size);
    }
    canvas.CacheText(pause_label, button_text_size);
    for (const auto& speed : speeds)
    {
        canvas.CacheText(speed.label, button_text_size);
    }
    canvas.CacheText("0123456789", counter_size);
}

inline void DrawCaption(vk_window_lib::Canvas& canvas, const Caption& caption)
{
    const vk_window_lib::Point origin{caption.bounds.x, caption.bounds.GetCenterY() - caption.size / 2};
    canvas.DrawText(origin, caption.bounds.w, caption.text, caption.color, caption.size, caption.align);
}

inline void DrawGridBackground(vk_window_lib::Canvas& canvas, const Layout& layout, const vk_window_lib::Texture& background)
{
    canvas.RedrawTexture(background);
    const vk_window_lib::Rect grid{layout.grid.x - layout.panel.x, layout.grid.y - layout.panel.y, layout.grid.w, layout.grid.h};
    canvas.DrawRoundedRect({0, 0, layout.panel.w, layout.panel.h}, 12, field);
    for (int x = 0; x <= Board::columns; ++x)
    {
        canvas.DrawRect({grid.x + x * layout.cell_size, grid.y, 1, grid.h + 1}, lattice);
    }
    for (int y = 0; y <= Board::rows; ++y)
    {
        canvas.DrawRect({grid.x, grid.y + y * layout.cell_size, grid.w + 1, 1}, lattice);
    }
    (void)canvas.Present();
}

inline void DrawCells(vk_window_lib::Canvas& canvas, const Layout& layout, const Board& board, std::optional<Cell> hovered)
{
    for (int y = 0; y < Board::rows; ++y)
    {
        for (int x = 0; x < Board::columns; ++x)
        {
            if (!board.Alive({x, y})) continue;

            const auto box = layout.CellBounds({x, y});
            canvas.DrawRoundedRect({box.x + 1, box.y + 1, box.w - 1, box.h - 1}, 2, live);
        }
    }

    if (hovered) canvas.DrawRoundedOutline(layout.CellBounds(*hovered), 2, vk_window_lib::color_white, 1);
}

inline bool Draw(vk_window_lib::Canvas& canvas, const Layout& layout, const vk_window_lib::Texture& grid_background, const Board& board,
                 Pattern pattern, bool playing, std::string_view speed_label, vk_window_lib::Point pointer, Control pressed)
{
    if (!canvas.Redraw(paper)) return false;

    canvas.DrawRect({24, 64, layout.panel.w, 1}, rule);
    canvas.DrawTexture(layout.panel, grid_background);
    DrawCells(canvas, layout, board, layout.HitCell(pointer));
    for (const auto& caption : FixedCaptions(layout))
    {
        DrawCaption(canvas, caption);
    }
    const float right = layout.panel.GetRight();
    DrawCaption(canvas, {{right - 182, 24, 96, 36}, std::to_string(board.Generation()), counter_size, ink});
    DrawCaption(canvas, {{right - 76, 24, 76, 36}, std::to_string(board.Population()), counter_size, ink});
    for (const auto& button : layout.buttons)
    {
        const bool hot = button.bounds.Contains(pointer);
        auto fill = paper;

        if (PresetFor(button.control) == pattern) fill = Rgb(0xdae9cf);

        if (hot) fill = Rgb(0xe1e7d9);

        if (hot && pressed == button.control) fill = Rgb(0xcbd9c1);

        if (button.control == Control::Play)
        {
            fill = accent;

            if (hot) fill = Rgb(0x306b54);

            if (hot && pressed == button.control) fill = ink;
        }
        canvas.DrawRoundedRect(button.bounds, 8, fill, {.color = rule});
        Caption caption{button.bounds, button.label, button_text_size, ink, vk_window_lib::Canvas::Align::Center};

        if (button.control == Control::Speed) caption.text = speed_label;

        if (button.control == Control::Play)
        {
            const float x = button.bounds.x + 23, y = button.bounds.GetCenterY();
            caption.bounds.x += 13;
            caption.bounds.w -= 13;
            caption.color = vk_window_lib::color_white;
            if (playing)
            {
                caption.text = pause_label;
                canvas.DrawRect({x, y - 5, 3, 10}, live);
                canvas.DrawRect({x + 5, y - 5, 3, 10}, live);
            }

            else canvas.DrawTriangle({x, y - 6}, {x + 9, y}, {x, y + 6}, live);
        }
        DrawCaption(canvas, caption);
    }
    return canvas.Present() == vk_window_lib::Canvas::PresentResult::Presented;
}
