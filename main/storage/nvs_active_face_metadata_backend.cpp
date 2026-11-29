#include "nvs_active_face_metadata_backend.h"

namespace watch::storage {
namespace {

const char* key_for_copy(uint8_t copy_index) {
    switch (copy_index) {
        case 0: return kActiveFaceMetadataNvsKey0;
        case 1: return kActiveFaceMetadataNvsKey1;
        default: return nullptr;
    }
}

}  // namespace

NvsActiveFaceMetadataBackend::NvsActiveFaceMetadataBackend(
    nvs_handle_t handle)
    : handle_(handle), usable_(true) {}

MetadataBackendResult NvsActiveFaceMetadataBackend::read_blob(
    uint8_t copy_index,
    uint8_t* output,
    size_t capacity,
    size_t* actual_size) {
    if (!usable_ || actual_size == nullptr) {
        return MetadataBackendResult::kError;
    }
    *actual_size = 0;

    const char* key = key_for_copy(copy_index);
    if (key == nullptr) return MetadataBackendResult::kError;

    size_t required_size = 0;
    const esp_err_t size_result =
        nvs_get_blob(handle_, key, nullptr, &required_size);
    if (size_result == ESP_ERR_NVS_NOT_FOUND) {
        return MetadataBackendResult::kNotFound;
    }
    if (size_result != ESP_OK) {
        return MetadataBackendResult::kError;
    }

    *actual_size = required_size;
    if (required_size > capacity) {
        // The caller can reject an oversized record without copying it.
        return MetadataBackendResult::kOk;
    }
    if (required_size != 0U && output == nullptr) {
        *actual_size = 0;
        return MetadataBackendResult::kError;
    }
    if (required_size == 0U) return MetadataBackendResult::kOk;

    size_t read_size = capacity;
    const esp_err_t read_result =
        nvs_get_blob(handle_, key, output, &read_size);
    if (read_result != ESP_OK || read_size != required_size) {
        *actual_size = 0;
        return MetadataBackendResult::kError;
    }

    *actual_size = read_size;
    return MetadataBackendResult::kOk;
}

MetadataBackendResult NvsActiveFaceMetadataBackend::write_blob(
    uint8_t copy_index,
    const uint8_t* data,
    size_t length) {
    if (!usable_) return MetadataBackendResult::kError;

    const char* key = key_for_copy(copy_index);
    if (key == nullptr || data == nullptr ||
        length != kMetadataRecordEncodedSize) {
        return MetadataBackendResult::kError;
    }

    if (nvs_set_blob(handle_, key, data, length) != ESP_OK) {
        // Do not assume that every NVS write error leaves the handle's view
        // and the flash contents unchanged. Reopen before any further use.
        usable_ = false;
        return MetadataBackendResult::kError;
    }
    return MetadataBackendResult::kOk;
}

MetadataBackendResult NvsActiveFaceMetadataBackend::commit() {
    if (!usable_) return MetadataBackendResult::kError;

    if (nvs_commit(handle_) != ESP_OK) {
        // Persistence may be uncertain. A fresh handle is required to inspect
        // the state that survived on flash.
        usable_ = false;
        return MetadataBackendResult::kError;
    }
    return MetadataBackendResult::kOk;
}

bool NvsActiveFaceMetadataBackend::is_usable() const {
    return usable_;
}

}  // namespace watch::storage
