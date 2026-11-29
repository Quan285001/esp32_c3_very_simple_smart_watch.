#include "nvs_metadata_session.h"

#include "nvs_active_face_metadata_backend.h"

#include "esp_err.h"
#include "nvs_flash.h"

namespace watch::storage {

NvsMetadataSession::NvsMetadataSession()
    : flash_init_attempted_(false),
      flash_initialized_(false),
      handle_open_(false),
      handle_(0) {}

NvsMetadataSession::~NvsMetadataSession() {
    end();
}

NvsMetadataSessionError NvsMetadataSession::begin() {
    if (handle_open_) return NvsMetadataSessionError::kAlreadyStarted;

    if (!flash_init_attempted_) {
        flash_init_attempted_ = true;
        const esp_err_t init_result = nvs_flash_init();
        if (init_result == ESP_ERR_NVS_NO_FREE_PAGES ||
            init_result == ESP_ERR_NVS_NEW_VERSION_FOUND) {
            return NvsMetadataSessionError::kRecoveryRequired;
        }
        if (init_result != ESP_OK) {
            return NvsMetadataSessionError::kInitFailed;
        }
        flash_initialized_ = true;
    }

    if (!flash_initialized_) {
        // Do not silently retry global initialization in the same object.
        // The caller must decide whether/how to recover from the init failure.
        return NvsMetadataSessionError::kInitFailed;
    }

    return open_namespace();
}

void NvsMetadataSession::end() {
    if (handle_open_) {
        nvs_close(handle_);
        handle_open_ = false;
        handle_ = 0;
    }
}

bool NvsMetadataSession::is_open() const {
    return handle_open_;
}

NvsMetadataSessionError NvsMetadataSession::open_namespace() {
    if (!flash_initialized_) return NvsMetadataSessionError::kNotStarted;
    if (handle_open_) return NvsMetadataSessionError::kAlreadyStarted;

    nvs_handle_t opened_handle = 0;
    const esp_err_t open_result = nvs_open(
        kActiveFaceMetadataNvsNamespace, NVS_READWRITE, &opened_handle);
    if (open_result != ESP_OK) {
        return NvsMetadataSessionError::kOpenFailed;
    }

    handle_ = opened_handle;
    handle_open_ = true;
    return NvsMetadataSessionError::kOk;
}

void NvsMetadataSession::reopen_after_uncertain_write() {
    end();
    (void)open_namespace();
}

NvsMetadataSessionError NvsMetadataSession::load(
    ActiveFaceMetadata* output,
    MetadataLoadResult* result,
    MetadataStoreError* store_error) {
    if (!handle_open_) return NvsMetadataSessionError::kNotStarted;
    if (store_error == nullptr) return NvsMetadataSessionError::kStoreFailed;

    NvsActiveFaceMetadataBackend backend(handle_);
    ActiveFaceMetadataStore store(&backend);
    *store_error = store.load(output, result);

    if (*store_error != MetadataStoreError::kOk) {
        return NvsMetadataSessionError::kStoreFailed;
    }
    return NvsMetadataSessionError::kOk;
}

NvsMetadataSessionError NvsMetadataSession::load_candidates(
    MetadataCandidateSet* output,
    MetadataStoreError* store_error) {
    if (!handle_open_) return NvsMetadataSessionError::kNotStarted;
    if (output == nullptr || store_error == nullptr) {
        return NvsMetadataSessionError::kStoreFailed;
    }

    NvsActiveFaceMetadataBackend backend(handle_);
    ActiveFaceMetadataStore store(&backend);
    *store_error = store.load_candidates(output);
    if (*store_error != MetadataStoreError::kOk) {
        return NvsMetadataSessionError::kStoreFailed;
    }
    return NvsMetadataSessionError::kOk;
}

NvsMetadataSessionError NvsMetadataSession::save(
    const ActiveFaceMetadata* metadata,
    MetadataStoreError* store_error) {
    if (!handle_open_) return NvsMetadataSessionError::kNotStarted;
    if (store_error == nullptr) return NvsMetadataSessionError::kStoreFailed;

    NvsActiveFaceMetadataBackend backend(handle_);
    ActiveFaceMetadataStore store(&backend);
    *store_error = store.save(metadata);

    if (!backend.is_usable()) {
        // A write/commit error makes the backend handle view uncertain. Close
        // it and reopen before another store operation can inspect flash.
        reopen_after_uncertain_write();
    }

    if (*store_error != MetadataStoreError::kOk) {
        return NvsMetadataSessionError::kStoreFailed;
    }
    return NvsMetadataSessionError::kOk;
}

const char* nvs_metadata_session_error_name(
    NvsMetadataSessionError error) {
    switch (error) {
        case NvsMetadataSessionError::kOk: return "ok";
        case NvsMetadataSessionError::kAlreadyStarted: return "already_started";
        case NvsMetadataSessionError::kNotStarted: return "not_started";
        case NvsMetadataSessionError::kInitFailed: return "init_failed";
        case NvsMetadataSessionError::kRecoveryRequired: return "recovery_required";
        case NvsMetadataSessionError::kOpenFailed: return "open_failed";
        case NvsMetadataSessionError::kStoreFailed: return "store_failed";
        default: return "unknown";
    }
}

}  // namespace watch::storage
