# Game of Life

English · [中文](../../zh-CN/examples/game-of-life.md) · [API](../API.md) · [Examples](README.md)

Run the desktop demo from the repository root. Drag across the board to draw or erase cells. Space toggles playback. The right arrow advances one generation.

[Build and run on macOS or Windows](../../../README.md#run-game-of-life)

## Source walkthrough

- In [main.cpp](../../../examples/main.cpp), `Application` runs the event loop and `Window` owns the input queue and canvas. `Demo` handles input, calls `Board::Step` at the selected rate and calls `DemoView::Draw` when a redraw is due.
- In [life.hpp](../../../examples/life.hpp), `Board` stores the live cells and computes the next generation. `Cell` identifies a column and row, and `Pattern` selects the initial arrangement.
- In [view.hpp](../../../examples/view.hpp), `Layout` computes drawing bounds and uses them to find the button or cell under the pointer. `Controls` tracks playback, hover and press states. `DemoView` reuses the grid texture and caches all ten digits so the counter can advance from 99 to 100 without loading new glyphs.

## Related API

[Run the event loop](../API.md#run-the-event-loop) · [Cache and remove glyphs](../API.md#cache-and-remove-glyphs) · [`RenderTexture` offscreen targets](../API.md#rendertexture-offscreen-targets)
