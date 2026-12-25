# WFS R1 Visual Preview

This is a small command-line visual check, not a second renderer or GUI.
It compiles the production `main/rendering/rendering_core.cpp` directly and
renders a deliberately asymmetric 240x240 diagnostic scene in 32x32 tiles.
The scene labels TOP, LEFT, RIGHT and BOTTOM so horizontal/vertical flips are
visually obvious.

## Requirements

- CMake 3.16+
- A C++17 compiler (MSVC, GCC or Clang)
- Python 3.9+

No third-party image package is required. Python converts the renderer's PPM
output to PNG using only the standard library.

## Run on Windows

From the repository root:

```bat
python tools\visual_preview\render_preview.py
```

## Run on Linux/macOS

```sh
python3 tools/visual_preview/render_preview.py
```

The default output is `visual-preview.png` in the current directory. Override
it with `--output path/to/image.png`.

## Scope and limitations

- The C++ renderer and versioned WFS Mono font are the production firmware
  sources; this tool does not reimplement glyph drawing or scene rasterization.
- The host uses a full 240x240 RGB565 buffer only for inspection. Firmware
  continues to render bounded 32x32 tiles.
- This first diagnostic scene tests renderer output and orientation markers.
  It does not yet load a WFS1 package or simulate GC9A01 controller settings,
  SPI byte serialization, DMA, panel rotation or physical LCD behavior.
- A correct PNG proves only the host renderer's logical pixel layout. Compare
  it with the physical panel to isolate the downstream display-driver path.
