# Rendering Parity Plan — Web Watch Face Studio ↔ ESP32-C3

- **Status:** APPROVED DIRECTION / RESEARCH AND DESIGN REQUIRED
- **Priority:** HIGH — prerequisite for implementing the production renderer
- **Date:** 2026-11-29
- **Target:** ESP32-C3 + GC9A01, 240×240, RGB565
- **Scope:** visual parity between the Web preview and the watch display

## 1. Product requirement (normative)

A watch face accepted for device upload must be rendered on the ESP32-C3 according to the same visual rules used by the Web Watch Face Studio preview. The result must match the preview as closely as the display pipeline permits. Matching only object types, approximate layout or general appearance is insufficient.

The parity contract covers, where supported:
- canvas dimensions, circular clipping, coordinate origin, pixel rounding and anchors;
- object order, visibility, transforms, rotation and opacity;
- geometry, line widths, joins/caps, arcs and shape fill/stroke;
- text glyph shape, metrics, baseline, alignment, spacing and weight;
- image sampling, crop/scale, RGB565 conversion and byte order;
- color conversion, alpha compositing and background reconstruction;
- deterministic effects and dynamic values (time, date, weather, battery);
- update/dirty-region behavior without stale pixels.

The primary measurable target is identical 240×240 RGB565 framebuffer output for deterministic static test scenes wherever both targets use the same raster core and assets. If a feature cannot meet exact equality, its tolerance and reason must be explicitly documented and tested. Physical panel appearance can still differ because of panel, viewing angle, calibration and electrical characteristics; that is not a reason to accept unexplained framebuffer differences.

## 2. Current repository audit (source-inspected 2026-11-29)

Branch inspected: `firmware/phase0-foundation`.

### Web side — editor preview exists, but is not a single shared raster renderer

- `web/app.js` currently builds the preview primarily from HTML DOM elements and CSS styles in `renderCanvas()`.
- Analog clock and shape previews use SVG construction.
- The wave preview uses Canvas 2D.
- Text uses browser font facilities / CSS; preview font loading and system font fallbacks are browser-side.
- The Web design model and `shared/schemas/watch-face.schema.json` are declarative; they do not themselves define the exact pixel rasterization algorithm.
- `web/app.js` exports WFS1 from the design model. It does not export a final full-screen framebuffer as the only representation.

### Firmware side — package validation exists; renderer does not

Present under `main/wfs/`:
- WFS1 envelope/package reader and streaming source;
- bounded JSON syntax, manifest and layout validators;
- package verification and ESP-IDF SHA-256 adapter.

Present under `main/storage/`:
- LittleFS volume adapter, metadata codec/store/NVS session and face package staging source.

Not found in the current `main/` source inventory:
- a design-to-render runtime adapter that turns validated layout objects into render commands;
- a C/C++ scene renderer or rasterizer;
- a GC9A01 display integration path for watch-face scene output;
- shared font/raster assets consumed by both preview and firmware;
- Web-vs-firmware golden framebuffer comparison tests.

`main/CMakeLists.txt` registers storage and WFS validation sources, but no renderer or display driver source. The current Phase 0 work therefore has **not** implemented the visual rendering path discussed in this plan.

### Existing rendering-related future ideas

- `long_term_vision/rendering/RENDER-001-shared-javascript-watch-face.md` explores running the same JavaScript watch-face source on both targets. It is an exploratory idea, not implemented.
- `long_term_vision/rendering/FONT-001-shared-bitmap-font-assets.md` explores shared bitmap font assets. It is also not implemented.
- These ideas are relevant, but the project does not need to execute arbitrary watch-face JavaScript on the ESP32 to achieve visual parity.

## 3. Architecture direction

### 3.1 One declarative scene, one normative rendering contract

Keep the design model declarative. WFS1 remains the transport/container candidate: binary header + JSON manifest/layout + binary assets. JSON is not the cause of visual mismatch; different rendering semantics are.

Define a versioned Rendering Specification that normatively defines coordinate units, transforms, ordering, clipping, geometry, text metrics, image sampling, color representation, alpha blending, rounding and deterministic time/state inputs. The Web editor must preview the same device-supported subset that the firmware accepts.

### 3.2 Preferred prototype: shared rasterization core

Evaluate a small project-owned C/C++ raster core with:
- a WebAssembly build used by the browser preview;
- a native C++ build used by firmware and host tests;
- a narrow, deterministic API that consumes normalized scene objects and writes bounded RGB565 tiles/scanlines;
- no DOM, browser APIs, dynamic code execution, filesystem, BLE or hardware access inside the core.

This is a preferred candidate to prototype, not yet a frozen dependency or unconditional implementation decision. Measure WASM bundle size, browser integration, ESP32-C3 Flash/RAM/stack/CPU, build complexity and tile performance before adoption.

If the shared native/WASM core is too expensive or impractical, the fallback is two platform renderers that conform to the same normative specification and pass the same golden-image suite. Do not fall back to loosely similar independent implementations.

Do not introduce an embedded JavaScript engine merely to make previews look alike. Executable watch-face scripts add runtime, memory, scheduling and failure-containment costs and are not required for the stated goal.

### 3.3 Renderer pipeline

1. Web editor produces a normalized declarative design model.
2. WFS1 exporter serializes the device-supported design and binary assets.
3. Firmware validates WFS1 and exposes bounded views of the design/assets.
4. Design Runtime converts validated data into a compact, bounded scene representation.
5. Shared/conformant raster core renders scene regions into RGB565 tiles or scanlines.
6. Display adapter sends completed pixel buffers to GC9A01.
7. Dynamic data is supplied as a bounded state snapshot; it does not require reparsing the design on every tick.

The display driver owns SPI/DMA. The renderer must not own GPIO, BLE, NVS, LittleFS or driver lifecycle.

## 4. Rendering rules that must be specified

- **Coordinate system:** logical 240×240 pixels, origin, pixel-center convention, rounding and clipping.
- **Transforms:** anchor semantics, transform order, rotation center, opacity and nested/group behavior if groups are supported.
- **Scene order:** stable z-order and deterministic tie-breaking.
- **Geometry:** line rasterization, circle/arc algorithms, stroke alignment, caps, joins and fill rules.
- **Text:** shared font asset format, glyph coverage, metrics, kerning, baseline, line height, alignment and missing-glyph behavior. Do not depend on browser system fonts for uploaded designs.
- **Color:** canonical color space/input, conversion to RGB565, rounding and byte order.
- **Compositing:** defined integer alpha-blend equation and rounding; transparent objects must reconstruct the background correctly.
- **Images:** supported encodings, crop/fit, scaling filter, orientation and decode-buffer limits.
- **Effects:** exact supported wave/gradient/shadow/antialias behavior, or reject/mark unsupported rather than silently approximating.
- **Dynamic values:** deterministic clock/date/weather inputs for tests; update cadence is separate from rasterization.
- **Resource limits:** max objects, assets, dimensions, nesting, temporary RAM, stack and execution time.

Every feature shown in the Web preview must be classified as:
1. device-supported and parity-tested;
2. editor-only / not uploadable;
3. unsupported and rejected with a clear reason.

## 5. Implementation plan and gates

### R0 — Repository rendering audit (completed as source inspection)
- Map all Web preview paths (DOM/CSS, SVG, Canvas, fonts, image composition).
- Map all firmware rendering/display source and build registration.
- Compare editor model, schema, WFS exporter and firmware layout validator.
- Record gaps without changing firmware behavior.

**Exit:** source map and explicit NOT IMPLEMENTED list exist.

### R1 — Rendering Specification and feature matrix
- Write the versioned rendering contract.
- Build a matrix for every editable/previewed feature, WFS serialization, firmware validation and renderer support.
- Choose initial supported subset; remove unsupported controls from upload eligibility, not necessarily from editor-only design features.
- Define deterministic golden scenes and expected RGB565 output.

**Exit:** no ambiguous semantics for the first renderable subset.

### R2 — Shared-core feasibility prototype
- Implement only a small proof: pixel fill, clipping, line, rectangle, circle, rotation, alpha blend and a tiny bitmap font.
- Build same core for WebAssembly and host/native C++.
- Compare output hashes and per-pixel diffs.
- Measure ESP32-C3 memory/CPU using host estimates only as preliminary; actual target measurements remain mandatory later.

**Exit:** adopt shared core only if resource and integration budgets are acceptable; otherwise use spec-conformant independent renderers.

### R3 — Core rasterization and shared assets
- Implement selected primitive set, fixed-point/integer rules where useful, deterministic clipping and RGB565 output.
- Establish shared bitmap font asset pipeline and glyph metrics.
- Add image decode/crop/scale path with bounded buffers.
- Add alpha compositing only with exact tests and explicit RAM/CPU cost.
- Reject unsupported effects/features at export/validation time.

**Exit:** host golden-image suite passes for all supported primitives.

### R4 — Web preview migration
- Route device-preview rendering through the same WASM core (or a renderer proven conformant to the same spec).
- Keep editor handles, selection overlays and UI decoration outside the device framebuffer.
- Clearly distinguish device preview from editor-only overlays.
- Stop using browser-only font/layout behavior for device-supported objects.

**Exit:** Web preview framebuffer matches the shared-core golden output.

### R5 — Firmware Design Runtime + renderer
- Convert validated WFS layout into bounded scene records.
- Render to a small tile/scanline buffer; no full framebuffer by default.
- Rebuild dirty regions bottom-to-top, including old and new bounds and background restoration.
- Keep driver/DMA ownership and completion rules separate.
- Integrate GC9A01 only after host output is stable.

**Exit:** ESP host renderer matches Web/golden RGB565 output; ESP-IDF build passes.

### R6 — Device integration and dynamic behavior
- Load active WFS from LittleFS; apply verified metadata/slot selection.
- Supply time/date/weather/battery snapshots to dynamic objects.
- Verify periodic updates, custom backgrounds, wave animation and sleep/power behavior.
- Benchmark render-only, SPI-only and combined time, heap, largest block, stack and CPU.
- Test BLE/storage contention only after transfer integration.

**Exit:** hardware visual comparison, performance and stability gates pass on the actual board.

## 6. Golden-image verification

For every deterministic test scene:
- render the same normalized scene with the Web and host/native targets;
- compare exact RGB565 bytes and SHA-256 hashes;
- on mismatch, report pixel count, maximum channel error, mean absolute error and a difference image;
- keep exact-match requirements for deterministic shared-core output;
- use documented per-feature tolerances only where hardware-specific or intentionally different algorithms make exact equality impossible.

Test scenes must include clipping at the circular edge, subpixel/negative positions, rotation, overlap/z-order, opacity, stroke/fill, arcs, font metrics and glyph coverage, image crop/scale, wave state and background restoration.

A Web preview screenshot alone is not a golden reference. The golden reference must be produced by a deterministic renderer from a fixed scene/state input.

## 7. Resource and product constraints

- Preserve ESP32-C3 internal RAM constraints; no PSRAM assumption.
- Prefer bounded tile/scanline rendering; do not allocate a full 240×240 framebuffer by default.
- Avoid runtime parsing of the full JSON design on every frame.
- Avoid an embedded JS engine unless a separately justified feature requires it.
- Keep BLE off outside explicit user-initiated transfer sessions.
- Do not finalize flash partition sizing until actual flash capacity is read using `esptool --chip esp32c3 -p PORT flash-id`.
- Reliability, low resource use, battery life and maintainability outrank unsupported visual effects.

## 8. Acceptance criteria

The rendering system is ready for product integration only when:
1. Rendering Specification is versioned and linked to the WFS contract.
2. Every Web preview feature is classified for device support.
3. The same deterministic scene produces identical RGB565 output across Web and native render targets for the exact-match subset.
4. Text uses shared font data and shared metrics, not platform-default font substitution.
5. Unsupported effects are rejected or explicitly editor-only.
6. Firmware renders from bounded scene data into measured tile/scanline buffers.
7. GC9A01 output is visually checked on hardware and no stale pixels, ghosting or tearing are introduced.
8. Host tests, ESP-IDF build and hardware tests are reported separately.

## 9. Current status

- R0 source inspection: **SOURCE-INSPECTED**.
- R1 specification: **NOT STARTED**.
- R2 shared-core prototype: **NOT STARTED**.
- R3–R6: **NOT STARTED**.
- No Web-vs-firmware framebuffer parity, target rendering or GC9A01 watch-face rendering is claimed as implemented.
