#include <Arduino.h>

#include "board_config.h"
#include "esp_err.h"
#include "esp_chip_info.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

extern "C" esp_err_t gc9a01_panel_init_probe(void);

namespace {

constexpr char kTag[] = "watch_boot";

// Keep disabled for CI and source-only work. Enable only after the physical
// board, display wiring and ESP32-C3 strapping preflight have been checked.
volatile bool g_run_display_probe = false;

void log_memory_snapshot(const char* checkpoint) {
    const size_t free_8bit = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    const size_t largest_8bit = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    const size_t minimum_8bit = heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT);
    const size_t free_dma = heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_8BIT);
    // ESP-IDF's FreeRTOS port reports this high-water mark in bytes
    // (unlike vanilla FreeRTOS, which reports words).
    const UBaseType_t stack_high_water_bytes = uxTaskGetStackHighWaterMark(nullptr);

    ESP_LOGI(
        kTag,
        "[%s] heap_free_8bit=%u largest_8bit=%u min_free_8bit=%u "
        "heap_free_dma=%u app_main_stack_high_water=%u",
        checkpoint,
        static_cast<unsigned>(free_8bit),
        static_cast<unsigned>(largest_8bit),
        static_cast<unsigned>(minimum_8bit),
        static_cast<unsigned>(free_dma),
        static_cast<unsigned>(stack_high_water_bytes));
}

}  // namespace

extern "C" void app_main(void) {
    esp_chip_info_t chip_info{};
    esp_chip_info(&chip_info);

    ESP_LOGI(
        kTag,
        "Booting new firmware foundation: model=%d revision=%d cores=%d",
        static_cast<int>(chip_info.model),
        chip_info.revision,
        chip_info.cores);

    ESP_LOGI(
        kTag,
        "Board config: %s, GC9A01=%dx%d RGB%d, SCLK=%d MOSI=%d MISO=%d "
        "CS=%d DC=%d RST=%d BOOT=%d SPI_candidate=%u Hz",
        board::kModel,
        board::display::kWidth,
        board::display::kHeight,
        board::display::kBitsPerPixel,
        board::display::kSclk,
        board::display::kMosi,
        board::display::kMiso,
        board::display::kCs,
        board::display::kDc,
        board::display::kReset,
        board::buttons::kBoot,
        board::display::kSpiClockHz);

    // M0: ESP-IDF baseline before Arduino initialization.
    log_memory_snapshot("M0_BEFORE_ARDUINO");

    // Arduino is used as an ESP-IDF component. Autostart is deliberately
    // disabled; application startup remains owned by ESP-IDF app_main().
    initArduino();

    // M1: memory after Arduino core initialization.
    log_memory_snapshot("M1_AFTER_ARDUINO");

    if (g_run_display_probe) {
        ESP_LOGI(kTag, "Starting opt-in GC9A01 initialization probe.");
        const esp_err_t display_result = gc9a01_panel_init_probe();
        ESP_LOGI(
            kTag,
            "GC9A01 initialization probe result: %s",
            esp_err_to_name(display_result));
    }

    ESP_LOGI(kTag, "Phase 0 framework smoke test reached M1.");

    // Arduino component guidance requires app_main() not to fall through to
    // its end. Suspend this smoke-test task indefinitely without a busy loop.
    vTaskSuspend(nullptr);
}
