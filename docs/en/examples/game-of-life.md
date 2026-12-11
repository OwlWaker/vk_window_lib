# Game of Life

English · [中文](../../zh-CN/examples/game-of-life.md) · [API](../API.md) · [Examples](README.md)

Run the desktop demo from the repository root. Drag across the board to draw or erase cells. Space toggles playback. The right arrow advances one generation.

[Build and run on macOS or Windows](../../../README.md#run-game-of-life)

## Source walkthrough

- [main.cpp](../../../examples/main.cpp) drains input, advances the simulation and waits for the next event or tick.
- [life.hpp](../../../examples/life.hpp) stores the cells and computes the next generation.
- [view.hpp](../../../examples/view.hpp) caches the grid in a render texture and prepares the digits for the generation counter. The counter can advance from 99 to 100 without loading new glyphs.

## Related API

[Run the event loop](../API.md#run-the-event-loop) · [Cache and remove glyphs](../API.md#cache-and-remove-glyphs) · [`RenderTexture` offscreen targets](../API.md#rendertexture-offscreen-targets)
