#include "boot_storage_coordinator.h"

#include <cassert>
#include <cstring>

namespace {

class FakeBackend final : public watch::storage::BootStorageBackend {
public:
    bool mount_ok = true;
    watch::storage::BootMetadataStatus metadata_status =
        watch::storage::BootMetadataStatus::kFound;
    watch::storage::BootFaceFileStatus file_status =
        watch::storage::BootFaceFileStatus::kValid;
    watch::storage::ActiveFaceMetadata metadata{};
    watch::storage::ActiveFaceMetadata older_metadata{};
    unsigned candidate_count = 1U;
    watch::storage::BootFaceFileStatus older_file_status =
        watch::storage::BootFaceFileStatus::kValid;
    unsigned mount_calls = 0;
    unsigned metadata_calls = 0;
    unsigned file_calls = 0;

    bool mount_filesystem_without_format() override {
        ++mount_calls;
        return mount_ok;
    }

    watch::storage::BootMetadataStatus load_active_metadata_candidates(
        watch::storage::BootMetadataCandidates* output) override {
        ++metadata_calls;
        if (metadata_status == watch::storage::BootMetadataStatus::kFound) {
            output->count = static_cast<uint8_t>(candidate_count);
            if (candidate_count > 0U) output->records[0] = metadata;
            if (candidate_count > 1U) output->records[1] = older_metadata;
        }
        return metadata_status;
    }

    watch::storage::BootFaceFileStatus validate_face_file(
        const watch::storage::ActiveFaceMetadata& candidate) override {
        ++file_calls;
        if (candidate_count > 1U &&
            candidate.generation == older_metadata.generation) {
            return older_file_status;
        }
        return file_status;
    }
};

void assert_fallback(const watch::storage::BootFaceSelection& selection) {
    using namespace watch::storage;
    assert(selection.source == BootFaceSource::kBuiltInFallback);
    assert(selection.generation == 0U);
    assert(selection.design_id_length == 0U);
    assert(selection.design_id[0] == '\0');
}

}  // namespace

int main() {
    using namespace watch::storage;

    BootFaceSelection selection{};

    // Filesystem mount failure stops before metadata access. The coordinator
    // exposes no format or erase operation, so failure remains non-destructive.
    FakeBackend backend;
    backend.mount_ok = false;
    assert(select_boot_face(&backend, &selection) ==
           BootSelectionReason::kFilesystemUnavailable);
    assert_fallback(selection);
    assert(!selection.filesystem_ready);
    assert(backend.mount_calls == 1U);
    assert(backend.metadata_calls == 0U);
    assert(backend.file_calls == 0U);

    // Empty, unavailable, and invalid metadata all choose built-in fallback.
    backend = FakeBackend{};
    backend.metadata_status = BootMetadataStatus::kEmpty;
    assert(select_boot_face(&backend, &selection) ==
           BootSelectionReason::kMetadataEmpty);
    assert_fallback(selection);
    assert(backend.file_calls == 0U);

    backend = FakeBackend{};
    backend.metadata_status = BootMetadataStatus::kUnavailable;
    assert(select_boot_face(&backend, &selection) ==
           BootSelectionReason::kMetadataUnavailable);
    assert_fallback(selection);
    assert(backend.file_calls == 0U);

    backend = FakeBackend{};
    backend.metadata_status = BootMetadataStatus::kInvalid;
    assert(select_boot_face(&backend, &selection) ==
           BootSelectionReason::kMetadataInvalid);
    assert_fallback(selection);
    assert(backend.file_calls == 0U);

    // Reject malformed adapter output before touching a face path.
    backend = FakeBackend{};
    backend.metadata.active_slot = 2U;
    assert(select_boot_face(&backend, &selection) ==
           BootSelectionReason::kMetadataInvalid);
    assert_fallback(selection);
    assert(backend.file_calls == 0U);

    backend = FakeBackend{};
    backend.metadata.design_id_length =
        static_cast<uint16_t>(kMetadataDesignIdCapacity + 1U);
    assert(select_boot_face(&backend, &selection) ==
           BootSelectionReason::kMetadataInvalid);
    assert_fallback(selection);
    assert(backend.file_calls == 0U);

    // A backend must provide a terminated design ID even when its length
    // is within the nominal capacity.
    backend = FakeBackend{};
    backend.metadata.design_id_length = 4U;
    std::memcpy(backend.metadata.design_id, "test", 4U);
    backend.metadata.design_id[4] = 'x';
    assert(select_boot_face(&backend, &selection) ==
           BootSelectionReason::kMetadataInvalid);
    assert_fallback(selection);
    assert(backend.file_calls == 0U);

    // A valid record is insufficient until the referenced face file validates.
    backend = FakeBackend{};
    backend.metadata.active_slot = 1U;
    backend.metadata.generation = 42U;
    std::memcpy(backend.metadata.design_id, "minimal-analog", 14U);
    backend.metadata.design_id_length = 14U;
    backend.file_status = BootFaceFileStatus::kMissing;
    assert(select_boot_face(&backend, &selection) ==
           BootSelectionReason::kFaceFileMissing);
    assert_fallback(selection);
    assert(selection.filesystem_ready);
    assert(backend.file_calls == 1U);

    backend.file_status = BootFaceFileStatus::kInvalid;
    assert(select_boot_face(&backend, &selection) ==
           BootSelectionReason::kFaceFileInvalid);
    assert_fallback(selection);

    backend.file_status = BootFaceFileStatus::kIoError;
    assert(select_boot_face(&backend, &selection) ==
           BootSelectionReason::kFaceFileIoError);
    assert_fallback(selection);

    // When the newest metadata points to a missing/corrupt face, the
    // previous valid generation is tried before selecting built-in fallback.
    backend = FakeBackend{};
    backend.candidate_count = 2U;
    backend.metadata.active_slot = 1U;
    backend.metadata.generation = 12U;
    std::memcpy(backend.metadata.design_id, "new-face", 8U);
    backend.metadata.design_id_length = 8U;
    backend.older_metadata.active_slot = 0U;
    backend.older_metadata.generation = 11U;
    std::memcpy(backend.older_metadata.design_id, "old-face", 8U);
    backend.older_metadata.design_id_length = 8U;
    backend.file_status = BootFaceFileStatus::kInvalid;
    backend.older_file_status = BootFaceFileStatus::kValid;
    assert(select_boot_face(&backend, &selection) ==
           BootSelectionReason::kPreviousGenerationReady);
    assert(selection.source == BootFaceSource::kCustomSlotA);
    assert(selection.generation == 11U);
    assert(std::strcmp(selection.design_id, "old-face") == 0);
    assert(backend.file_calls == 2U);

    // A read error on the older candidate is not evidence that the newest
    // face is corrupt; fail closed instead of selecting an uncertain record.
    backend.file_status = BootFaceFileStatus::kMissing;
    backend.older_file_status = BootFaceFileStatus::kIoError;
    assert(select_boot_face(&backend, &selection) ==
           BootSelectionReason::kFaceFileIoError);
    assert_fallback(selection);
    assert(backend.file_calls == 4U);

    // Restore the single-candidate fixture for the success-path assertions.
    backend = FakeBackend{};
    backend.metadata.active_slot = 1U;
    backend.metadata.generation = 42U;
    std::memcpy(backend.metadata.design_id, "minimal-analog", 14U);
    backend.metadata.design_id_length = 14U;
    backend.metadata.package_sha256[0] = 0xa5U;
    backend.metadata.package_sha256[kMetadataDigestSize - 1U] = 0x5aU;

    // Only a fully validated record + file selects a custom slot.
    backend.file_status = BootFaceFileStatus::kValid;
    assert(select_boot_face(&backend, &selection) ==
           BootSelectionReason::kCustomFaceReady);
    assert(selection.source == BootFaceSource::kCustomSlotB);
    assert(selection.filesystem_ready);
    assert(selection.generation == 42U);
    assert(selection.active_slot == 1U);
    assert(selection.design_id_length == 14U);
    assert(std::strcmp(selection.design_id, "minimal-analog") == 0);
    assert(selection.package_sha256[0] == 0xa5U);
    assert(selection.package_sha256[kMetadataDigestSize - 1U] == 0x5aU);

    // Null inputs are handled deterministically.
    assert(select_boot_face(nullptr, &selection) ==
           BootSelectionReason::kInvalidArgument);
    assert_fallback(selection);
    assert(select_boot_face(&backend, nullptr) ==
           BootSelectionReason::kInvalidArgument);

    return 0;
}
