# RENDER-001 — Shared JavaScript Watch-Face Source for Web and ESP32

> Historical exploration. The current rendering parity requirements and accepted research direction are maintained in [Project Technical Handbook](../../docs/README.md#rendering-parity-web-and-esp32) and [Rendering Engineering Reference](../../docs/handbook/RENDERING.md). This idea remains DEFERRED; do not treat it as an implementation proposal.

- **Status:** DEFERRED — replaced as primary parity direction by a bounded shared C/C++ raster-core feasibility study
- **Importance:** HIGH
- **Current priority:** LOW (do not implement an embedded JS engine for visual parity)
- **Owner:** Project
- **Created:** 2026-11-28
- **Last reviewed:** 2026-11-28
- **Suggested timing:** Research after the Phase 0 firmware foundation and current WFS v1 contract are stable. Do not block Phase 0.

## 1. Summary

> Decision update 2026-11-29: this idea is not the preferred solution for the clarified requirement that the Web preview and ESP32 framebuffer match. Keep it as historical exploration only. The active direction is documented in `docs/handbook/RENDERING.md`: declarative scene data plus a bounded C/C++ raster core evaluated for WebAssembly and native firmware builds. An embedded JavaScript runtime is not required for pixel parity and would add resource/runtime complexity.

Explore whether one JavaScript watch-face source file can run on both the Watch Face Studio web application and the ESP32-C3 firmware.

The web application would execute the source using the browser's JavaScript runtime. The ESP32 would execute it using a small embedded JavaScript engine. Both environments would expose a compatible, project-defined drawing API, while platform-specific adapters perform the actual rendering.

The goal is to avoid maintaining a separate JavaScript implementation for preview and a separate C++ implementation for every individual watch face.

This is an exploratory direction, not an approved firmware architecture.

## 2. Problem and motivation

Today, the web frontend and embedded firmware have different execution environments and display responsibilities. If each watch face needs separate web and firmware implementations, features can drift and every new face can require duplicated work.

A shared source could reduce duplication and improve consistency between preview and device output.

## 3. Desired outcome

A designer creates or edits a watch face once. The same watch-face source can be previewed in WFS and transferred to the watch, where it produces the corresponding display without a bespoke C++ implementation for that face.

The firmware still owns device lifecycle, time, sensors, connectivity, storage, power management and the physical display.

## 4. Scope

### Included

- Investigate an embedded JavaScript runtime suitable for ESP32-C3.
- Define a small, deterministic watch-face API supported by both environments.
- Separate the shared watch-face logic from platform-specific rendering adapters.
- Evaluate calling native C++ drawing functions from JavaScript.
- Evaluate safe execution limits, memory quotas and failure recovery.
- Compare output using the same test faces and golden-image references.

### Explicitly not included

- Do not replace the current WFS v1 binary transfer protocol without a separate compatibility proposal.
- Do not allow arbitrary JavaScript to control GPIO, BLE, storage, Wi-Fi or unrestricted firmware APIs.
- Do not move the firmware's device lifecycle or hardware drivers into JavaScript.
- Do not require a full browser DOM or full Canvas API implementation on the ESP32.
- Do not assume that pixel-identical physical panel appearance is achievable merely because the same source file runs on both devices.
- Do not change the Phase 0 architecture or add an embedded JS engine before feasibility is demonstrated.

## 5. Project requirements

- One source file or one clearly versioned source package should describe each watch face.
- The supported API must behave consistently on web and firmware.
- Existing WFS editing and preview workflows should remain usable.
- The watch should not need a network connection to execute a transferred face.
- A failed, invalid or resource-exhausting script must not corrupt the active face or destabilize the firmware.
- Watch-face code must be sandboxed from privileged device operations.
- Static assets, fonts and image resources need an explicit packaging and versioning strategy.
- The firmware must be able to stop a face that exceeds execution or resource limits and return to a safe fallback face.

## 6. Technical requirements

### Runtime

- Browser: use the existing browser JavaScript runtime.
- ESP32: evaluate a small embeddable JavaScript engine with an ESP32-C3-compatible build and a sufficiently small memory footprint.
- Define the supported ECMAScript subset explicitly; do not assume every browser feature is available on the embedded runtime.
- Investigate deterministic execution, bounded allocations, execution timeouts/instruction budgets and garbage-collection pauses.

### Rendering API

Expose a small project-owned API, for example:

- clear/background operations.
- lines, rectangles, circles and arcs.
- text with explicit font, size, alignment and color.
- image drawing with explicit scaling/cropping behavior.
- opacity/blending where resource costs are acceptable.
- transforms only where they can be implemented consistently.
- access to a bounded watch-state snapshot (time, date, battery and other approved data).

The names and signatures above are illustrative. They are not a frozen API.

### Firmware rendering

- JavaScript should describe drawing operations and watch-face behavior.
- C++ should perform expensive rasterization, text/image processing and RGB565 output.
- The renderer should continue to use the project's tile/scanline memory strategy unless measurements justify another design.
- Display-driver DMA buffer ownership and completion rules remain under C++ control.
- No JavaScript callback should directly manipulate DMA buffers or hardware registers.

### Memory and performance

Measure runtime baseline memory, peak heap use, largest free block, stack use, execution time per frame and garbage-collection behavior.

The design must reserve adequate memory for BLE transfer, storage, display buffers and normal firmware operation. No memory budget is assumed at this idea stage.

## 7. Candidate technologies and libraries

| Candidate | Purpose | Current assessment |
|---|---|---|
| Elk | Small embeddable JavaScript engine | Research candidate only; verify supported language subset, ESP32-C3 port/build, memory and runtime behavior. |
| MicroQuickJS | Lightweight embedded JavaScript engine | Research candidate only; verify project maintenance, ESP32-C3 integration, language support and measured resource use. |
| Project-owned C++ drawing API | Common native rendering interface called by platform adapters | Likely necessary regardless of JS engine; API design is not yet approved. |
| Browser Canvas / existing WFS renderer | Web-side adapter and preview | Existing browser facilities cannot be assumed to exist on the ESP32. |

No candidate is selected. Verify official repositories, current releases, licenses, maintenance, security posture, target compatibility and reproducible build evidence before adopting any dependency.

## 8. Dependencies and prerequisites

- Phase 0 firmware foundation accepted, including a measured memory baseline.
- A stable display driver and safe buffer ownership model.
- WFS v1 schema/exporter and asset packaging contract audited.
- A firmware renderer prototype capable of drawing the required primitive set.
- A defined watch-face lifecycle and safe fallback behavior.
- A representative set of watch-face test cases from the current WFS frontend.

## 9. Importance, priority and timing

- **Long-term importance:** HIGH — could substantially reduce duplicated watch-face implementation and preview/device divergence.
- **Current priority:** LOW — runtime, memory, compatibility and security costs are not yet known.
- **Suggested timing:** Begin a bounded research task after Phase 0 acceptance and after the WFS v1 contract and renderer direction are sufficiently stable.
- **Reason for timing:** Introducing a JavaScript engine now would add a major dependency before the firmware memory budget, rendering baseline and actual watch-face requirements are understood.

## 10. Risks and unknowns

| Risk / unknown | Impact | How to investigate or reduce it |
|---|---|---|
| Runtime memory overhead | Could reduce memory available to display, BLE and storage | Build an isolated ESP32-C3 prototype; measure heap, largest block and stack. |
| Slow script execution | Low frame rate or high battery use | Benchmark representative faces and cap execution time/instructions. |
| Browser/embedded language differences | A face may work on web but fail on the watch | Define and validate a restricted API and language subset. |
| Inconsistent text/image rasterization | Preview may differ from device | Use shared algorithms/assets where practical; compare golden images. |
| Untrusted or faulty scripts | Firmware instability or unsafe access | Sandbox the API, impose quotas and preserve a firmware-controlled fallback. |
| Garbage-collection pauses | Visible stutter or missed updates | Measure pause times; investigate bounded allocation and lifecycle rules. |
| Large asset packages | Transfer and storage pressure | Define explicit asset limits, compression and validation. |
| Engine maintenance or licensing | Long-term dependency risk | Review upstream maintenance, license and security history before selection. |

## 11. Alternatives

1. **Keep separate web and C++ renderers:** simpler embedded runtime and predictable firmware, but requires maintaining two implementations.
2. **Shared declarative watch-face format:** transfer a structured description and let each platform render it. This is closer to the current WFS direction and avoids embedding a script runtime.
3. **Shared C++ rendering core compiled for web and ESP32:** potentially shares rasterization logic through WebAssembly on the web and native C++ on firmware, but increases build and integration complexity.
4. **Rasterized assets for static content plus native dynamic elements:** useful for complex static decoration, but less flexible for fully dynamic faces.

Compare these alternatives using actual WFS requirements rather than assuming JavaScript is automatically the best solution.

## 12. Proof of feasibility

Smallest useful experiment, after prerequisites are met:

1. Select one simple face with a background, a few geometric primitives, text and a moving seconds indicator.
2. Implement the same restricted drawing API in a browser adapter and a minimal embedded adapter.
3. Run the same JavaScript source in the browser and on an ESP32-C3 test build.
4. Measure runtime memory, largest free block, stack, execution time and frame timing on the ESP32-C3.
5. Compare web and firmware RGB565 output against a defined golden-image test. Record expected differences caused by fonts, antialiasing, color conversion and panel characteristics.
6. Test malformed scripts, excessive execution, allocation failure and fallback recovery.

Host and CI results are preliminary evidence; only measurements on the target board can establish actual ESP32-C3 resource use and runtime behavior.

## 13. Acceptance criteria

- [ ] A documented subset of JavaScript and the drawing API runs in both environments.
- [ ] The same source file renders the representative face in web and firmware.
- [ ] Memory and execution costs are measured on the actual ESP32-C3.
- [ ] Script execution is bounded and cannot access privileged hardware interfaces.
- [ ] A script failure returns to a safe face without corrupting the active face.
- [ ] Web/firmware output differences are documented and covered by repeatable tests.
- [ ] The approach is compared against the declarative WFS format and shared C++ core alternatives.
- [ ] A formal architecture decision is made before adding the engine to production firmware.

## 14. Rollout and compatibility

If approved, begin with an optional experimental face format or isolated prototype. Do not remove the existing WFS package path until the new approach has demonstrated compatibility, reliability, resource safety and a migration/rollback strategy.

## 15. Related material

- Firmware Architecture & Technical Specification v2.3.
- `docs/phase0/PHASE0_STATUS.md`
- `docs/phase0/WFS_V1_AUDIT.md`
- `docs/phase0/DISPLAY_BENCHMARK.md`
- Existing WFS frontend schema, renderer and exporter.

## 16. Decision log

| Date | Status / decision | Evidence and rationale |
|---|---|---|
| 2026-11-28 | IDEA captured | User and assistant discussed the possibility of one JavaScript watch-face source running in both WFS and ESP32 firmware. No engine, API or architecture was selected. |

## 17. Change history

- 2026-11-28: Initial idea recorded. Importance is high, but current priority remains low until Phase 0 and rendering prerequisites are satisfied.
