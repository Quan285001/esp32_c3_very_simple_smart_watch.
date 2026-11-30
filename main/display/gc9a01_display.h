#pragma once

#include "driver/spi_master.h"
#include "esp_err.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "rendering/rendering_core.h"
#include "rgb565_wire_format.h"

#include <cstddef>
#include <cstdint>

namespace watch::display {

// Bounded transfer workspace: 32x32 RGB565 pixels, byte-swapped for the
// GC9A01 SPI wire format. The complete 240x240 framebuffer is never allocated.
constexpr uint16_t kGc9a01TileWidth = kRgb565WireTileMaximumWidth;
constexpr uint16_t kGc9a01TileHeight = kRgb565WireTileMaximumHeight;
constexpr size_t kGc9a01TilePixelCapacity =
    static_cast<size_t>(kGc9a01TileWidth) * kGc9a01TileHeight;
constexpr size_t kGc9a01TransferBufferBytes =
    kGc9a01TilePixelCapacity * sizeof(uint16_t);

class Gc9a01Display final {
public:
    Gc9a01Display() = default;
    ~Gc9a01Display();

    Gc9a01Display(const Gc9a01Display&) = delete;
    Gc9a01Display& operator=(const Gc9a01Display&) = delete;

    // Initializes SPI2 and the Espressif GC9A01 panel driver at the board's
    // conservative 20 MHz bring-up clock. Does not allocate a full framebuffer.
    esp_err_t begin();

    // Sends one caller-owned RGB565 tile. The source buffer is not modified.
    // Calls must be serialized by the single display-owning task.
    esp_err_t write_tile(const rendering::TileView& tile);

    // Renders and transfers a complete R1 scene in 32x32 tiles. This is an
    // explicit full-screen operation; it does not schedule periodic redraws.
    esp_err_t render_scene(const rendering::RenderSceneView& scene);

    // Turns the panel off and releases panel, IO and SPI bus resources.
    esp_err_t end();

    bool ready() const { return panel_ != nullptr; }

private:
    esp_err_t cleanup_after_failure(esp_err_t cause);
    static bool on_color_transfer_done(
        esp_lcd_panel_io_handle_t panel_io,
        esp_lcd_panel_io_event_data_t* event_data,
        void* user_context);

    esp_lcd_panel_io_handle_t io_ = nullptr;
    esp_lcd_panel_handle_t panel_ = nullptr;
    bool spi_bus_owned_ = false;
    SemaphoreHandle_t transfer_done_ = nullptr;
    alignas(4) uint16_t render_buffer_[kGc9a01TilePixelCapacity]{};
    alignas(4) uint8_t transfer_buffer_[kGc9a01TransferBufferBytes]{};
};

static_assert(kGc9a01TransferBufferBytes == 2048U,
              "GC9A01 tile transfer workspace budget changed");

}  // namespace watch::display
