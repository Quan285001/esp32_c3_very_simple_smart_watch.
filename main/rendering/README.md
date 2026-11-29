# Rendering core

Project-owned deterministic rasterization core for the shared WebAssembly/native renderer.

## Current implementation

`rendering_core.h/.cpp` provides bounded tile operations:

- caller-owned RGB565 tile views; no heap allocation and no full-framebuffer requirement;
- fixed 240×240 circular-aperture clipping using integer pixel-center arithmetic;
- opaque RGB888-to-RGB565 high-bit truncation;
- half-away-from-zero coordinate normalization helper;
- filled half-open rectangles and filled circles;
- fixed 5×7 glyph rasterization with integer scale 1–4 and strict row-bit validation;
- printable-ASCII multiline text layout with LF, left/center/right alignment, 6-pixel advance, 8-pixel line height, and vertical centering;
- compact caller-owned scene records for filled rectangles, filled circles and text, composed in ascending z-index with stable source-order ties;
- fixed 128-object maximum and a 128-bit stack ordering workspace; no heap allocation;
- full-scene structural preflight before the destination tile is initialized or drawn;
- deterministic native full-frame test scene with a little-endian RGB565 SHA-256 golden hash.
- validation is completed before drawing text, so malformed input does not leave a partially rendered string;
- tile bounds, stride and invalid-geometry checks.

The text API accepts a caller-owned 95-glyph × 7-row table. This keeps font storage independent from the rasterizer and allows the same exact bytes to be consumed by native and WebAssembly builds. The actual versioned WFS Mono font table is not yet committed.

The API writes only to the caller's tile. A host test may use a full 240×240 array, while firmware can pass a scanline or a smaller tile. It does not own SPI/DMA buffers and has no display-driver dependency.

## Not implemented yet

- the bundled, provenance- and hash-pinned WFS Mono 5x7 v1 glyph table;
- WFS layout-to-scene adapter and exporter/firmware feature-matrix validation;
- WebAssembly build and Web Device Preview integration;
- firmware Design Runtime, GC9A01 adapter and DMA lifecycle;
- golden 240×240 framebuffer fixtures and measured ESP32-C3 performance.

The current code is an R1 primitive/text-layout slice, not a complete renderer and not evidence of Web/firmware visual parity.
