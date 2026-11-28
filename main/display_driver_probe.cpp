#include "board_config.h"

#include <cstdint>

#include "driver/spi_master.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_lcd_gc9a01.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace {

constexpr char kTag[] = "gc9a01_probe";
constexpr size_t kMaxTransferBytes = 64U * 64U * sizeof(uint16_t);

esp_lcd_panel_io_handle_t g_panel_io = nullptr;
esp_lcd_panel_handle_t g_panel = nullptr;
SemaphoreHandle_t g_color_done = nullptr;
bool g_spi_bus_initialized = false;
bool g_probe_attempted = false;

// ESP-IDF v5.3.2 invokes this callback from the SPI transaction-completion
// ISR path. Keep it ISR-safe: no logging, allocation, blocking or rendering.
bool color_transfer_done_isr(
    esp_lcd_panel_io_handle_t,
    esp_lcd_panel_io_event_data_t*,
    void* user_context) {
    auto semaphore = static_cast<SemaphoreHandle_t>(user_context);
    if (semaphore == nullptr) {
        return false;
    }

    BaseType_t higher_priority_task_woken = pdFALSE;
    const BaseType_t given = xSemaphoreGiveFromISR(
        semaphore, &higher_priority_task_woken);

    if (given == pdTRUE && higher_priority_task_woken == pdTRUE) {
        // The v5.3.2 panel-IO wrapper does not propagate the callback's bool
        // return value, so perform the ISR yield explicitly when required.
        portYIELD_FROM_ISR(higher_priority_task_woken);
    }

    return higher_priority_task_woken == pdTRUE;
}

void release_probe_resources() {
    if (g_panel != nullptr) {
        esp_lcd_panel_del(g_panel);
        g_panel = nullptr;
    }
    if (g_panel_io != nullptr) {
        esp_lcd_panel_io_del(g_panel_io);
        g_panel_io = nullptr;
    }
    if (g_color_done != nullptr) {
        vSemaphoreDelete(g_color_done);
        g_color_done = nullptr;
    }
    if (g_spi_bus_initialized) {
        spi_bus_free(SPI2_HOST);
        g_spi_bus_initialized = false;
    }
}

}  // namespace

// This is an opt-in, one-shot hardware probe. app_main does not call it by
// default. Set g_run_display_probe in app_main.cpp only when the physical
// board and display are connected and the hardware preflight is complete.
extern "C" esp_err_t gc9a01_panel_init_probe(void) {
    if (g_probe_attempted) {
        return ESP_ERR_INVALID_STATE;
    }
    g_probe_attempted = true;

    // Avoid the component's convenience macro here as well: explicit
    // zero-initialization keeps newly added ESP-IDF config fields at defaults
    // without missing-field-initializer warnings.
    spi_bus_config_t bus_config{};
    bus_config.mosi_io_num = board::display::kMosi;
    bus_config.miso_io_num = board::display::kMiso;
    bus_config.sclk_io_num = board::display::kSclk;
    bus_config.quadwp_io_num = -1;
    bus_config.quadhd_io_num = -1;
    bus_config.data4_io_num = -1;
    bus_config.data5_io_num = -1;
    bus_config.data6_io_num = -1;
    bus_config.data7_io_num = -1;
    bus_config.max_transfer_sz = static_cast<int>(kMaxTransferBytes);

    esp_err_t err = spi_bus_initialize(
        SPI2_HOST, &bus_config, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "spi_bus_initialize failed: %s", esp_err_to_name(err));
        return err;
    }
    g_spi_bus_initialized = true;

    g_color_done = xSemaphoreCreateBinary();
    if (g_color_done == nullptr) {
        release_probe_resources();
        return ESP_ERR_NO_MEM;
    }

    // Do not use GC9A01_PANEL_IO_SPI_CONFIG here: that convenience macro
    // hard-codes 80 MHz and a queue depth of 10. Keep both choices explicit.
    esp_lcd_panel_io_spi_config_t io_config{};
    io_config.cs_gpio_num = board::display::kCs;
    io_config.dc_gpio_num = board::display::kDc;
    io_config.spi_mode = 0;
    io_config.pclk_hz = board::display::kSpiClockHz;
    io_config.trans_queue_depth = 1;
    io_config.on_color_trans_done = color_transfer_done_isr;
    io_config.user_ctx = g_color_done;
    io_config.lcd_cmd_bits = 8;
    io_config.lcd_param_bits = 8;

    err = esp_lcd_new_panel_io_spi(
        static_cast<esp_lcd_spi_bus_handle_t>(SPI2_HOST),
        &io_config,
        &g_panel_io);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "esp_lcd_new_panel_io_spi failed: %s", esp_err_to_name(err));
        release_probe_resources();
        return err;
    }

    // ESP-IDF 5.3.2 uses the rgb_endian member. Newer examples may use
    // rgb_ele_order; keep this source aligned with the pinned IDF version.
    esp_lcd_panel_dev_config_t panel_config{};
    panel_config.reset_gpio_num = board::display::kReset;
    panel_config.rgb_endian = LCD_RGB_ENDIAN_RGB;
    panel_config.bits_per_pixel = board::display::kBitsPerPixel;

    err = esp_lcd_new_panel_gc9a01(g_panel_io, &panel_config, &g_panel);
    if (err == ESP_OK) {
        err = esp_lcd_panel_reset(g_panel);
    }
    if (err == ESP_OK) {
        err = esp_lcd_panel_init(g_panel);
    }
    if (err == ESP_OK) {
        err = esp_lcd_panel_disp_on_off(g_panel, true);
    }

    if (err != ESP_OK) {
        ESP_LOGE(kTag, "GC9A01 panel setup failed: %s", esp_err_to_name(err));
        release_probe_resources();
        return err;
    }

    ESP_LOGI(
        kTag,
        "GC9A01 panel init calls completed (SPI=%u Hz, queue_depth=1, max_transfer=%u)",
        board::display::kSpiClockHz,
        static_cast<unsigned>(kMaxTransferBytes));
    return ESP_OK;
}
