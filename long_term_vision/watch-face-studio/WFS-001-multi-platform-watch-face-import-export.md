# WFS-001 — Multi-platform watch-face import and export

- **Status:** IDEA
- **Importance:** HIGH
- **Current priority:** LOW
- **Owner:** Project
- **Created:** 2026-11-30
- **Last reviewed:** 2026-11-30
- **Suggested timing:** Only after the current ESP32-C3 Watch Face Studio and device pipeline are complete, stable and accepted; implement on a separate feature branch.

## 1. Summary

Explore extending our Watch Face Studio (WFS) so that, in a future phase, users can reuse watch-face designs across more than one ecosystem. The initial research targets are Google's Wear OS Watch Face Format (WFF) and designs authored with Samsung Watch Face Studio.

A possible future workflow is to import a supported external watch-face package, interpret the design and assets, map compatible features into our internal design model, then export a native WFS package for the ESP32-C3. A separate exporter might eventually generate WFF for compatible Wear OS devices.

This is a future product direction only. It is not an approved architecture, implementation task, dependency choice or commitment to full compatibility.

## 2. Problem and motivation

Our current product is intentionally focused on one source of watch-face data: designs created in our own offline-first Web Studio. Users may later want to reuse designs they already created with other watch-face tools rather than recreate them manually.

Potential benefits include:
- Less duplicated design work for users who own more than one smartwatch ecosystem.
- A broader design workflow in which our editor can act as a central authoring environment.
- A path to support additional output targets without replacing the ESP32-C3 product.

If this idea is not implemented, the current product remains a focused editor and runtime for our own WFS format. That is an acceptable outcome; cross-platform compatibility is not required for the current project to succeed.

## 3. Desired outcome

A future user could:
1. Import an external design package from a supported source and version.
2. Receive a compatibility report before conversion.
3. Preview the imported design in our editor.
4. Convert supported elements into our internal design model.
5. Export a native WFS package for the ESP32-C3.
6. Optionally export a WFF package for a compatible Wear OS target, if a separately validated exporter is developed.

The conversion report must distinguish:
- **Exact:** the source feature can be represented without visual or behavioral loss within the defined comparison criteria.
- **Approximate:** the conversion changes appearance or behavior and must be disclosed.
- **Unsupported:** the source feature cannot be represented; conversion must not silently discard it.

## 4. Scope

### Included

- Research the public WFF specification and documented Samsung Watch Face Studio export workflows.
- Determine which external package types can legally and technically be inspected or imported.
- Define a device-independent intermediate design model only if real conversion use cases justify it.
- Build isolated import adapters and compatibility analyzers.
- Convert supported static assets, geometry, text and dynamic elements into our native WFS model.
- Consider a separate WFF exporter as a later, independently scoped capability.
- Preserve the existing Web Studio as the canonical editor for the current ESP32-C3 product.

### Explicitly not included

- No changes to the current firmware branch or current product pipeline for this idea.
- No WFF parser, Samsung package parser, external importer or multi-platform exporter in the current implementation.
- No requirement for ESP32-C3 to execute WFF, Android code, Wear OS APIs or Samsung-specific runtime behavior.
- No promise that every Samsung or Google watch face can be imported or reproduced.
- No direct transfer of an external package to ESP32-C3 without conversion and validation.
- No reverse engineering that violates applicable licenses, terms, access controls or intellectual-property rights.
- No cloud account or online service requirement; offline operation remains the product baseline unless separately reviewed.

## 5. Project requirements

- The existing single-source workflow remains unchanged until this idea is explicitly promoted.
- The Web Studio's own design model and WFS package remain authoritative for the ESP32-C3 target.
- External import must be optional and isolated from the native authoring/export path.
- Users must see a compatibility report before accepting a lossy conversion.
- The converted design must pass the same native WFS schema, package verification and device-feature checks as a design created in our editor.
- The importer must preserve the original source package and must not overwrite it.
- The UI must identify source ecosystem, source format/version and conversion limitations.
- Any later multi-target editor must keep target-specific constraints visible rather than pretending every feature works on every device.

## 6. Technical requirements

- **Intermediate representation:** TBD. Evaluate whether the current design model can be extended safely or whether a versioned neutral representation is justified.
- **WFF:** use the public, versioned Wear OS Watch Face Format specification as the source of truth. WFF is a declarative format interpreted by Wear OS; it is not a universal smartwatch package.
- **Samsung:** Watch Face Studio is an authoring tool for Wear OS watch faces. Research its documented project/export artifacts and supported interchange paths; do not assume its editable project format is a stable public interchange format.
- **Conversion location:** prefer desktop/browser-side preprocessing or a separate host-side tool. Do not put complex external-format parsing on the ESP32-C3.
- **ESP32-C3:** continue receiving only the project's bounded, validated native WFS package. The device should not need to know which editor or ecosystem the source design came from.
- **Rendering:** converted content must map to the capabilities of the native renderer. Unsupported features must be rejected or explicitly represented as limitations.
- **Assets:** define deterministic rules for image decode, crop, scale, color conversion, font metrics and asset bounds before claiming parity.
- **Resources:** quantify conversion CPU/RAM/storage separately from target firmware RAM/Flash/CPU. Do not move heavy conversion work onto the MCU without measured justification.
- **Versioning:** pin supported source format versions and maintain fixtures for each importer.
- **Offline:** import, analysis, preview and native WFS export should work offline where the source format and available assets permit it.

Unknown resource limits and supported format versions remain **TBD** until measured.

## 7. Candidate technologies and libraries

| Candidate | Version checked | Purpose | Evidence / compatibility | Decision |
|---|---|---|---|---|
| Google Wear OS Watch Face Format | TBD at research time | External input format and possible Wear OS output | Public versioned specification exists; feature mapping and package import path need study | UNASSESSED |
| Samsung Watch Face Studio | TBD at research time | External authoring workflow | Public product documentation exists; editable project interchange guarantees are unknown | UNASSESSED |
| Existing WFS design model and WFS1 package | Current project version | Native internal representation and ESP32-C3 output | Already part of the current project; must remain the only device input in the current phase | KEEP CURRENT |

No new library or runtime is approved by this idea.

## 8. Dependencies and prerequisites

- Current Web Studio template/editor workflow is complete enough for normal use.
- Native WFS schema, exporter, verifier and device compatibility contract are stable and versioned.
- Rendering feature matrix and Web-to-device parity gates are implemented and validated.
- ESP32-C3 storage, transfer, apply/rollback and runtime path are integrated and tested.
- The project has a documented feature/asset model with deterministic conversion rules.
- Legal and license review confirms which external package contents and workflows may be imported or transformed.
- A separate feature branch is created from a stable baseline before implementation experiments begin.

## 9. Importance, priority and timing

- **Long-term importance:** HIGH
- **Current priority:** LOW
- **Suggested timing:** After completion and acceptance of the current ESP32-C3 product pipeline; begin with research on a separate branch.
- **Reason for timing:** The current product's architecture, renderer, package contract and device lifecycle are not yet complete. Adding external ecosystems now would expand scope, introduce unvalidated abstractions and delay the original goal.

## 10. Risks and unknowns

| Risk / unknown | Impact | How to investigate or reduce it |
|---|---|---|
| Samsung editable project format may not be a public/stable interchange format | Import may be impossible or brittle | Review official documentation and export behavior; use only documented, permitted artifacts |
| WFF capabilities may not map to the ESP32-C3 renderer | Visual/behavioral loss | Build a versioned feature mapping matrix and conversion fixtures |
| External packages may contain unsupported dynamic data or platform APIs | Incorrect behavior after conversion | Classify exact/approximate/unsupported features; reject unsupported runtime dependencies |
| Font metrics and image rendering may differ | Pixel mismatch | Normalize assets and compare deterministic golden framebuffers |
| Format versions evolve | Import regressions | Pin supported versions and maintain regression fixtures |
| Scope expands into a general-purpose smartwatch IDE | Delays and complexity | Keep importer/exporter isolated and require a separate promotion decision |
| Legal or licensing restrictions | Cannot distribute or transform some assets | Review format terms, asset licenses and applicable platform policies before implementation |

## 11. Alternatives

- Keep WFS as a single-source editor permanently; users recreate designs manually.
- Support image-only import (where legally and technically permitted) without parsing external watch-face packages.
- Provide manual recreation helpers or asset extraction only where officially supported.
- Develop a WFF exporter without importing Samsung project files.
- Do not implement the idea if the conversion cost or compatibility loss outweighs user value.

## 12. Proof of feasibility

The first experiment, after prerequisites are met, should be a host-side prototype on a separate branch:

1. Select one simple, legally usable WFF fixture with static background, basic shapes and text.
2. Parse only the documented subset and produce a compatibility report.
3. Convert that subset into the current native WFS design model.
4. Export a native WFS package and run the existing schema/package verification.
5. Compare the source/reference rendering and native Web/ESP32 golden output for the supported subset.
6. Record unsupported features and conversion losses explicitly.

A Samsung-specific experiment should be separate and begin only after an official, documented importable artifact is identified.

Evidence levels must remain separate:
- **HOST-VERIFIED:** parser/converter fixtures and package validation pass on host.
- **CI-VERIFIED:** isolated importer/exporter builds and regression tests pass in CI.
- **HARDWARE-VERIFIED:** converted native WFS package is transferred and rendered on the ESP32-C3 board.

## 13. Acceptance criteria

- [ ] Supported external source formats and exact versions are documented.
- [ ] Legal and licensing constraints are reviewed.
- [ ] Importer reports exact, approximate and unsupported features.
- [ ] A supported fixture converts to a valid native WFS package.
- [ ] Existing native WFS designs continue to work unchanged.
- [ ] Conversion does not bypass native package verification or device compatibility checks.
- [ ] Golden tests quantify rendering differences for the supported subset.
- [ ] ESP32-C3 receives only the native WFS package, not external WFF/Samsung package data.
- [ ] Resource and performance costs are measured for the host-side conversion workflow.
- [ ] The feature is implemented and validated on a separate branch before any proposal to merge it.

## 14. Rollout and compatibility

- Do not alter the current firmware/phase0-foundation implementation scope for this idea.
- Once the current product is accepted, create a separate branch from the stable baseline for research and prototypes.
- Keep import adapters separate from the native WFS editor/exporter.
- Use feature flags or explicit import actions; native authoring must remain available if an importer fails.
- Never modify the source package during import.
- Merge only after compatibility, legal, regression and resource reviews are complete.

## 15. Related material

- Current project handbook: [Project Technical Handbook](../../docs/README.md)
- Current rendering contract: [Rendering Engineering Reference](../../docs/handbook/RENDERING.md)
- Long-term vision index: [Long-Term Vision](../README.md)
- Official Google format overview: https://developer.android.com/training/wearables/wff
- Official Samsung Watch Face Studio overview: https://developer.samsung.com/watch-face-studio/overview.html

## 16. Decision log

| Date | Status / decision | Evidence and rationale |
|---|---|---|
| 2026-11-30 | IDEA captured; explicitly deferred | User chose to return to the original single-source workflow: designs created in our Web Studio are the only source for current ESP32-C3 packages. Multi-platform import/export is retained for possible future work on a separate branch after the current product is complete. |

## 17. Change history

- 2026-11-30: Initial capture. Scope intentionally excludes current-branch implementation and direct external-format execution on ESP32-C3.
