#pragma once

#include "wfs/wfs1_package_source.h"
#include "wfs/wfs1_posix_package_writer.h"

#include <cstddef>
#include <cstdint>

namespace watch::storage {

constexpr size_t kFaceSlotPathCapacity = 128;

struct FaceSlotPaths {
    char active_path[kFaceSlotPathCapacity]{};
    char inactive_path[kFaceSlotPathCapacity]{};
    char staging_path[kFaceSlotPathCapacity]{};
    uint8_t target_slot = 0;
};

enum class FaceSlotPathError : uint8_t {
    kOk,
    kNullArgument,
    kInvalidMountPath,
    kInvalidActiveSlot,
    kPathTooLong,
};

// If no valid active face exists, slot A is the first install target.
// Otherwise the target is always the slot opposite active_slot.
FaceSlotPathError resolve_face_slot_paths(
    const char* mount_path,
    bool has_active_face,
    uint8_t active_slot,
    FaceSlotPaths* output);

// Removes only non-resumable A.part/B.part files after a successful mount.
// Published A.wfs/B.wfs files and metadata are never touched.
enum class FaceStagingRecoveryError : uint8_t {
    kOk,
    kInvalidMountPath,
    kPathTooLong,
    kRemoveFailed,
};

FaceStagingRecoveryError recover_stale_face_staging_files(
    const char* mount_path);

enum class FacePackageStagerError : uint8_t {
    kOk,
    kInvalidState,
    kOpenFailed,
    kWriterInitFailed,
    kWriteFailed,
    kFinalizeFailed,
    kCloseFailed,
    kReopenFailed,
    kSourceInitFailed,
    kVerifyFailed,
    kRemoveFailed,
    kPublishFailed,
    kNullArgument,
};

using FacePackageVerifyCallback = bool (*)(
    const wfs::v1::PackageSource& source,
    void* context);

// Narrow port keeps the transaction coordinator independent of filesystem
// details and allows host tests to inject deterministic staging failures.
class FacePackageInstallPort {
public:
    virtual ~FacePackageInstallPort() = default;
    virtual FacePackageStagerError begin(
        const FaceSlotPaths& paths, uint64_t expected_length) = 0;
    virtual FacePackageStagerError write_chunk(
        uint64_t offset, const uint8_t* data, size_t length) = 0;
    virtual FacePackageStagerError verify_staged(
        FacePackageVerifyCallback verify, void* verify_context) = 0;
    virtual FacePackageStagerError publish_verified() = 0;
    virtual void abort() = 0;
    virtual bool is_receiving() const = 0;
    virtual bool is_verified() const = 0;
};

// Owns only the temporary staging descriptor. The caller serializes access.
// The verification callback is synchronous: it must finish consuming source and
// any derived non-owning views before returning. It must not retain PackageSource,
// PackageVerifyView, pointers into the source, or workspace-backed pointers.
// Verification runs against a read-only descriptor; publication occurs only
// after the callback succeeds. This class does not update NVS metadata.
class FacePackageStager final : public FacePackageInstallPort {
public:
    FacePackageStager();
    ~FacePackageStager() override;

    FacePackageStager(const FacePackageStager&) = delete;
    FacePackageStager& operator=(const FacePackageStager&) = delete;

    FacePackageStagerError begin(
        const FaceSlotPaths& paths,
        uint64_t expected_length) override;

    FacePackageStagerError write_chunk(
        uint64_t offset,
        const uint8_t* data,
        size_t length) override;

    FacePackageStagerError verify_staged(
        FacePackageVerifyCallback verify,
        void* verify_context) override;

    FacePackageStagerError publish_verified() override;

    // Convenience path for callers that do not need a separate VERIFY/APPLY
    // protocol boundary.
    FacePackageStagerError verify_and_publish(
        FacePackageVerifyCallback verify,
        void* verify_context);

    // Closes any open descriptor and removes only the .part file.
    void abort() override;

    bool is_receiving() const override;
    bool is_verified() const override;

private:
    FaceSlotPaths paths_{};
    wfs::v1::PosixFdPackageWriter writer_{};
    int write_fd_ = -1;
    bool receiving_ = false;
    bool verified_ = false;

    void close_write_descriptor();
};

const char* face_slot_path_error_name(FaceSlotPathError error);
const char* face_package_stager_error_name(FacePackageStagerError error);

}  // namespace watch::storage
