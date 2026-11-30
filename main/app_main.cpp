#include <Arduino.h>

#include <inttypes.h>
#include <cstdio>
#include <cstring>

#include "board_config.h"
#include "display/gc9a01_display.h"
#include "rendering/rendering_core.h"
#include "runtime/runtime_coordinator.h"
#include "transport/wfs_ble_control.h"
#include "transport/wfs_ble_service.h"
#include "transport/wfs_face_install_storage.h"
#include "storage/boot_storage_coordinator.h"
#include "storage/face_package_stager.h"
#include "storage/littlefs_boot_storage_backend.h"
#include "storage/nvs_metadata_session.h"
#include "storage/wfs1_boot_face_validator.h"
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
watch::runtime::RuntimeCoordinator g_runtime_coordinator;
watch::display::Gc9a01Display g_gc9a01_display;
watch::transport::WfsBleService* g_wfs_ble_service = nullptr;

static_assert(sizeof(void*) == 4, "ESP32-C3 target must use 32-bit pointers");
static_assert(
    watch::wfs::v1::kWfsV1MaximumPackageVerifyWorkspaceBytes == 28480,
    "WFS v1 streaming workspace budget changed; review target memory impact");

bool initialize_active_face_metadata(
    watch::storage::BootFaceSelection* selection_output) {
    using namespace watch::storage;
    if (selection_output != nullptr) *selection_output = {};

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
        return false;
    }

#if defined(CONFIG_WATCH_LITTLEFS_PARTITION_LABEL) && \
    defined(CONFIG_WATCH_LITTLEFS_MOUNT_PATH)
    if (CONFIG_WATCH_LITTLEFS_PARTITION_LABEL[0] != '\0' &&
        CONFIG_WATCH_LITTLEFS_MOUNT_PATH[0] != '\0') {
        LittleFsBootStorageBackend backend(
            &g_nvs_metadata_session,
            CONFIG_WATCH_LITTLEFS_PARTITION_LABEL,
            CONFIG_WATCH_LITTLEFS_MOUNT_PATH,
            verify_littlefs_boot_face,
            nullptr);
        if (!backend.is_configured()) {
            ESP_LOGE(kTag, "LittleFS boot backend configuration is invalid.");
            return false;
        }

        BootFaceSelection selection{};
        const BootSelectionReason reason =
            select_boot_face(&backend, &selection);
        if (selection_output != nullptr) *selection_output = selection;
        if (selection.filesystem_ready) {
            const FaceStagingRecoveryError recovery =
                recover_stale_face_staging_files(
                    CONFIG_WATCH_LITTLEFS_MOUNT_PATH);
            if (recovery != FaceStagingRecoveryError::kOk) {
                ESP_LOGW(
                    kTag,
                    "Stale face staging cleanup failed: %u; published slots were not changed.",
                    static_cast<unsigned>(recovery));
            }
        }
        ESP_LOGI(
            kTag,
            "Boot face selection: reason=%s source=%u filesystem_ready=%u "
            "generation=%" PRIu32 " slot=%c design_id=%.*s",
            boot_selection_reason_name(reason),
            static_cast<unsigned>(selection.source),
            selection.filesystem_ready ? 1U : 0U,
            selection.generation,
            selection.source == BootFaceSource::kCustomSlotA ? 'A' :
                (selection.source == BootFaceSource::kCustomSlotB ? 'B' : '-'),
            static_cast<int>(selection.design_id_length),
            selection.design_id);
        return selection.filesystem_ready;
    }
#endif

    // With no verified partition label + mount path configured, do not guess
    // a partition or mount point. Keep the metadata session read-only and
    // report the newest valid record for diagnostics; custom-face selection
    // remains disabled and the application uses its built-in fallback path.
    MetadataCandidateSet candidates{};
    MetadataStoreError store_error = MetadataStoreError::kOk;
    const NvsMetadataSessionError result =
        g_nvs_metadata_session.load_candidates(&candidates, &store_error);
    if (result != NvsMetadataSessionError::kOk) {
        ESP_LOGE(
            kTag,
            "Active-face metadata candidates failed: session=%s store=%s",
            nvs_metadata_session_error_name(result),
            metadata_store_error_name(store_error));
        return false;
    }

    if (candidates.state == MetadataLoadState::kEmpty) {
        ESP_LOGI(kTag, "No active-face metadata record exists yet.");
        return false;
    }
    if (candidates.count == 0U || candidates.count > 2U) {
        ESP_LOGE(kTag, "Active-face metadata candidate set is invalid.");
        return false;
    }

    const ActiveFaceMetadata& newest = candidates.records[0];
    ESP_LOGI(
        kTag,
        "Active-face metadata loaded (selection disabled until LittleFS is configured): "
        "candidates=%u generation=%" PRIu32 " slot=%c design_id=%.*s",
        static_cast<unsigned>(candidates.count),
        newest.generation,
        newest.active_slot == 0U ? 'A' : 'B',
        static_cast<int>(newest.design_id_length),
        newest.design_id);
    // NVS is readable, but without a verified LittleFS partition custom-face
    // selection and transfer remain disabled for this boot.
    return false;
}

bool initialize_display() {
    using namespace watch::rendering;

    static constexpr char kBootText[] = "12:00\nWFS R1";
    static constexpr RenderObject kBootObjects[] = {
        {0, RenderObjectType::kCircle, kRenderObjectVisible, 0x39e7U,
         8, 8, 224, 224},
        {1, RenderObjectType::kCircle, kRenderObjectVisible, 0x0863U,
         15, 15, 210, 210},
        {2, RenderObjectType::kRectangle, kRenderObjectVisible, 0x07ffU,
         116, 27, 8, 16},
        {2, RenderObjectType::kRectangle, kRenderObjectVisible, 0x07ffU,
         116, 197, 8, 16},
        {2, RenderObjectType::kRectangle, kRenderObjectVisible, 0x07ffU,
         27, 116, 16, 8},
        {2, RenderObjectType::kRectangle, kRenderObjectVisible, 0x07ffU,
         197, 116, 16, 8},
        {3, RenderObjectType::kText, kRenderObjectVisible, 0xffffU,
         40, 80, 160, 56, 0U, 5U, 4U, TextAlign::kCenter},
        {4, RenderObjectType::kText, kRenderObjectVisible, 0x07ffU,
         40, 145, 160, 28, 6U, 6U, 2U, TextAlign::kCenter},
        {5, RenderObjectType::kCircle, kRenderObjectVisible, 0xffffU,
         114, 114, 12, 12},
    };
    static_assert(
        sizeof(kBootObjects) / sizeof(kBootObjects[0]) <=
            kMaximumSceneObjects,
        "Boot diagnostic scene exceeds R1 object limit");

    const esp_err_t begin_result = g_gc9a01_display.begin();
    if (begin_result != ESP_OK) {
        ESP_LOGE(
            kTag,
            "GC9A01 initialization failed: %s",
            esp_err_to_name(begin_result));
        return false;
    }

    const RenderSceneView boot_scene{
        0x0863U,
        kBootObjects,
        sizeof(kBootObjects) / sizeof(kBootObjects[0]),
        kBootText,
        sizeof(kBootText) - 1U,
        wfs_mono_5x7_v1_glyph_rows(),
    };
    const esp_err_t render_result =
        g_gc9a01_display.render_scene(boot_scene);
    if (render_result != ESP_OK) {
        ESP_LOGE(
            kTag,
            "GC9A01 boot diagnostic render failed: %s",
            esp_err_to_name(render_result));
        (void)g_gc9a01_display.end();
        return false;
    }

    ESP_LOGI(
        kTag,
        "GC9A01 boot diagnostic scene sent in bounded 32x32 tiles.");
    return true;
}

bool render_selected_face(
    const watch::storage::BootFaceSelection& selection) {
    using namespace watch::storage;
    using namespace watch::rendering;

    if (selection.source == BootFaceSource::kBuiltInFallback ||
        !selection.filesystem_ready || selection.active_slot > 1U) {
        return false;
    }

#if defined(CONFIG_WATCH_LITTLEFS_MOUNT_PATH)
    char path[kBootStorageMountPathCapacity + 8U]{};
    const char* leaf = selection.active_slot == 0U ? "A.wfs" : "B.wfs";
    const int length = std::snprintf(
        path, sizeof(path), "%s/%s",
        CONFIG_WATCH_LITTLEFS_MOUNT_PATH, leaf);
    if (length <= 0 || static_cast<size_t>(length) >= sizeof(path)) {
        ESP_LOGE(kTag, "Selected WFS package path exceeds its bounded buffer.");
        return false;
    }

    const ActiveFaceMetadata metadata = [&selection]() {
        ActiveFaceMetadata value{};
        value.generation = selection.generation;
        value.active_slot = selection.active_slot;
        value.design_id_length = selection.design_id_length;
        std::memcpy(value.design_id, selection.design_id,
                    selection.design_id_length);
        value.design_id[selection.design_id_length] = '\0';
        std::memcpy(value.package_sha256, selection.package_sha256,
                    sizeof(value.package_sha256));
        return value;
    }();

    // The boot selector already validated the package. This second bounded
    // read rebuilds a renderer view from immutable package bytes and verifies
    // the package digest/identity again before the view is used.
    RenderSceneView scene{};
    if (!load_littlefs_boot_scene(path, metadata, &scene)) {
        ESP_LOGE(kTag, "Selected WFS package could not be adapted to R1 scene.");
        return false;
    }
    const esp_err_t result = g_gc9a01_display.render_scene(scene);
    if (result != ESP_OK) {
        ESP_LOGE(kTag, "Selected WFS scene render failed: %s",
                 esp_err_to_name(result));
        return false;
    }
    ESP_LOGI(
        kTag,
        "Active WFS R1 face rendered: generation=%" PRIu32 " slot=%c design_id=%.*s",
        selection.generation,
        selection.active_slot == 0U ? 'A' : 'B',
        static_cast<int>(selection.design_id_length),
        selection.design_id);
    return true;
#else
    (void)selection;
    return false;
#endif
}

bool render_applied_face(
    const watch::storage::BootFaceSelection& selection, void*) {
    return render_selected_face(selection);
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

    const watch::runtime::RuntimeError begin_result =
        g_runtime_coordinator.begin_boot();
    if (begin_result != watch::runtime::RuntimeError::kOk) {
        ESP_LOGE(kTag, "Runtime coordinator could not begin: %s",
                 watch::runtime::runtime_error_name(begin_result));
        return;
    }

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

    const watch::runtime::RuntimeError platform_result =
        g_runtime_coordinator.mark_platform_ready();
    if (platform_result != watch::runtime::RuntimeError::kOk) {
        ESP_LOGE(kTag, "Runtime platform transition failed: %s",
                 watch::runtime::runtime_error_name(platform_result));
        return;
    }

    // M1: memory after Arduino core initialization.
    log_memory_snapshot("M1_AFTER_ARDUINO");

    // initArduino() returns void; it has no status value to inspect. Exercise
    // one lightweight Arduino API to verify that the initialized core is usable.
    const unsigned long arduino_millis = millis();
    ESP_LOGI(
        kTag,
        "Arduino API smoke test passed: millis=%lu",
        arduino_millis);

    // Read-only boot selection. With explicit LittleFS Kconfig values this
    // validates both metadata candidates and the referenced WFS1 package;
    // otherwise it reports metadata only and leaves custom-face selection off.
    // No metadata is created, modified, or repaired during boot.
    watch::storage::BootFaceSelection boot_selection{};
    const bool storage_ready = initialize_active_face_metadata(&boot_selection);
    const watch::runtime::RuntimeError storage_result =
        g_runtime_coordinator.mark_storage_result(storage_ready);
    if (storage_result != watch::runtime::RuntimeError::kOk) {
        ESP_LOGE(kTag, "Runtime storage transition failed: %s",
                 watch::runtime::runtime_error_name(storage_result));
        return;
    }
    log_memory_snapshot("M2_AFTER_NVS_METADATA_LOAD");

    // Initialize the GC9A01 panel and send a static diagnostic scene through
    // the bounded R1 tile renderer. This confirms the software path only; the
    // visible panel output still requires a physical hardware check.
    const bool display_ready = initialize_display();
    if (display_ready && boot_selection.source !=
            watch::storage::BootFaceSource::kBuiltInFallback) {
        if (!render_selected_face(boot_selection)) {
            ESP_LOGW(kTag, "Custom face unavailable to R1 renderer; diagnostic fallback remains visible.");
        }
    }

#if defined(CONFIG_WATCH_LITTLEFS_MOUNT_PATH)
    // Static lifetime is required because the transfer worker can outlive this
    // startup frame. The constructor is inert; no BLE radio is started here.
    static watch::transport::WfsFaceInstallStorage g_face_install_storage(
        &g_nvs_metadata_session, boot_selection,
        CONFIG_WATCH_LITTLEFS_MOUNT_PATH);
    static watch::transport::WfsBleService g_wfs_service(
        &g_face_install_storage, display_ready,
        render_applied_face, nullptr);
    g_wfs_ble_service = &g_wfs_service;
#endif
    const watch::runtime::RuntimeError display_result =
        g_runtime_coordinator.mark_display_result(display_ready);
    log_memory_snapshot("M3_AFTER_DISPLAY_INIT");
    if (display_result != watch::runtime::RuntimeError::kOk) {
        ESP_LOGE(kTag, "Runtime display transition failed: %s",
                 watch::runtime::runtime_error_name(display_result));
        return;
    }
    const watch::runtime::RuntimeError running_result =
        g_runtime_coordinator.enter_running();
    if (running_result != watch::runtime::RuntimeError::kOk) {
        ESP_LOGE(kTag, "Runtime running transition failed: %s",
                 watch::runtime::runtime_error_name(running_result));
        return;
    }
    ESP_LOGW(
        kTag,
        "Runtime state=%s storage=%s display=%s ble=%s; BLE starts only on explicit connectivity request.",
        watch::runtime::runtime_state_name(g_runtime_coordinator.state()),
        g_runtime_coordinator.storage_ready() ? "ready" : "degraded",
        g_runtime_coordinator.display_ready() ? "ready" : "unavailable",
        g_runtime_coordinator.ble_should_be_enabled() ? "on" : "off");

    // BLE lifecycle note for the pinned Arduino-ESP32 3.1.2:
    // when CONFIG_BT_ENABLED is set, its weak btInUse() implementation returns
    // true by default on ESP32-C3, so initArduino() retains BT memory. The
    // direct NimBLE service initializes the controller only on explicit start
    // and nimble_port_deinit() releases it on stop. Re-check the pinned
    // framework's BT-memory policy before any Arduino-ESP32 upgrade.

    ESP_LOGI(
        kTag,
        "WFS1 maximum streaming verification workspace: %u bytes "
        "(JSON buffers + I/O chunk + asset/object records; excludes package input, descriptors and stack)",
        static_cast<unsigned>(
            watch::wfs::v1::kWfsV1MaximumPackageVerifyWorkspaceBytes));

    ESP_LOGI(kTag, "Phase 0 framework + boot-selection + GC9A01 diagnostic path reached M3.");

    // TEMPORARY Phase 0 smoke-test behavior only. app_main() must later become
    // the real application coordinator/startup path; this permanent suspend is
    // not the planned Phase 1 runtime architecture.
    vTaskSuspend(nullptr);
}

namespace watch::transport {

esp_err_t start_watch_ble() {
    if (g_wfs_ble_service == nullptr) return ESP_ERR_INVALID_STATE;
    const runtime::RuntimeError request = g_runtime_coordinator.request_transfer();
    if (request != runtime::RuntimeError::kOk) return ESP_ERR_INVALID_STATE;

    const esp_err_t result = g_wfs_ble_service->start();
    const runtime::RuntimeError transition =
        g_runtime_coordinator.mark_transfer_started(result == ESP_OK);
    if (transition != runtime::RuntimeError::kOk) {
        if (result == ESP_OK) (void)g_wfs_ble_service->stop();
        return ESP_FAIL;
    }
    return result;
}

esp_err_t stop_watch_ble() {
    if (g_wfs_ble_service == nullptr ||
        !g_wfs_ble_service->is_running()) {
        return ESP_ERR_INVALID_STATE;
    }
    const esp_err_t result = g_wfs_ble_service->stop();
    if (result != ESP_OK) return result;
    return g_runtime_coordinator.finish_transfer() ==
        runtime::RuntimeError::kOk ? ESP_OK : ESP_FAIL;
}

bool watch_ble_is_running() {
    return g_wfs_ble_service != nullptr &&
        g_wfs_ble_service->is_running();
}

}  // namespace watch::transport
