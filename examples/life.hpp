#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <string_view>

// Selects the initial arrangement of live cells.
enum class Pattern
{
    Pulsars,
    GliderGun,
    Blank
};

// A column and row on the board, independent of the window size.
struct Cell
{
    int x;
    int y;

    bool operator==(const Cell&) const = default;
};

// Stores live cells and computes the next generation without any window or drawing state.
class Board
{
  public:
    static constexpr int columns = 104;
    static constexpr int rows = 48;

    Board()
    {
        Load(Pattern::Pulsars);
    }

    bool Alive(Cell cell) const
    {
        return cells_[cell.y][cell.x];
    }
    void Set(Cell cell, bool alive)
    {
        cells_[cell.y][cell.x] = alive;
    }
    std::uint64_t Generation() const
    {
        return generation_;
    }

    int Population() const
    {
        int count = 0;
        for (const std::array<bool, columns>& row : cells_)
        {
            count += static_cast<int>(std::ranges::count(row, true));
        }
        return count;
    }

    void Load(Pattern pattern)
    {
        static constexpr std::array<std::string_view, 13> pulsar{"..OOO...OOO..", "", "O....O.O....O", "O....O.O....O", "O....O.O....O",
                                                                 "..OOO...OOO..", "", "..OOO...OOO..", "O....O.O....O", "O....O.O....O",
                                                                 "O....O.O....O", "", "..OOO...OOO.."};
        static constexpr std::array<std::string_view, 9> gun{"........................O",
                                                             "......................O.O",
                                                             "............OO......OO............OO",
                                                             "...........O...O....OO............OO",
                                                             "OO........O.....O...OO",
                                                             "OO........O...O.OO....O.O",
                                                             "..........O.....O.......O",
                                                             "...........O...O",
                                                             "............OO"};

        cells_ = {};
        generation_ = 0;

        switch (pattern)
        {
        case Pattern::Pulsars:

            for (int x : {2, 19, 36})
            {
                Stamp({x, 5}, pulsar);
            }
            break;

        case Pattern::GliderGun: Stamp({8, 7}, gun); break;
        case Pattern::Blank: break;
        }
    }

    void Step()
    {
        decltype(cells_) next{};
        for (int y = 0; y < rows; ++y)
        {
            for (int x = 0; x < columns; ++x)
            {
                int neighbors = 0;
                for (int dy = -1; dy <= 1; ++dy)
                {
                    for (int dx = -1; dx <= 1; ++dx)
                    {
                        if (dx == 0 && dy == 0) continue;

                        neighbors += cells_[(y + dy + rows) % rows][(x + dx + columns) % columns];
                    }
                }
                next[y][x] = neighbors == 3 || (cells_[y][x] && neighbors == 2);
            }
        }
        cells_ = next;
        ++generation_;
    }

  private:
    void Stamp(Cell origin, std::span<const std::string_view> pattern)
    {
        for (const std::string_view row : pattern)
        {
            int x = origin.x;
            for (const char mark : row)
            {
                if (mark == 'O') Set({x, origin.y}, true);

                ++x;
            }
            ++origin.y;
        }
    }

    std::array<std::array<bool, columns>, rows> cells_{};
    std::uint64_t generation_ = 0;
};
