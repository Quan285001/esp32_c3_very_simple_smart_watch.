#pragma once

#include "active_face_metadata_store.h"

#include "nvs.h"

namespace watch::storage {

enum class NvsMetadataSessionError : uint8_t {
    kOk,
    kAlreadyStarted,
    kNotStarted,
    kInitFailed,
    kRecoveryRequired,
    kOpenFailed,
    kStoreFailed,
};

// Owns the NVS namespace handle and provides a bounded integration point for
// the two-copy metadata store. NVS flash initialization is attempted once per
// session object. The application must serialize calls to this class.
class NvsMetadataSession {
public:
    NvsMetadataSession();
    ~NvsMetadataSession();

    NvsMetadataSession(const NvsMetadataSession&) = delete;
    NvsMetadataSession& operator=(const NvsMetadataSession&) = delete;

    // Initializes the global default NVS partition and opens the dedicated
    // metadata namespace. It never erases or reformats NVS.
    NvsMetadataSessionError begin();

    // Closes only this namespace handle. Global NVS remains initialized.
    void end();

    bool is_open() const;

    NvsMetadataSessionError load(ActiveFaceMetadata* output,
                                 MetadataLoadResult* result,
                                 MetadataStoreError* store_error);

    NvsMetadataSessionError load_candidates(
        MetadataCandidateSet* output,
        MetadataStoreError* store_error);

    NvsMetadataSessionError save(const ActiveFaceMetadata* metadata,
                                 MetadataStoreError* store_error);

private:
    bool flash_init_attempted_;
    bool flash_initialized_;
    bool handle_open_;
    nvs_handle_t handle_;

    NvsMetadataSessionError open_namespace();
    void reopen_after_uncertain_write();
};

const char* nvs_metadata_session_error_name(NvsMetadataSessionError error);

}  // namespace watch::storage
