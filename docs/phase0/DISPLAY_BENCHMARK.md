# P0-C — GC9A01 display and buffer benchmark plan

Status: **PREPARED / HARDWARE BLOCKED**. This file defines the experiment; no timing result is claimed until it is run on the actual ESP32-C3 and GC9A01.

## 1. Goal

Choose a practical drawing buffer strategy for the 240×240 RGB565 GC9A01 display. The comparison must use the same pixels, SPI clock, driver configuration and test duration. Do not select a strategy based on intuition or a desktop-only benchmark.

The five required candidates are:

| ID | Buffer shape | RGB565 buffer size |
|---|---|---:|
| B1 | Full-width scanline: 240×1 | 480 bytes |
| B2 | Full-width block: 240×8 | 3,840 bytes |
| B3 | Full-width block: 240×16 | 7,680 bytes |
| B4 | Square tile: 32×32 | 2,048 bytes |
| B5 | Square tile: 64×64 | 8,192 bytes |

Optional extension: E1 = 240×32 (15,360 bytes). Run only after B1–B5 and only if memory headroom allows.

## 2. Keep the comparison fair

For every candidate:
- Use the same GC9A01 module, wiring, SPI frequency, color pattern and display area.
- Use the same driver and same color conversion path.
- Report SPI frequency in MHz and whether the driver uses DMA or synchronous SPI.
- Measure CPU render/fill time separately from time spent sending pixels over SPI.
- Run at least 1,000 iterations when practical. Record the actual sample count; fewer samples must be labelled PRELIMINARY.
- Report median, 95th percentile and maximum time in microseconds. Do not report only the fastest run.
- Record free 8-bit heap, largest free 8-bit block, minimum free heap and DMA-capable free heap before allocation, after allocation and after the run.
- Do not perform flash writes, BLE transfers or Wi-Fi activity during the baseline benchmark.
- Repeat a subset with BLE enabled later, after BLE exists, to quantify contention.

Use a deterministic pattern with visible horizontal and vertical boundaries. Confirm that every candidate produces identical RGB565 output and no missing/shifted rows or columns.

## 3. Measurements to record

For each candidate record:
- Allocation success/failure and exact allocated bytes.
- Render-only time (microseconds).
- SPI-transfer-only time (microseconds).
- Combined update time (microseconds).
- Median / P95 / maximum over the measured iterations.
- Free heap, largest free block, minimum free heap and DMA heap before/after.
- Visible artifacts: tearing, flicker, stale pixels, wrong orientation, color swap, gaps.
- Whether DMA was actually used and what event proves transfer completion.

Do not infer DMA use merely because a buffer is allocated with DMA-capable memory. Verify the selected display driver's implementation and runtime path.

## 4. DMA ownership rules

If asynchronous DMA is tested, a buffer follows this lifecycle:

`FREE → COMPOSING → IN_FLIGHT → FREE`

- Only the code that owns a FREE buffer may begin composing into it.
- Once submitted, the buffer is IN_FLIGHT and must not be changed or freed.
- Only confirmed driver transfer completion permits IN_FLIGHT → FREE.
- A timeout, missing callback or full event queue is not proof that DMA has stopped reading the buffer.
- Keep interrupt/callback work minimal; notify the application task using a synchronization primitive supported by the actual driver/ESP-IDF version.
- Document callback context, event-queue behavior, error handling and shutdown before enabling asynchronous rendering.
- Start with synchronous SPI if the async ownership/completion path cannot be proven.

## 5. Dirty-region correctness

A tile update must reconstruct the final scene for that region, not merely paint the changed object.

For every dirty region:
1. Determine all objects intersecting the region.
2. Rebuild the region from bottom to top in scene Z-order.
3. Include the previous and current bounds of moved objects.
4. Repaint the old bounds of removed or hidden objects.
5. Reconstruct the correct background beneath transparent or moving elements.
6. For custom backgrounds, choose and measure a deliberate strategy: decode the needed region, cache reusable rows, or use a bounded reusable decode buffer. Do not repeatedly decode an entire image per tile without measuring the cost.

Alpha compositing may be explicitly deferred in the first prototype, but must not be silently approximated.

## 6. Required test cases

| ID | Test | Expected result |
|---|---|---|
| D-T01 | Fill full screen with fixed color | All 240×240 pixels correct |
| D-T02 | Draw repeated horizontal/vertical grid | No missing or shifted lines |
| D-T03 | Compare B1–B5 output | Identical pixel result |
| D-T04 | Update a small moving hand/object | Old and new bounds both correct |
| D-T05 | Remove/hide an object | Previous pixels are restored from scene/background |
| D-T06 | Multiple overlapping objects | Correct bottom-to-top order |
| D-T07 | Custom image background under a moving object | Background pixels restored correctly |
| D-T08 | Repeated tile updates | No accumulating stale pixels or heap loss |
| D-T09 | Delay/drop DMA completion notification | Buffer is not reused before confirmed completion |
| D-T10 | Completion event queue full | Completion is reconciled without premature buffer release |
| D-T11 | Driver reports transfer error | Error is surfaced; buffer ownership remains safe |
| D-T12 | Repeated custom-image tile reconstruction | Time and heap cost are measured; no unbounded allocation |

D-T09 through D-T11 apply only if the chosen driver uses asynchronous DMA.

## 7. Driver/API inspection gate

Before selecting a display library or enabling DMA:
- Pin the exact library and version in the build manifest.
- Inspect its ESP32-C3 support, GC9A01 support, SPI transaction path and DMA completion API.
- Confirm whether callbacks run in ISR or task context.
- Confirm who owns the pixel buffer during a transaction and when it is safe to reuse.
- Confirm supported SPI host, maximum transfer size, alignment and DMA-capable memory requirements.
- Build a minimal screen-fill prototype before integrating the renderer.

Do not add a display dependency to the production firmware merely to make the build appear complete. Driver choice is accepted only after source/API review and a physical smoke test.

## 8. Acceptance gate

P0-C is accepted only when:
- B1–B5 have recorded measurements on the actual board/display.
- The chosen strategy fits the measured memory budget with documented headroom.
- Pixel output is correct for D-T01 through D-T08.
- DMA ownership tests D-T09 through D-T11 pass if async DMA is used.
- Repeated-update test D-T12 shows no accumulating heap loss.
- Driver version, SPI frequency, test source commit and raw results are recorded.

Until then, status remains **BLOCKED / INCOMPLETE**, not PASS.

## 9. Initial driver research (candidate only; not selected)

The first driver candidate to evaluate is Espressif's `esp_lcd` framework plus the `espressif/esp_lcd_gc9a01` component.

Evidence reviewed:
- ESP-IDF v5.3.4 ESP32-C3 LCD guide: https://docs.espressif.com/projects/esp-idf/en/v5.3.4/esp32c3/api-reference/peripherals/lcd/index.html
- Espressif GC9A01 component registry: https://components.espressif.com/components/espressif/esp_lcd_gc9a01
- Espressif component README/example: https://github.com/espressif/esp-bsp/tree/master/components/lcd/esp_lcd_gc9a01

What the sources establish:
- Espressif publishes a GC9A01 SPI panel component.
- Its documented setup uses the ESP-IDF SPI bus, panel-IO layer and GC9A01 panel driver, with 16-bit pixel configuration.
- The ESP-IDF LCD API documents asynchronous color transfer and says the caller must preserve the color buffer until the `on_color_trans_done()` callback indicates completion.

Additional source-level findings from the pinned ESP-IDF v5.3.2 implementation:

- The `GC9A01_PANEL_IO_SPI_CONFIG(...)` convenience macro in the component header hard-codes `pclk_hz = 80 MHz` and `trans_queue_depth = 10`. Do not use it unchanged for this project: the previous hardware configuration used 40 MHz, while this project now starts at 20 MHz and reserves 40 MHz for a later benchmark. Queue depth 10 adds unnecessary in-flight capacity before memory/ownership behavior is measured.
- Build the `esp_lcd_panel_io_spi_config_t` explicitly. Start with `pclk_hz = board::display::kSpiClockHz` (currently a provisional 20 MHz bring-up baseline) and `trans_queue_depth = 1`. This keeps the test configuration deliberate and reduces queued transfers.
- The GC9A01 component source has an IDF-version conditional. With ESP-IDF 5.3.2 it uses the `rgb_endian` member of `esp_lcd_panel_dev_config_t`; examples written for newer IDF releases may use `rgb_ele_order`. Match the field to the pinned IDF version.
- In ESP-IDF v5.3.2, the SPI panel-IO post-transaction callback is reached from the SPI driver's ISR completion path. Treat `on_color_trans_done` as ISR-context code: no logging, allocation, blocking, rendering or filesystem work there. Use only ISR-safe notification primitives.
- The callback type returns `bool`, but the inspected v5.3.2 `esp_lcd_panel_io_spi.c` implementation calls the user callback without using its return value. Do not assume returning `true` automatically yields to a woken task. If a task notification/semaphore is used, inspect and implement the ISR-yield behavior explicitly for this target.
- The SPI panel-IO implementation creates its transaction descriptor pool according to `trans_queue_depth`. Start with one queued color transaction; do not increase queue depth until a measured workload justifies it.
- The component's `GC9A01_PANEL_BUS_SPI_CONFIG(...)` macro uses designated aggregate fields and triggers missing-field-initializer warnings with the pinned ESP-IDF 5.3.2 headers (which include `flags`, `isr_cpu_id` and `intr_flags`). In the probe, initialize `spi_bus_config_t` with `{}` and assign the signal pins and `max_transfer_sz` explicitly; this also makes all optional fields predictably zero/defaulted.
- Initialize `esp_lcd_panel_dev_config_t` with `{}` and assign its fields individually. This avoids partial aggregate warnings as the ESP-IDF struct evolves and makes the selected IDF 5.3.2 `rgb_endian` field explicit.
- `esp_lcd_panel_io_tx_color()` queues asynchronous DMA/interrupt-driven color transfer. The source buffer remains owned by the transfer until the completion callback. A successful enqueue return is not a completion signal.

These findings are source/API inspection only; they do not establish runtime callback timing, stable 40 MHz operation, or correct display output on the user's module.

### Isolated compile/link probe implementation — 2026-11-28

The separate branch `experiment/gc9a01-panel-init` now contains an opt-in one-shot probe. It is not part of the main firmware branch.

- Exact component: `espressif/esp_lcd_gc9a01: 2.0.4`, with ESP-IDF 5.3.2 and Arduino-ESP32 3.1.2.
- The experiment's 456-line `dependencies.lock` is committed and the workflow watches that file. Locked build passed: [run 46168117108](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46168117108).
- Board GPIO validation was synchronized with the latest foundation branch and built successfully: [run 46168427905](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46168427905).
- The probe initializes the panel and attempts one centered 64×64 RGB565 four-quadrant pattern using an 8,192-byte DMA-capable internal buffer.
- The color-transfer callback uses an ISR-safe binary semaphore. The application waits up to 2 seconds for completion. On timeout, the buffer, panel IO and SPI bus are intentionally retained because timeout alone does not prove DMA has stopped reading the buffer.
- Latest source build passed: [run 46168744280](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46168744280). No warnings from the project probe source were observed; remaining warnings came from upstream ESP-IDF/Arduino code.
- The probe remains disabled by default (`g_run_display_probe = false`). It has **not** been executed on the physical board. No screen output, color order, callback timing, DMA completion, timeout behavior or performance result is claimed.

This advances the driver candidate from a factory-symbol probe to a compile-checked panel-init and color-transfer path. It does not select the driver or satisfy the P0-C hardware acceptance gate.


What is not established yet:
- Whether the current registry release (2.0.4) resolves and builds cleanly with this repository's pinned ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 setup.
- Whether the component's current implementation and the exact ESP-IDF 5.3.2 callback path meet our required buffer ownership and failure-recovery behavior.
- Whether the user's exact GC9A01 breakout board initializes correctly with its panel revision, wiring and reset behavior.
- Whether its SPI clock and DMA behavior meet the benchmark targets on the actual ESP32-C3.

Decision: keep this as the leading candidate for a minimal isolated prototype, but do not add it to the production component manifest or claim it is selected until dependency resolution, source/API inspection, CI build and physical display smoke test pass.


Resolved component versions observed in isolated CI run [46162386073](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46162386073):

- Direct pins: `espressif/arduino-esp32 3.1.2`, `espressif/esp_lcd_gc9a01 2.0.4`, ESP-IDF `5.3.2`.
- GC9A01's `cmake_utilities` dependency resolved to `espressif/cmake_utilities 0.5.3`.
- The Component Manager processed 28 total dependencies in this configuration, including Arduino's transitive dependency set. The root `dependencies.lock` was generated but is currently ignored by `.gitignore`; this list is evidence of the CI resolution, not a committed lock file.


## SPI clock bring-up policy — updated 2026-11-29

The centralized board configuration now starts the physical bring-up at 20 MHz. This is a conservative starting point to reduce signal-integrity variables while validating wiring, panel initialization and transfer behavior. The former 40 MHz setting remains a later benchmark candidate. No SPI frequency is considered validated until measured on the actual board/display wiring.
