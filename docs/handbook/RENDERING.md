# Rendering Specification & Engineering Plan

> **Handbook chapter:** [Project Technical Handbook](../README.md#rendering-parity-web-and-esp32)  
> **Status:** ACTIVE DESIGN WORKSTREAM — R0 source audit completed; R1–R6 not started  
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

**Conclusion:** WFS1 validation is not rendering. Rendering validated layouts and reproducing Web preview pixels are NOT IMPLEMENTED in this snapshot.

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

## 5. R1/R2 implementation gates

| Gate | Work | Exit condition | Current status |
|---|---|---|---|
| R0 | Audit Web preview, schema/exporter, firmware renderer/display inventory | Source map and NOT IMPLEMENTED list | SOURCE-INSPECTED |
| R1 | Freeze versioned semantics for solid background, bitmap text, filled rectangle/circle and RGB565; publish feature matrix | No ambiguous coordinate, glyph, edge, color or ordering rule for the initial subset | NOT STARTED |
| R2 | Build a tiny native + WASM feasibility prototype for only the R1 subset | Same deterministic scenes produce byte-identical RGB565 output; record WASM/build/resource trade-offs | NOT STARTED |
| R3 | Decide adopt/fallback from measurements; extend primitives/assets only when justified | Written decision with measured constraints and next supported subset | NOT STARTED |
| R4 | Migrate Web Device Preview to the chosen shared/conformant renderer; keep editor overlays separate | Preview output matches the approved golden scenes | NOT STARTED |
| R5 | Implement firmware Design Runtime, bounded tile/scanline rasterizer and GC9A01 adapter | Host parity plus ESP-IDF build; display path integrated | NOT STARTED |
| R6 | Add dynamic state, additional effects and hardware validation in bounded increments | Actual board parity, performance and stability gates pass | NOT STARTED |

### R2 memory rule

The host/WASM comparison harness may assemble a complete 240×240 RGB565 image in host memory for golden comparison. This does **not** authorize a full 115,200-byte framebuffer on the ESP32-C3. The embedded API must remain compatible with caller-owned scanline/tile output; target buffer size is a separately measured decision.

## 6. Golden-image verification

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

## 7. Resource and acceptance policy

- Keep core memory caller-owned and bounded; no hidden unbounded allocation.
- Measure host/WASM output size and execution time separately from ESP32-C3 target RAM, stack, Flash and CPU.
- Do not infer ESP32-C3 performance from host timing.
- Do not choose WASM/native sharing only because it is architecturally elegant; adopt it only if the measured integration and resource cost is acceptable.
- Unsupported design properties must be rejected for device upload or explicitly marked editor-only.
- Every expansion of the supported subset requires updated specification, feature matrix and golden tests.

## 8. Current evidence boundary

R0 is SOURCE-INSPECTED. R1–R6 are NOT STARTED. There is no firmware watch-face rendering, Web/native framebuffer parity, GC9A01 visual output or hardware performance result. Hardware checks remain BLOCKED until the board is available.
