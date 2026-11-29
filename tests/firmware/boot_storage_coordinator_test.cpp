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
    unsigned mount_calls = 0;
    unsigned metadata_calls = 0;
    unsigned file_calls = 0;

    bool mount_filesystem_without_format() override {
        ++mount_calls;
        return mount_ok;
    }

    watch::storage::BootMetadataStatus load_active_metadata(
        watch::storage::ActiveFaceMetadata* output) override {
        ++metadata_calls;
        if (metadata_status == watch::storage::BootMetadataStatus::kFound) {
            *output = metadata;
        }
        return metadata_status;
    }

    watch::storage::BootFaceFileStatus validate_face_file(
        const watch::storage::ActiveFaceMetadata&) override {
        ++file_calls;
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

    // Null inputs are handled deterministically.
    assert(select_boot_face(nullptr, &selection) ==
           BootSelectionReason::kInvalidArgument);
    assert_fallback(selection);
    assert(select_boot_face(&backend, nullptr) ==
           BootSelectionReason::kInvalidArgument);

    return 0;
}
