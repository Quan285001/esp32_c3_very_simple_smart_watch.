#pragma once

#include "active_face_metadata_store.h"

#include "nvs.h"

namespace watch::storage {

// The application owns NVS initialization and this handle. Open this namespace
// with NVS_READWRITE before constructing the backend, and close the handle only
// after the backend and its store are no longer in use.
constexpr char kActiveFaceMetadataNvsNamespace[] = "watch_face";
constexpr char kActiveFaceMetadataNvsKey0[] = "face0";
constexpr char kActiveFaceMetadataNvsKey1[] = "face1";

// ESP-IDF NVS implementation of the portable two-copy metadata backend.
// The backend does not initialize/erase NVS, open/close the handle, or own it.
//
// A write or commit error makes this instance unusable. NVS can report errors
// after an update has partially progressed; the owner must close the old handle,
// reopen the namespace, and construct a fresh backend/store before retrying.
// This forces recovery to inspect persisted records instead of trusting a
// possibly stale in-memory NVS handle.
class NvsActiveFaceMetadataBackend final : public MetadataBlobBackend {
public:
    explicit NvsActiveFaceMetadataBackend(nvs_handle_t handle);

    MetadataBackendResult read_blob(uint8_t copy_index,
                                    uint8_t* output,
                                    size_t capacity,
                                    size_t* actual_size) override;

    MetadataBackendResult write_blob(uint8_t copy_index,
                                     const uint8_t* data,
                                     size_t length) override;

    MetadataBackendResult commit() override;

    bool is_usable() const;

private:
    nvs_handle_t handle_;
    bool usable_;
};

}  // namespace watch::storage
