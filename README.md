# Mini Paint

Mini Paint is a polished OpenGL 2D drawing application written in C++17 and
FreeGLUT. It includes manual implementations of the DDA line algorithm,
Midpoint Circle algorithm, polygon outline construction, and Flood-Fill.
Interface text uses FreeGLUT's built-in bitmap fonts, with a larger size for
headings. The application does not load or depend on custom font files.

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
- On first launch, choose Start Tour to follow the interactive walkthrough.
  Use Help in the toolbar to replay it later; Escape or Skip closes it.

Onboarding completion is saved in
`$XDG_CONFIG_HOME/mini-paint/settings`, or
`~/.config/mini-paint/settings` when `XDG_CONFIG_HOME` is unset.

## Tests

```bash
ctest --test-dir build --output-on-failure
```

## Dependencies

The project uses FreeGLUT, OpenGL, CMake, and libpng. No custom font
installation or application framework is required.