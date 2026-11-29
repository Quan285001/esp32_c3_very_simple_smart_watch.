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
- deterministic native full-frame test scene using the production font, pinned to SHA-256 `5aaefe361eaf0287fbbe3fe6e9afd376014e87d12400cc3620f4042401e60777` over little-endian RGB565 bytes;
- shared golden-scene helper used by native and Emscripten/WASM verification.
- validation is completed before drawing text, so malformed input does not leave a partially rendered string;
- tile bounds, stride and invalid-geometry checks.

The text API accepts a 95-glyph × 7-row table. The canonical 665-byte binary is stored at `shared/rendering/wfs-mono-5x7-v1.bin`; the firmware header and browser JavaScript table are generated from it. The font asset SHA-256 is `e5d8046aa2059f42632c20175d1adae984a83ff8c48494c0108114025ec3441e`. The source is Adafruit ST7565-LCD's public-domain 5×7 font data; no library dependency is added.

The API writes only to the caller's tile. A host test may use a full 240×240 array, while firmware can pass a scanline or a smaller tile. It does not own SPI/DMA buffers and has no display-driver dependency.

## Not implemented yet

- Web Device Preview integration and measured ESP32-C3 Flash/RAM/stack/CPU feasibility;
- WFS layout-to-scene adapter and exporter/firmware feature-matrix validation;
- WFS layout-to-scene adapter and exporter/firmware feature-matrix validation;
- firmware Design Runtime, GC9A01 adapter and DMA lifecycle;
- golden 240×240 framebuffer fixtures and measured ESP32-C3 performance.

The current code is an R1 primitive/text/scene slice. A narrow native/WASM golden scene passes byte-identical RGB565 SHA-256 comparison; this is not a complete renderer, Web Device Preview integration or evidence of ESP32 firmware visual parity.
