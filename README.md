# Mini Paint

Mini Paint is a polished OpenGL 2D drawing application written in C++17 and
FreeGLUT. It includes manual implementations of the DDA line algorithm,
Midpoint Circle algorithm, polygon outline construction, and Flood-Fill.
Interface text is rendered with the installed Lexend Deca font through
FreeType.

## Build

```bash
cmake -S . -B build
cmake --build build -j
./build/mini-paint
```

## Controls

- Select a drawing tool from the left toolbar.
- Left-click or drag on the white canvas to draw.
- For polygons, click vertices and press Enter to close the shape.
- Press Escape to cancel the current operation.
- Press Ctrl+Z to undo and Ctrl+Y to redo.
- Press Ctrl+S or F5 to save `mini-paint.png`.
- Press Delete or use the Clear button to clear the canvas.
- Use `+` and `-` to adjust stroke and point sizes.
- Use the arrow keys to pan and F5 or Ctrl+S to export the PNG.
- Use the zoom controls in the top toolbar to change the canvas zoom.

## Tests

```bash
ctest --test-dir build --output-on-failure
```

## Dependencies

The project uses FreeGLUT, OpenGL, CMake, libpng, and FreeType. Lexend Deca
must be discoverable by Fontconfig. No application framework is required.