

---

# Rendering parity audit and plan update — 2026-11-29

**New normative requirement:** A device-supported watch face must render on ESP32-C3 according to the same visual rules as the Watch Face Studio device preview. The goal is identical deterministic 240×240 RGB565 framebuffer output for the exact-match subset, not merely similar object layout or approximate appearance. Physical panel appearance may still vary; unexplained digital framebuffer differences are not acceptable.

## Repository audit result

The current branch was source-inspected on 2026-11-29. The rendering path has **not** been implemented end-to-end:

- Web preview in `web/app.js` is mixed: `renderCanvas()` builds DOM/CSS objects; analog clock and shape previews use SVG; wave preview uses Canvas 2D; text depends on browser font facilities. This is a browser preview, not a shared deterministic pixel renderer.
- Web design data and WFS1 exporter exist. WFS1 carries a binary header, JSON manifest/layout and binary image assets. The package format alone does not guarantee identical rendering semantics.
- Firmware contains WFS1 package reading, bounded JSON/manifest/layout validation, streaming verification, LittleFS/storage and staging components. Those components validate and store designs; they do not rasterize them.
- No design-to-render runtime adapter, firmware scene renderer/rasterizer, GC9A01 watch-face drawing integration, shared font reader, or Web/native golden-framebuffer comparison suite was found in the current `main/` and `tests/` inventories.
- `main/CMakeLists.txt` currently registers storage and WFS validation/verification sources, not a renderer/display pipeline.
- Existing `RENDER-001` and `FONT-001` are long-term exploratory ideas, not implemented functionality.

**Conclusion:** Existing progress is not wasted. WFS1 framing, validation, storage, metadata and staging remain useful foundations. However, the project has not yet reached the rendering/parity work. The production renderer must not be implemented from the earlier assumption that approximate object recreation is sufficient.

## Updated technical direction

See `docs/RENDERING_PARITY_PLAN.md` for the normative requirement, audit, architecture, staged plan and acceptance criteria.

Preferred prototype: a small project-owned C/C++ rasterization core compiled to WebAssembly for the browser preview and native C++ for firmware/host tests. It must use a bounded API and must not depend on DOM, browser APIs or privileged device services. This is a candidate to validate, not a frozen decision: measure WASM size/integration and ESP32-C3 RAM, Flash, stack and CPU. If unsuitable, use separate renderers that conform to the same versioned Rendering Specification and pass the same golden-image tests.

Do not add an embedded JavaScript engine merely to achieve visual parity. Keep watch-face descriptions declarative. WFS1 remains the transport candidate; revise its schema/exporter only when the rendering feature matrix proves that required visual properties are missing or ambiguous.

## Revised execution order

1. Complete R0 source audit (recorded in `docs/RENDERING_PARITY_PLAN.md`).
2. R1: define the versioned Rendering Specification and feature support matrix across editor, schema, WFS1 exporter, firmware validator and renderer.
3. R2: build a small shared-core feasibility prototype and compare deterministic RGB565 output; make an evidence-based adopt/fallback decision.
4. R3: implement primitives, shared bitmap font assets, image sampling and exact alpha/color rules for the approved subset.
5. R4: route Web device preview through the shared core (or a conformant renderer); keep selection handles/editor overlays outside the device framebuffer.
6. R5: implement firmware Design Runtime and tile/scanline rasterizer, then connect the GC9A01 display adapter.
7. R6: integrate active-face loading, dynamic data and device behavior; benchmark and perform hardware visual tests.

Do not treat BLE upload, package validation, storage publication or an ESP-IDF compile as proof of rendering parity. Unsupported preview features must be editor-only or rejected for device upload with a clear reason.

## Evidence boundary

R0 is SOURCE-INSPECTED. R1–R6 are NOT STARTED. No firmware watch-face rendering, Web-vs-firmware framebuffer parity, GC9A01 visual output or hardware performance is claimed. Hardware checks remain BLOCKED until the board is available.
