# FONT-001 — Shared bitmap font assets for Web and ESP32

> This idea is retained as decision history. Its font/asset requirements and evaluation steps are consolidated in [Rendering Engineering Reference](../../docs/handbook/RENDERING.md#r1-prototype-semantics--selected-baseline). Status remains IDEA; no converter or runtime dependency is approved.

- **Status:** IDEA
- **Importance:** HIGH
- **Current priority:** LOW
- **Candidate tool:** [lv_font_conv](https://github.com/lvgl/lv_font_conv)
- **License:** MIT (verify the license and notices again before vendoring or redistributing generated assets)

## What

Evaluate `lv_font_conv` as a font conversion step for Watch Face Studio. It converts TTF/OTF/WOFF fonts into compact bitmap-font data intended for embedded systems.

Useful capabilities documented by the upstream project:
- Select only required glyphs or Unicode ranges.
- Generate 1–4 bits-per-pixel antialiased glyphs.
- Preserve kerning information.
- Compress font data.
- Merge glyphs from multiple font files.
- Export a universal binary (`bin`), LVGL C source (`lvgl`) or debug dump (`dump`).

Upstream repository: https://github.com/lvgl/lv_font_conv  
Upstream documentation: https://github.com/lvgl/lv_font_conv#readme  
Binary format specification: https://github.com/lvgl/lv_font_conv/blob/master/doc/font_spec.md

## Why it may help

The Web preview and ESP32 firmware currently risk rendering the same named font differently because each platform may use a different font rasterizer and layout implementation.

A shared converted font asset could give both sides the same glyph bitmap and metrics (such as advance width and offsets). This could substantially reduce visual differences in glyph shape and text width.

This is a candidate solution, not proof of pixel-identical output. Both renderers must still agree on baseline handling, glyph positioning, kerning, line layout, scaling and clipping.

## Imagined operation

1. The user selects a font and required character set in Watch Face Studio.
2. A build/conversion step runs `lv_font_conv` with fixed, recorded options.
3. The converter produces one versioned font asset and metadata.
4. The Web preview and ESP32 firmware read the same asset through separate lightweight readers.
5. A small comparison test checks glyph shape, advance widths, baseline and final text bounds on both targets.

For a watch face that only displays time, a subset might contain digits, colon and the few extra symbols required. General UI text and Vietnamese need a separately defined character set, including all required precomposed Vietnamese characters or a clearly specified Unicode normalization strategy.

## Important constraints and unknowns

- `lv_font_conv` is a conversion tool, not a renderer. Firmware still needs a reader and a bitmap drawing path.
- The `bin` output does not require LVGL as a runtime framework, but the project must implement a compatible parser for its documented binary format. Do not assume the format is trivial or stable without auditing its specification.
- The `lvgl` output targets LVGL; adopting it would introduce a different integration decision and is not required just to evaluate `bin`.
- Upstream documents a browser bundle/converter entry point, but browser integration, bundle size, runtime cost and offline behavior must be measured before choosing client-side conversion. A build-time conversion step may be simpler.
- Confirm exact glyph coverage, Unicode behavior, kerning behavior, compression trade-offs, licensing and tool version before production use.
- Do not ship an entire font family when a small glyph subset is sufficient.
- Do not confuse matching glyph bitmaps with matching the complete text layout.

## Small proof of concept

After Phase 0 is accepted and the WFS v1 asset contract is reviewed:

1. Convert a tiny font subset (digits and colon) at one fixed size and BPP.
2. Write a minimal host-side reader and render it to the Web preview.
3. Write a minimal firmware-side reader using the same binary asset.
4. Compare glyph bitmap hashes, advance widths, baseline and rendered text bounds.
5. Measure binary size, decode time, render time and peak temporary RAM.
6. Add Vietnamese coverage only after the basic reader and layout contract are sound.

## Start conditions

- Phase 0 foundation and display path are stable.
- WFS asset packaging and transfer limits are documented.
- The team has selected a font metric/layout contract shared by Web and firmware.

## Success criteria

- Both targets consume the exact same versioned font asset.
- Glyph bitmaps and metrics match exactly.
- Text placement and bounds match within explicitly defined tolerances.
- Memory, flash, conversion time and rendering performance fit the ESP32-C3 budget.
- Missing glyphs and unsupported Unicode sequences fail predictably.

## Guardrails

- This idea does not add LVGL to the firmware.
- Do not add `lv_font_conv` to the active firmware dependencies during Phase 0.
- Do not change the current WFS binary format or renderer to accommodate this idea before a separate feasibility review.
- Prefer a small isolated prototype; adopt only if measurements show a meaningful benefit over simpler alternatives.
