#include <Arduino.h>

#include <inttypes.h>

#include "board_config.h"
#include "storage/nvs_metadata_session.h"
#include "wfs/wfs1_espidf_sha256.h"
#include "wfs/wfs1_package_verify.h"
#include "esp_chip_info.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace {

constexpr char kTag[] = "watch_boot";

// Lives for the lifetime of app_main and owns the opened NVS namespace handle.
watch::storage::NvsMetadataSession g_nvs_metadata_session;

static_assert(sizeof(void*) == 4, "ESP32-C3 target must use 32-bit pointers");
static_assert(
    watch::wfs::v1::kWfsV1MaximumPackageVerifyWorkspaceBytes == 28480,
    "WFS v1 streaming workspace budget changed; review target memory impact");

void initialize_active_face_metadata() {
    using namespace watch::storage;

    const NvsMetadataSessionError begin_result =
        g_nvs_metadata_session.begin();
    if (begin_result != NvsMetadataSessionError::kOk) {
        if (begin_result == NvsMetadataSessionError::kRecoveryRequired) {
            ESP_LOGE(
                kTag,
                "NVS metadata unavailable: recovery required; flash was NOT erased.");
        } else {
            ESP_LOGE(
                kTag,
                "NVS metadata session could not start: %s",
                nvs_metadata_session_error_name(begin_result));
        }
        return;
    }

    ActiveFaceMetadata metadata{};
    MetadataLoadResult load_result{};
    MetadataStoreError store_error = MetadataStoreError::kOk;
    const NvsMetadataSessionError result =
        g_nvs_metadata_session.load(&metadata, &load_result, &store_error);

    if (result != NvsMetadataSessionError::kOk) {
        ESP_LOGE(
            kTag,
            "Active-face metadata load failed: session=%s store=%s",
            nvs_metadata_session_error_name(result),
            metadata_store_error_name(store_error));
        return;
    }

    if (load_result.state == MetadataLoadState::kEmpty) {
        ESP_LOGI(kTag, "No active-face metadata record exists yet.");
        return;
    }

    ESP_LOGI(
        kTag,
        "Active-face metadata loaded: generation=%" PRIu32
        " slot=%c design_id=%.*s",
        metadata.generation,
        metadata.active_slot == 0U ? 'A' : 'B',
        static_cast<int>(metadata.design_id_length),
        metadata.design_id);
}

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
        "CS=%d DC=%d RST=%d BOOT=%d SPI_bringup=%u Hz",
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

    // Phase 0 known-answer test: SHA-256("abc"). A failure keeps WFS
    // package verification disabled until the crypto path is investigated.
    if (watch::wfs::v1::espidf_sha256_known_answer_test()) {
        ESP_LOGI(kTag, "mbedTLS SHA-256 known-answer test passed.");
    } else {
        ESP_LOGE(kTag, "mbedTLS SHA-256 known-answer test FAILED; do not enable WFS verification.");
    }

    // M0: ESP-IDF baseline before Arduino initialization.
    log_memory_snapshot("M0_BEFORE_ARDUINO");

    // Arduino is used as an ESP-IDF component. Autostart is deliberately
    // disabled; application startup remains owned by ESP-IDF app_main().
    initArduino();

    // M1: memory after Arduino core initialization.
    log_memory_snapshot("M1_AFTER_ARDUINO");

    // initArduino() returns void; it has no status value to inspect. Exercise
    // one lightweight Arduino API to verify that the initialized core is usable.
    const unsigned long arduino_millis = millis();
    ESP_LOGI(
        kTag,
        "Arduino API smoke test passed: millis=%lu",
        arduino_millis);

    // Read-only boot integration for active-face metadata. No metadata is
    // created or modified here. Empty storage is reported; actual built-in face
    // selection/rendering is a later runtime integration step.
    initialize_active_face_metadata();
    log_memory_snapshot("M2_AFTER_NVS_METADATA_LOAD");

    // Future BLE integration note for the pinned Arduino-ESP32 3.1.2:
    // when CONFIG_BT_ENABLED is set, its weak btInUse() implementation returns
    // true by default on ESP32-C3, so initArduino() retains BT memory unless
    // another component overrides that policy. Re-check this behavior whenever
    // Arduino-ESP32 is upgraded; newer releases use explicit BLE-memory marker
    // headers. Verify the resolved config and linked implementation before
    // enabling direct ESP-IDF NimBLE.

    ESP_LOGI(
        kTag,
        "WFS1 maximum streaming verification workspace: %u bytes "
        "(JSON buffers + I/O chunk + asset/object records; excludes package input, descriptors and stack)",
        static_cast<unsigned>(
            watch::wfs::v1::kWfsV1MaximumPackageVerifyWorkspaceBytes));

    ESP_LOGI(kTag, "Phase 0 framework + storage smoke test reached M2.");

    // TEMPORARY Phase 0 smoke-test behavior only. app_main() must later become
    // the real application coordinator/startup path; this permanent suspend is
    // not the planned Phase 1 runtime architecture.
    vTaskSuspend(nullptr);
}
