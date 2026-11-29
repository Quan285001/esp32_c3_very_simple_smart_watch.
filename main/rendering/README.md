# Rendering core

Project-owned deterministic rasterization core for the shared WebAssembly/native renderer.

## Current implementation

`rendering_core.h/.cpp` provides bounded tile operations:

- caller-owned RGB565 tile views; no heap allocation and no full-framebuffer requirement;
- fixed 240×240 circular-aperture clipping using integer pixel-center arithmetic;
- opaque RGB888-to-RGB565 high-bit truncation;
- half-away-from-zero coordinate normalization helper;
- filled half-open rectangles and filled circles;
- fixed 5×7 bitmap-glyph rasterization with integer scale 1–4 and strict row-bit validation;
- tile bounds, stride and invalid-geometry checks.

The API writes only to the caller's tile. A host test may use a full 240×240 array, while firmware can pass a scanline or a smaller tile. It does not own SPI/DMA buffers and has no display-driver dependency.

## Not implemented yet

- the bundled WFS Mono 5x7 v1 glyph table and UTF-8/string layout (the glyph primitive accepts caller-owned 7-row glyphs);
- declarative scene/object ordering and feature-matrix validation;
- WebAssembly build and Web Device Preview integration;
- firmware Design Runtime, GC9A01 adapter and DMA lifecycle;
- golden 240×240 framebuffer fixtures and measured ESP32-C3 performance.

The current code is an R1 primitive slice, not a complete renderer and not evidence of Web/firmware visual parity.
