#include "esp_lcd_gc9a01.h"

// Compile/link-only probe. This function is never called by the smoke-test app.
// It verifies that the pinned component's public API is visible to C++ and
// that the GC9A01 factory symbol is linkable in the selected ESP-IDF build.
extern "C" esp_err_t gc9a01_component_link_probe(
    esp_lcd_panel_io_handle_t io,
    const esp_lcd_panel_dev_config_t *config,
    esp_lcd_panel_handle_t *panel)
{
    return esp_lcd_new_panel_gc9a01(io, config, panel);
}
