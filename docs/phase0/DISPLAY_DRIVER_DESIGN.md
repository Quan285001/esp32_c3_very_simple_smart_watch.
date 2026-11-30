# GC9A01 display adapter — implementation boundary

Date: 2026-11-30

## Implemented source slice

The firmware now has a GC9A01 panel adapter built on Espressif's maintained
`espressif/esp_lcd_gc9a01` component, pinned to version 2.0.4 and ESP-IDF's
`esp_lcd` / SPI master APIs.

- SPI2 uses the board pin map in `include/board_config.h`: SCLK GPIO4,
  MOSI GPIO6, CS GPIO7, DC GPIO2 and reset GPIO3. MISO remains disconnected.
- SPI mode 0 is configured at the board's conservative 20 MHz bring-up clock.
  The component's convenience IO macro is intentionally not used because it
  hard-codes 80 MHz.
- The Espressif panel driver's built-in vendor initialization table is used.
  It includes the GC9A01 vendor register sequence, RGB565 pixel mode, sleep-out
  and panel initialization. Panel-specific inversion, orientation and BGR
  settings remain unchanged until verified against the actual module.
- `Gc9a01Display::write_tile()` accepts caller-owned RGB565 tiles up to 32×32,
  validates bounds/stride, serializes pixels high-byte first for the SPI stream,
  and sends the tile through `esp_lcd_panel_draw_bitmap()`.
- The adapter owns a 2,048-byte render tile and a separate 2,048-byte,
  4-byte-aligned DMA serialization buffer (4,096 bytes total). It does not
  allocate a 240×240 framebuffer (115,200 bytes). The renderer's source tile
  remains unchanged.
- Keep the `Gc9a01Display` instance in static/internal DRAM rather than on a
  small task stack; its two bounded workspaces are object members.
- Color transfers are queued by ESP-IDF and complete asynchronously. The
  adapter waits on the panel IO completion callback before returning from
  `write_tile()`, preventing the next tile from overwriting a buffer still
  being read by DMA.
- Driver calls are intended to be serialized by one display-owning task.
  Initialization, transfer and teardown return ESP-IDF error codes; failures
  do not trigger storage formatting or flash erasure.

## Not yet integrated or proven

- `app_main()` does not instantiate or start this adapter yet. The runtime
  coordinator therefore continues to report the display as unavailable.
- `render_scene()` now composes a complete R1 scene in successive 32×32 tiles
  and writes each tile. It is an explicit synchronous full-screen operation;
  no timer or periodic redraw loop is started.
- There is no panel-specific backlight control in the current board pin map.
- Dirty-region updates and dynamic-object refresh are not implemented; avoid
  repeatedly calling full-scene rendering for time-varying content until a
  bounded partial-update policy is designed.
- RGB/BGR order, panel inversion, orientation, reset behavior and visible
  output must be checked on the actual wired module. No physical display test
  has been performed by this source change.
- The 20 MHz setting is a conservative initial clock, not a measured maximum.
- The panel's GRAM is used as the persistent image store; no full-frame RAM
  buffer is allocated by this adapter.

## Verification gates

1. ESP-IDF 5.3.2 default and configured LittleFS CI builds must both compile
   and link the new managed component.
2. Host tests should cover tile-bound validation and RGB565 wire-byte order
   independently of ESP-IDF.
3. On hardware, verify panel reset/initialization, solid RGB565 primary colors,
   corner/aperture behavior, tile boundaries and repeated updates. Record
   observations and logs; do not infer a hardware PASS from CI.
4. Only after the display test should the adapter be wired into the runtime
   coordinator and the WFS tile-render loop.
