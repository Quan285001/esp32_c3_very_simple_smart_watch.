# Rendering Specification & Engineering Plan

> **Handbook chapter:** [Project Technical Handbook](../README.md#rendering-parity-web-and-esp32)  
> **Status:** ACTIVE DESIGN WORKSTREAM — R0 source audit completed; R1 firmware/Web subset integrated with frontend upload enforcement; R2 native/WASM prototype in progress; R3–R4 not started; R5 boot-time R1 scene/display path partially integrated; R6 hardware/dynamic validation pending  
> **Last reviewed:** 2026-11-29  
> **Target:** ESP32-C3 + GC9A01, 240×240, RGB565

This is the detailed rendering engineering reference. The Markdown Project Technical Handbook is the project-wide source for architecture and decisions; this file owns the rendering contract, feature scope, prototype gates and acceptance criteria.

## 1. Normative product requirement

A watch face accepted for device upload must be rendered on the ESP32-C3 according to the same visual rules used by the Web Watch Face Studio Device Preview. Matching only object types, approximate layout or general appearance is insufficient.

The long-term parity contract covers:
- canvas dimensions, circular clipping, coordinate origin, pixel-center convention, rounding and anchors;
- object order, visibility, transforms, rotation and opacity;
- geometry, line widths, joins/caps, arcs, fill and stroke;
- text glyph shape, metrics, baseline, alignment, spacing, weight and kerning;
- image sampling, crop/scale, orientation, RGB565 conversion and byte order;
- color conversion, alpha compositing and background reconstruction;
- deterministic effects and dynamic values (time, date, weather, battery);
- dirty-region updates without stale pixels.

The measurable target is identical 240×240 RGB565 output for deterministic scenes in the exact-match feature subset. Physical panel appearance may differ because of panel characteristics, viewing angle and calibration; unexplained framebuffer differences are not acceptable.

**Important distinction:** this is the product requirement, not the first prototype scope. The initial prototype is intentionally much smaller so that feasibility can be measured before the project commits to a full rasterization engine.

## 2. Source audit snapshot — 2026-11-29

Branch: firmware/phase0-foundation.

### Web preview
- web/app.js constructs preview objects primarily with DOM elements and CSS in renderCanvas().
- Analog clock and shape previews use SVG.
- Wave preview uses Canvas 2D.
- Text uses browser font/layout facilities and browser font fallbacks.
- The design model and shared/schemas/watch-face.schema.json are declarative; they do not define a deterministic pixel rasterization algorithm.
- The WFS1 exporter serializes the design model; it does not export a full-screen framebuffer as the only representation.

### Firmware
- main/wfs/ contains WFS1 envelope reader, bounded JSON syntax/manifest/layout validation, package verification, streaming source and ESP-IDF SHA-256 adapter.
- main/storage/ contains LittleFS volume, metadata codec/store/NVS session and face-package staging primitives.
- main/CMakeLists.txt registers WFS and storage code, but no scene renderer or GC9A01 watch-face rendering pipeline.
- No shared font reader or Web/native golden-framebuffer comparison suite was found in the inspected source inventory.

**Conclusion at the audit snapshot:** WFS1 validation was not rendering. Rendering validated layouts and reproducing Web preview pixels were NOT IMPLEMENTED at that point. The later R1 core progress is recorded in section 9 below.

## 3. Architecture direction — candidate, not frozen

### 3.1 Declarative scene + normative rendering contract

Keep watch-face descriptions declarative. WFS1 remains a package/container format candidate: 64-byte binary header + JSON manifest + JSON layout + binary assets. JSON is not inherently the cause of visual mismatch; different rasterization semantics are.

The Web Device Preview must expose the same device-supported subset accepted by firmware. Editor-only handles, selection outlines, guides and other editing overlays must stay outside the device framebuffer.

### 3.2 Shared C/C++ raster core candidate

Evaluate a small project-owned C/C++ rasterization core compiled:
- to WebAssembly for the browser Device Preview;
- to native C++ for host tests and, if measurements justify it, ESP32-C3 firmware.

The core must have a narrow deterministic API, caller-owned bounded memory and no DOM, browser APIs, dynamic code execution, filesystem, BLE or hardware access.

This is a candidate, not a frozen dependency. Measure WASM size/integration, build complexity and ESP32-C3 Flash/RAM/stack/CPU costs before adoption. If it is unsuitable, two platform renderers may be used only if they conform to the same versioned specification and pass the same golden-image suite. Do not embed a JavaScript engine solely to achieve pixel parity.

### 3.3 Intended data path — not integrated end-to-end

1. Web editor produces normalized declarative design.
2. WFS1 exporter serializes device-supported design and binary assets.
3. Firmware validates WFS1 and exposes bounded views.
4. Design Runtime converts validated layout into compact bounded scene records.
5. Shared/conformant raster core renders RGB565 tiles or scanlines.
6. Display adapter submits completed buffers to GC9A01.
7. Dynamic values arrive as bounded state snapshots; design JSON is not reparsed each tick.

The renderer must not own GPIO, BLE, NVS, LittleFS or driver lifecycle. The display adapter owns SPI/DMA.

## 4. Initial exact-match subset

R1 and R2 deliberately start with only these device-preview primitives:

| Feature | Initial rule | Included? |
|---|---|---|
| Canvas background | One opaque solid-color background, fixed 240×240 logical canvas | Yes |
| Text | One explicitly bundled bitmap font; fixed glyph bitmap, advance, baseline and supported character set | Yes |
| Rectangle | Filled, axis-aligned rectangle with integer pixel coordinates | Yes |
| Circle | Filled circle with integer center/radius and deterministic pixel inclusion rule | Yes |
| Object order | Stable source order or explicit deterministic z-order; one rule must be selected in R1 | Yes |
| Color | Defined RGB888-to-RGB565 conversion and byte order | Yes |

The exact glyph set, bitmap-font file format, coordinate convention, rectangle edge convention, circle inclusion rule, color rounding and z-order rule must be written down in R1 before the prototype is accepted.

### Explicitly excluded from the first prototype

- image decoding, image crop/scale and image sampling;
- alpha/transparency and blended layers;
- rotation, scaling transforms, subpixel coordinates and antialiasing;
- strokes, lines, arcs, analog hands and progress rings;
- wave, gradients, shadows and other effects;
- browser/system fonts and arbitrary font fallback.

These features are not removed from the product vision. They remain unsupported for the first prototype and must not silently appear in an uploadable preview subset. They can be added in later gates after the initial core is measured.

## 5. R1 prototype semantics — selected baseline

The following rules define the first deterministic prototype. They do not reduce the long-term product parity requirement; they define the deliberately small subset that can be implemented and compared without browser-dependent behavior.

### 5.1 Canvas, coordinates and clipping

- Logical canvas is exactly 240×240 pixels. Pixel indices are integer coordinates `x=0..239`, `y=0..239`.
- Object transform values are normalized to device pixels using round-half-away-from-zero: positive values use `floor(v + 0.5)`; negative values use `-floor(-v + 0.5)`. Non-finite values are invalid.
- `x`, `y`, `width` and `height` are rounded independently. Width and height must remain positive after rounding. Negative positions are allowed and are clipped; dimensions are not silently clamped.
- The object rectangle is half-open: `[x, x + width) × [y, y + height)`. A filled rectangle covers a pixel when its integer pixel coordinate lies in that half-open region.
- The physical circular aperture is applied after scene composition. Its center is `(120,120)`, radius is `120`, and a pixel is retained only when its center `(x+0.5,y+0.5)` is strictly inside the circle: `(x+0.5-120)^2 + (y+0.5-120)^2 < 120^2`. This matches the existing WFS image-export pixel-center convention.
- No antialiasing, subpixel coverage or filtering is used in R1.

### 5.2 Ordering, visibility and supported transforms

- Objects are composed in ascending integer `zIndex`. Equal z-indices preserve original source-array order. The source-array index is the deterministic tie-breaker; implementations must not rely on an unspecified sort.
- `visible:false` excludes an object. The default is visible.
- Every included object must have opacity exactly 1. Partial opacity, hidden-by-zero-opacity objects, rotation, scaling transforms, skew and non-top-left anchors are outside R1 and must be rejected for device preview/export rather than approximated.
- Unsupported properties must not be silently ignored when they can change the framebuffer.

### 5.3 Color and output representation

- R1 colors are opaque `#RRGGBB` sRGB values only. Alpha channels, CSS named colors, gradients and blend modes are not accepted in the device subset.
- RGB888 to RGB565 uses high-bit truncation: `((R >> 3) << 11) | ((G >> 2) << 5) | (B >> 3)`. No dithering or gamma adjustment is applied.
- The renderer's canonical pixel value is a 16-bit RGB565 integer. Golden byte streams serialize each value little-endian (low byte first). The panel adapter's SPI byte-order configuration is a separate display-driver concern and must be tested independently.

### 5.4 Primitive rules

| Primitive | R1 rule |
|---|---|
| Background | One opaque solid `#RRGGBB` color fills the square logical canvas before circular-aperture clipping. |
| Rectangle | Filled, axis-aligned, integer half-open bounds; no stroke, radius or border. |
| Circle | Filled circle only; transform width and height must be equal after rounding. Center is `(x + width/2, y + height/2)`, radius is `width/2`; coverage uses pixel centers and the strict `distance² < radius²` test. |
| Text | One bundled project-owned bitmap font, integer scale only, explicit glyph metrics and deterministic alignment. No browser/system font fallback. |

### 5.5 Initial bitmap text contract

The prototype font is named `WFS Mono 5x7 v1`. It is a fixed 5-column × 7-row monochrome glyph set with a 6-pixel horizontal advance and 8-pixel line height at scale 1. The first glyph repertoire is printable ASCII U+0020–U+007E (95 glyphs); Vietnamese and other Unicode ranges are intentionally outside R1 and require a later font-asset gate.

- Each glyph row is one byte; bit 4 is the leftmost pixel and bit 0 is the rightmost pixel. Bits 7–5 must be zero.
- Glyph rows are top-to-bottom. The glyph's top row is at the line origin; its baseline is the coordinate immediately below row 6. Space has no set pixels but retains the 6-pixel advance.
- Scale is an integer from 1 through 4, represented by `fontSize = 8 × scale` logical pixels. Scaling is nearest-neighbor replication; fractional scaling is invalid.
- Supported horizontal alignment is left, center or right within the object's transform box. The full text block is vertically centered in that box. For center alignment, an odd positive or negative leftover pixel is resolved by floor division (toward negative infinity), not by language-dependent rounding. Line breaks use LF; tabs and control characters are invalid.
- The supported text style is fixed: font family `WFS Mono 5x7 v1`, weight 400, letter spacing 0, no stroke, no shadow, no background fill and no per-glyph kerning. Text pixels use one opaque RGB888 color.
- Text is clipped by the logical canvas and circular aperture, not by the object's layout box. The layout box controls alignment only.
- Missing glyphs or unsupported text-style properties are validation errors. No replacement glyph or platform fallback is permitted.

The font's actual glyph table is now a versioned, hash-pinned binary asset. The C++ and browser representations are generated from the same canonical bytes.

**Bundled asset:** the canonical 665-byte `shared/rendering/wfs-mono-5x7-v1.bin` is converted from the printable ASCII subset of Adafruit's ST7565-LCD `ST7565/glcdfont.c`. The upstream file identifies this 5×7 font as public domain. The conversion stores 95 glyphs × 7 rows, with bit 4 leftmost. SHA-256: `e5d8046aa2059f42632c20175d1adae984a83ff8c48494c0108114025ec3441e`. `scripts/generate_wfs_mono_font.py` produces the C++ header and browser table from this canonical binary; CI checks both generated outputs. No Adafruit runtime library is linked.

### 5.6 R1 device-subset validation

Before a design is accepted for device rendering, the exporter/validator must reject any object or canvas property outside this matrix. The editor may continue to expose richer styling for project previews, but those properties must be visibly marked unsupported for device output until a later rendering gate implements them. R1 acceptance requires the Web Device Preview and firmware validator to consume the same feature matrix.

## 6. R1/R2 implementation gates

| Gate | Work | Exit condition | Current status |
|---|---|---|---|
| R0 | Audit Web preview, schema/exporter, firmware renderer/display inventory | Source map and NOT IMPLEMENTED list | SOURCE-INSPECTED |
| R1 | Freeze versioned semantics for solid background, bitmap text, filled rectangle/circle and RGB565; publish feature matrix | No ambiguous coordinate, glyph, edge, color or ordering rule for the initial subset | IN PROGRESS — tile primitives, text layout, scene composer, bundled font, optional normalized R1 workspace and WFS layout-to-scene adapter implemented; Web Studio now renders compatible WFS Mono text from the same bitmap asset. Exporter feature enforcement and full Web Device Preview integration pending |
| R2 | Build a tiny native + WASM feasibility prototype for only the R1 subset | Same deterministic scenes produce byte-identical RGB565 output; record WASM/build/resource trade-offs | IN PROGRESS — Emscripten CI PASS: direct native/WASM scene and WFS JSON→validator→adapter→renderer paths produce the same production-font RGB565 golden SHA-256; target resource measurements and Web integration pending |
| R3 | Decide adopt/fallback from measurements; extend primitives/assets only when justified | Written decision with measured constraints and next supported subset | NOT STARTED |
| R4 | Migrate Web Device Preview to the chosen shared/conformant renderer; keep editor overlays separate | Preview output matches the approved golden scenes | NOT STARTED |
| R5 | Implement firmware Design Runtime, bounded tile/scanline rasterizer and GC9A01 adapter | Host parity plus ESP-IDF build; display path integrated | PARTIAL — boot-time R1 WFS layout-to-scene adapter, bounded tile renderer and GC9A01 SPI/DMA output are integrated; dynamic state and physical visual proof remain pending |
| R6 | Add dynamic state, additional effects and hardware validation in bounded increments | Actual board parity, performance and stability gates pass | NOT STARTED — physical display, BLE transfer, storage persistence, timing and power validation are still pending |

### R2 memory rule

The host/WASM comparison harness may assemble a complete 240×240 RGB565 image in host memory for golden comparison. This does **not** authorize a full 115,200-byte framebuffer on the ESP32-C3. The embedded API must remain compatible with caller-owned scanline/tile output; target buffer size is a separately measured decision.

## 7. Golden-image verification

For each deterministic scene:
- render the same normalized scene on WebAssembly and native builds of the core;
- compare exact RGB565 bytes and SHA-256 hashes;
- on mismatch report differing pixel count and a machine-readable difference summary;
- require exact match for the initial shared-core subset;
- keep scene inputs and bitmap font assets versioned and deterministic.

Initial golden scenes must include:
1. solid background color and RGB565 conversion boundary values;
2. short bitmap text strings covering every supported glyph, spacing and baseline;
3. filled rectangles touching canvas edges and crossing the circular display boundary;
4. circles with odd/even diameters and centers near clipping boundaries;
5. overlapping shapes/text to verify the selected draw order.

A browser screenshot alone is not sufficient. The test compares framebuffer bytes from the renderer, not UI chrome or editor overlays.

Later suites may add rotation, alpha, image crop/scale, arcs, wave state, dirty-region restoration and dynamic inputs after those features are specified.

## 8. Resource and acceptance policy

- Keep core memory caller-owned and bounded; no hidden unbounded allocation.
- Measure host/WASM output size and execution time separately from ESP32-C3 target RAM, stack, Flash and CPU.
- Do not infer ESP32-C3 performance from host timing.
- Do not choose WASM/native sharing only because it is architecturally elegant; adopt it only if the measured integration and resource cost is acceptable.
- Unsupported design properties must be rejected for device upload or explicitly marked editor-only.
- Every expansion of the supported subset requires updated specification, feature matrix and golden tests.

## 9. Current evidence boundary

R0 is SOURCE-INSPECTED. R1 is IN PROGRESS: bounded tile raster primitives and a 5×7 glyph drawing primitive are implemented in C++, registered in the ESP-IDF component, and covered by strict host + ASan/UBSan tests. The text-layout primitive, bounded scene composer and bundled WFS Mono font table are implemented. Scene composition sorts by ascending z-index with source-order tie-breaking and validates the full scene before modifying the destination tile. A deterministic synthetic-font R1 scene has a native RGB565 little-endian SHA-256 golden (`b34a90770d3271c250111b61884eb622f0d0cfb42b15d2f5d6b528641a509020`). The WFS layout-to-scene adapter and exporter/validator feature-matrix enforcement remain pending. The Emscripten prototype now compiles the renderer, WFS layout validator and R1 scene adapter. Both a direct normalized scene and a real WFS JSON fixture routed through validation + adaptation produce the same RGB565 SHA-256 `5aaefe361eaf0287fbbe3fe6e9afd376014e87d12400cc3620f4042401e60777`. CI used Emscripten 3.1.69; the generated prototype artifacts were 62 KiB WASM + 8.4 KiB JavaScript glue. These sizes cover this narrow test prototype only, not a complete preview/runtime bundle. This is not yet evidence of Web Device Preview integration or ESP32 runtime performance. R2 is in progress; R3–R6 have not started. There is no complete firmware watch-face renderer, Web/native framebuffer parity, GC9A01 visual output or hardware performance result. Hardware checks remain BLOCKED until the board is available.

## 10. Hardware bring-up update — 2026-12-25

The ESP32-C3 DevKitM-1 was physically booted with firmware version `87b3bcd`. The monitor confirms a 4 MB flash device, the expected factory/LittleFS partition layout, GC9A01 initialization at 20 MHz, and successful submission of the bounded diagnostic scene. This confirms the initialization and transfer path is executing; it does not establish visual correctness or refresh performance.

Observed hardware issues:
- The user reports the displayed content is horizontally mirrored. The display adapter now applies `esp_lcd_panel_mirror(panel, true, false)` after panel initialization, keeping orientation correction in the GC9A01 controller rather than changing renderer coordinates. This is a first hardware correction and must be visually checked; if the physical result is not correct, the mirror axes must be adjusted.
- Full-scene refresh currently uses 64 sequential 32×32 tile transfers. The adapter now logs total scene-refresh elapsed microseconds and tile count so the next monitor capture can quantify the cost before changing tile dimensions, SPI frequency or buffering.
- LittleFS mount fails with `Corrupted dir pair` / `-84`; runtime correctly enters storage-degraded mode. No auto-format, partition erase or NVS erase is permitted. Filesystem recovery remains blocked pending explicit authorization and a non-destructive assessment.
- The monitor reports a checksum mismatch between the flashed image and the local built application. Rebuild and reflash the exact current branch head after reviewing the partition table; do not treat this boot as proof that the current source and flashed binary are identical.

The 5×7 bitmap font and R1 feature limitations remain unchanged. Analog hands, arbitrary browser fonts, image rendering and dynamic watch state are not yet part of the firmware R1 renderer. R5 remains PARTIAL and physical visual/performance acceptance is pending.


## 11. Host visual preview tool — 2026-12-25

`tools/visual_preview/render_preview.py` builds a small native executable from
the production `main/rendering/rendering_core.cpp` and the production WFS Mono
font table. It renders a deterministic 240x240 diagnostic scene through
`render_scene_tile()` in 32x32 tiles, then exports a PNG without third-party
Python image dependencies.

The scene is intentionally asymmetric: TOP, LEFT, RIGHT and BOTTOM labels
plus distinct colored edge markers expose horizontal and vertical reflection
and make basic placement errors visible. The host framebuffer is assembled
only for inspection; the ESP32 renderer remains tile-bounded.

Run from the repository root:

```sh
python tools/visual_preview/render_preview.py
```

The output defaults to `visual-preview.png`. CMake and a C++17 compiler are
required. GitHub Actions builds the tool on Linux and Windows and uploads the
PNG artifact.

**Evidence boundary:** this is a real execution of the production renderer,
not an independently reimplemented preview. It currently renders a diagnostic
scene constructed in C++; it does not yet parse a WFS1 package. It does not
simulate GC9A01 MADCTL/controller mirror settings, SPI serialization, DMA or
panel glass orientation. Therefore a correct PNG proves logical renderer
orientation only. A mismatch between the PNG and the physical panel narrows
the fault to the downstream display path, but the board must still be checked
to identify the exact driver/controller setting.
