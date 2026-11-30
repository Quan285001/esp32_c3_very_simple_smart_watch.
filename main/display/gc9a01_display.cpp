#include "gc9a01_display.h"

#include "board_config.h"
#include "esp_lcd_gc9a01.h"
#include "esp_lcd_io_spi.h"
#include "esp_log.h"


namespace watch::display {
namespace {

constexpr char kTag[] = "gc9a01";
constexpr spi_host_device_t kSpiHost = SPI2_HOST;

}  // namespace

Gc9a01Display::~Gc9a01Display() {
    (void)end();
}

bool Gc9a01Display::on_color_transfer_done(
    esp_lcd_panel_io_handle_t panel_io,
    esp_lcd_panel_io_event_data_t* event_data,
    void* user_context) {
    (void)panel_io;
    (void)event_data;
    auto* self = static_cast<Gc9a01Display*>(user_context);
    if (self == nullptr || self->transfer_done_ == nullptr) return false;
    BaseType_t higher_priority_task_woken = pdFALSE;
    (void)xSemaphoreGiveFromISR(
        self->transfer_done_, &higher_priority_task_woken);
    return higher_priority_task_woken == pdTRUE;
}

esp_err_t Gc9a01Display::cleanup_after_failure(esp_err_t cause) {
    (void)end();
    return cause;
}

esp_err_t Gc9a01Display::begin() {
    if (panel_ != nullptr || io_ != nullptr || spi_bus_owned_) {
        return ESP_ERR_INVALID_STATE;
    }

    constexpr size_t max_transfer_bytes = kGc9a01TransferBufferBytes;
    const spi_bus_config_t bus_config =
        GC9A01_PANEL_BUS_SPI_CONFIG(
            board::display::kSclk,
            board::display::kMosi,
            max_transfer_bytes);

    esp_err_t result =
        spi_bus_initialize(kSpiHost, &bus_config, SPI_DMA_CH_AUTO);
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "SPI bus initialization failed: %s",
                 esp_err_to_name(result));
        return result;
    }
    spi_bus_owned_ = true;

    transfer_done_ = xSemaphoreCreateBinary();
    if (transfer_done_ == nullptr) {
        return cleanup_after_failure(ESP_ERR_NO_MEM);
    }

    // Do not use GC9A01_PANEL_IO_SPI_CONFIG here: its convenience macro
    // hard-codes 80 MHz. Keep the board's reviewed 20 MHz bring-up clock.
    const esp_lcd_panel_io_spi_config_t io_config = {
        .cs_gpio_num = board::display::kCs,
        .dc_gpio_num = board::display::kDc,
        .spi_mode = 0,
        .pclk_hz = board::display::kSpiClockHz,
        .trans_queue_depth = 1,
        .on_color_trans_done = nullptr,
        .user_ctx = nullptr,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .flags = {},
    };

    result = esp_lcd_new_panel_io_spi(
        reinterpret_cast<esp_lcd_spi_bus_handle_t>(static_cast<std::uintptr_t>(kSpiHost)),
        &io_config,
        &io_);
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "SPI panel IO creation failed: %s",
                 esp_err_to_name(result));
        return cleanup_after_failure(result);
    }

    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = board::display::kReset,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = board::display::kBitsPerPixel,
        .vendor_config = nullptr,
        .flags = {},
    };

    result = esp_lcd_new_panel_gc9a01(io_, &panel_config, &panel_);
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "GC9A01 panel creation failed: %s",
                 esp_err_to_name(result));
        return cleanup_after_failure(result);
    }

    result = esp_lcd_panel_reset(panel_);
    if (result == ESP_OK) result = esp_lcd_panel_init(panel_);
    if (result == ESP_OK) result = esp_lcd_panel_disp_on_off(panel_, true);
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "GC9A01 panel initialization failed: %s",
                 esp_err_to_name(result));
        return cleanup_after_failure(result);
    }

    ESP_LOGI(
        kTag,
        "GC9A01 ready: %dx%d RGB565 SPI=%u Hz tile=%ux%u workspace=%u bytes",
        board::display::kWidth,
        board::display::kHeight,
        board::display::kSpiClockHz,
        kGc9a01TileWidth,
        kGc9a01TileHeight,
        static_cast<unsigned>(sizeof(transfer_buffer_)));
    return ESP_OK;
}

esp_err_t Gc9a01Display::write_tile(const rendering::TileView& tile) {
    if (panel_ == nullptr) return ESP_ERR_INVALID_STATE;
    if (tile.pixels == nullptr || tile.width == 0U || tile.height == 0U ||
        tile.width > kGc9a01TileWidth ||
        tile.height > kGc9a01TileHeight ||
        tile.stride < tile.width) {
        return ESP_ERR_INVALID_ARG;
    }

    const uint32_t right =
        static_cast<uint32_t>(tile.origin_x) + tile.width;
    const uint32_t bottom =
        static_cast<uint32_t>(tile.origin_y) + tile.height;
    if (right > static_cast<uint32_t>(board::display::kWidth) ||
        bottom > static_cast<uint32_t>(board::display::kHeight)) {
        return ESP_ERR_INVALID_ARG;
    }

    // The renderer stores host-native uint16_t RGB565 values. The panel's
    // serial pixel stream is MSB-first, so serialize each pixel high byte first.
    for (uint16_t row = 0U; row < tile.height; ++row) {
        const uint16_t* source =
            tile.pixels + static_cast<size_t>(row) * tile.stride;
        for (uint16_t column = 0U; column < tile.width; ++column) {
            const uint16_t pixel = source[column];
            const size_t offset =
                (static_cast<size_t>(row) * tile.width + column) * 2U;
            transfer_buffer_[offset] =
                static_cast<uint8_t>((pixel >> 8U) & 0xffU);
            transfer_buffer_[offset + 1U] =
                static_cast<uint8_t>(pixel & 0xffU);
        }
    }

    return esp_lcd_panel_draw_bitmap(
        panel_,
        tile.origin_x,
        tile.origin_y,
        static_cast<int>(right),
        static_cast<int>(bottom),
        transfer_buffer_);
}

esp_err_t Gc9a01Display::end() {
    esp_err_t first_error = ESP_OK;

    if (panel_ != nullptr) {
        const esp_err_t result = esp_lcd_panel_disp_on_off(panel_, false);
        if (result != ESP_OK && first_error == ESP_OK) first_error = result;
        const esp_err_t delete_result = esp_lcd_panel_del(panel_);
        if (delete_result != ESP_OK && first_error == ESP_OK) {
            first_error = delete_result;
        }
        panel_ = nullptr;
    }

    if (io_ != nullptr) {
        const esp_err_t result = esp_lcd_panel_io_del(io_);
        if (result != ESP_OK && first_error == ESP_OK) first_error = result;
        io_ = nullptr;
    }

    if (transfer_done_ != nullptr) {\n        vSemaphoreDelete(transfer_done_);\n        transfer_done_ = nullptr;\n    }\n\n    if (spi_bus_owned_) {
        const esp_err_t result = spi_bus_free(kSpiHost);
        if (result != ESP_OK && first_error == ESP_OK) first_error = result;
        if (result == ESP_OK) spi_bus_owned_ = false;
    }

    return first_error;
}

}  // namespace watch::display
