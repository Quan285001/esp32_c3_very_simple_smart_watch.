# Rendering Specification & Engineering Plan

> **Handbook chapter:** [Project Technical Handbook](index.html#rendering)  
> **Status:** ACTIVE DESIGN WORKSTREAM — R0 source audit completed; R1–R6 not started  
> **Last reviewed:** 2026-11-29  
> **Target:** ESP32-C3 + GC9A01, 240×240, RGB565

This file is the detailed engineering reference for rendering. The HTML handbook is the project-wide navigation and architecture guide; this document retains the detailed rendering requirements, candidate evaluation, test gates and font/asset notes.

## 1. Normative product requirement

A watch face accepted for device upload must be rendered on the ESP32-C3 according to the same visual rules used by the Web Watch Face Studio Device Preview. Matching only object types, approximate layout or general appearance is insufficient.

The parity contract covers:
- canvas dimensions, circular clipping, coordinate origin, pixel-center convention, rounding and anchors;
- object order, visibility, transforms, rotation and opacity;
- geometry, line widths, joins/caps, arcs, fill and stroke;
- text glyph shape, metrics, baseline, alignment, spacing, weight and kerning;
- image sampling, crop/scale, orientation, RGB565 conversion and byte order;
- color conversion, alpha compositing and background reconstruction;
- deterministic effects and dynamic values (time, date, weather, battery);
- dirty-region updates without stale pixels.

The measurable target is identical 240×240 RGB565 output for deterministic static scenes wherever the Web and native targets use the same raster core and assets. If a feature cannot meet exact equality, its tolerance and reason must be documented and tested. Physical panel appearance may differ due to panel characteristics, viewing angle and calibration; that does not excuse unexplained framebuffer differences.

## 2. Source audit snapshot — 2026-11-29

Branch: `firmware/phase0-foundation`.

### Web preview
- `web/app.js` constructs preview objects primarily with DOM elements and CSS in `renderCanvas()`.
- Analog clock and shape previews use SVG.
- Wave preview uses Canvas 2D.
- Text uses browser font/layout facilities and browser font fallbacks.
- The design model and `shared/schemas/watch-face.schema.json` are declarative; they do not define a deterministic pixel rasterization algorithm.
- The WFS1 exporter serializes the design model; it does not export a full-screen framebuffer as the only representation.

### Firmware
- `main/wfs/` contains WFS1 envelope reader, bounded JSON syntax/manifest/layout validation, package verification, streaming source and ESP-IDF SHA-256 adapter.
- `main/storage/` contains LittleFS volume, metadata codec/store/NVS session and face-package staging primitives.
- The inspected `main/CMakeLists.txt` registers WFS and storage code, but no scene renderer or GC9A01 watch-face rendering pipeline.
- No shared font reader or Web/native golden-framebuffer comparison suite was found in the inspected source inventory.

**Conclusion:** WFS1 validation is not rendering. Rendering validated layouts and reproducing Web preview pixels are NOT IMPLEMENTED in this snapshot.

## 3. Rendering architecture direction

### 3.1 Declarative scene + normative rendering contract

Keep watch-face descriptions declarative. WFS1 remains a package/container candidate: 64-byte binary header + JSON manifest + JSON layout + binary assets. JSON is not inherently the cause of visual mismatch; different rasterization semantics are.

Define a versioned Rendering Specification covering coordinate units, transforms, z-order, clipping, geometry, text metrics, image sampling, color, alpha blending, rounding and deterministic time/state inputs. The Web Device Preview must render the same device-supported subset accepted by firmware.

### 3.2 Preferred prototype: project-owned C/C++ raster core

Evaluate a small bounded C/C++ core with:
- WebAssembly build for browser Device Preview;
- native C++ build for firmware and host tests;
- narrow deterministic API consuming normalized scene records;
- bounded RGB565 tile/scanline output;
- no DOM, browser APIs, dynamic code execution, filesystem, BLE or hardware access inside the core.

This is a candidate, not a frozen dependency. Measure WASM bundle size, browser integration, build complexity and ESP32-C3 Flash/RAM/stack/CPU/tile performance before adoption.

Fallback: two platform renderers conforming to the same versioned specification and same golden-image suite. Do not fall back to loosely similar independent implementations.

Do not embed a JavaScript engine solely to achieve pixel parity. That adds runtime, memory, scheduling and failure-containment costs without being required by the product goal.

### 3.3 Intended data path (not yet integrated end-to-end)

1. Web editor produces normalized declarative design.
2. WFS1 exporter serializes device-supported design and binary assets.
3. Firmware validates WFS1 and exposes bounded views.
4. Design Runtime converts validated layout into compact bounded scene records.
5. Shared/conformant raster core renders RGB565 tiles or scanlines.
6. Display adapter submits completed buffers to GC9A01.
7. Dynamic values arrive as bounded state snapshots; design JSON is not reparsed each tick.

The renderer must not own GPIO, BLE, NVS, LittleFS or driver lifecycle. The display adapter owns SPI/DMA.

## 4. Rendering specification checklist

R1 must make these semantics normative before the first production subset is implemented:

| Domain | Required definition |
|---|---|
| Coordinates | Logical 240×240 units, origin, pixel center, rounding, clipping and circular mask |
| Transforms | Anchor, transform order, rotation center, opacity and group behavior |
| Scene order | Stable z-order and deterministic tie-breaking |
| Geometry | Line/circle/arc rasterization, stroke alignment, caps, joins and fill rules |
| Text | Font asset format, glyph coverage, metrics, kerning, baseline, line height, alignment and missing glyph |
| Color | Canonical input color space, RGB565 conversion, rounding and byte order |
| Compositing | Integer alpha equation, rounding and background reconstruction |
| Images | Encoding, crop/fit, scaling filter, orientation and bounded decode memory |
| Effects | Exact wave/gradient/shadow/antialias semantics or explicit editor-only/rejection |
| Dynamic state | Fixed test inputs for time/date/weather/battery; update cadence separated from rasterization |
| Limits | Object/asset counts, dimensions, nesting, temporary RAM, stack and execution time |

Every previewed feature must be classified as (1) device-supported and parity-tested, (2) editor-only/not uploadable, or (3) unsupported and rejected with a clear reason.

## 5. Implementation gates

| Gate | Work | Exit condition | Current status |
|---|---|---|---|
| R0 | Source audit of Web preview, schema/exporter, firmware renderer/display inventory | Source map and NOT IMPLEMENTED list | SOURCE-INSPECTED |
| R1 | Versioned Rendering Specification + feature matrix + deterministic golden scenes | No ambiguous semantics for initial subset | NOT STARTED |
| R2 | Shared-core feasibility: fill, clip, line, rectangle, circle, rotation, alpha and tiny bitmap font; WASM + native builds | Measured integration/resource trade-off; choose shared core or conformant fallback | NOT STARTED |
| R3 | Raster primitives, shared font/image assets, exact RGB565 and compositing | Host golden-image suite passes | NOT STARTED |
| R4 | Migrate Web Device Preview to shared/conformant renderer; keep editor overlays outside framebuffer | Preview equals golden output | NOT STARTED |
| R5 | Firmware Design Runtime, bounded tile/scanline renderer and GC9A01 adapter | Host parity + ESP-IDF build; display path integrated | NOT STARTED |
| R6 | Dynamic state, hardware visual checks, performance and stability | Actual board parity/performance/stability gates pass | NOT STARTED |

## 6. Golden-image verification

For each deterministic scene:
- render the same normalized scene on Web and host/native targets;
- compare exact RGB565 bytes and SHA-256 hashes;
- on mismatch report differing pixel count, maximum channel error, mean absolute error and a difference image;
- require exact match for deterministic shared-core output;
- allow tolerances only for documented features with an explicit technical reason.

The suite must cover circular-edge clipping, negative/subpixel positions, rotation, overlap/z-order, opacity, stroke/fill, arcs, font metrics/glyph coverage, image crop/scale, wave state and background restoration.

A browser screenshot alone is not a deterministic golden reference. Golden output must be produced from fixed scene and state inputs.

## 7. Fonts and asset pipeline

Shared bitmap fonts are a likely requirement for text parity, but no converter or binary format has been selected.

### Candidate: lv_font_conv
The `lv_font_conv` project may convert TTF/OTF/WOFF fonts into compact bitmap data. Candidate capabilities include glyph subset selection, 1–4 bpp glyphs, kerning, compression, merging fonts and binary/C output. Upstream project: https://github.com/lvgl/lv_font_conv

Constraints:
- It is a conversion tool, not a renderer; both Web and firmware still need compatible readers and text-layout behavior.
- Binary format, glyph coverage, kerning semantics, Unicode behavior, compression and license notices must be audited at a pinned version before adoption.
- LVGL runtime is not required merely to evaluate binary assets.
- Prefer build-time conversion unless client-side conversion has a measured advantage.
- Vietnamese requires explicit glyph coverage and a documented Unicode normalization policy.
- Do not ship an entire font family if a bounded glyph subset meets the watch-face requirements.

Small proof after Phase 0 and WFS asset contract stabilize:
1. Convert digits and colon at one fixed size/BPP.
2. Read and render the exact asset in Web and host/native.
3. Compare glyph bitmap hashes, advances, baseline and text bounds.
4. Measure binary size, decode/render time and peak temporary RAM.
5. Expand glyph coverage only after the basic contract is stable.

Success requires both targets to consume the same versioned asset, identical glyph bitmaps/metrics, documented text-placement tolerances and ESP32-C3 resource fit.

## 8. Resource constraints

- No PSRAM assumption; use bounded tile/scanline rendering.
- Do not allocate a full 240×240 framebuffer by default without measurements.
- Do not parse the complete JSON design on every frame.
- Keep display/DMA ownership separate from rasterization.
- Unsupported visual effects must be editor-only or rejected, never silently approximated.
- Reliability, low resource use, battery life and maintainability outrank unsupported effects.

## 9. Acceptance criteria

Rendering is ready for product integration only when:
1. Rendering Specification is versioned and linked to WFS contract.
2. Every Web preview feature has an explicit device-support classification.
3. Deterministic scenes produce identical RGB565 output across Web/native for exact-match subset.
4. Text uses shared font data and metrics, not platform-default substitution.
5. Unsupported effects are rejected or editor-only.
6. Firmware renders bounded scene data into measured tile/scanline buffers.
7. GC9A01 output is checked on hardware; stale pixels, ghosting and tearing are not introduced.
8. Host tests, ESP-IDF build and hardware tests are reported separately.

## 10. Decision history

- 2026-11-28: Explored running one JavaScript watch-face source on browser and ESP32.
- 2026-11-29: After clarification that visual parity means framebuffer-level matching, embedded JavaScript was deferred as the primary direction. A bounded C/C++ raster-core feasibility study became the preferred candidate; this is not yet an implementation commitment.
- Shared bitmap fonts remain a candidate research topic, not an approved dependency.

Related: [Phase 0 status](../phase0/PHASE0_STATUS.md) · [WFS v1 audit](../phase0/WFS_V1_AUDIT.md) · [Display benchmark](../phase0/DISPLAY_BENCHMARK.md) · [Storage design](../phase0/STORAGE_DESIGN.md)
