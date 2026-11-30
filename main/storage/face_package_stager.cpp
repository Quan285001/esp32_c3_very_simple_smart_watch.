#include "face_package_stager.h"

#include "wfs/wfs1_posix_package_source.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

namespace watch::storage {
namespace {

bool valid_mount_path(const char* path) {
    if (path == nullptr || path[0] != '/' || path[1] == '\0') return false;
    const size_t length = std::strlen(path);
    if (length >= kFaceSlotPathCapacity - 16U || path[length - 1U] == '/') {
        return false;
    }

    // Mount paths are configuration, not user input. Still reject ambiguous
    // separators and traversal components so generated slot paths stay inside
    // the intended volume namespace.
    size_t component_start = 1U;
    for (size_t i = 1U; i <= length; ++i) {
        if (i < length &&
            (path[i] == '\\' || path[i] == '\n' || path[i] == '\r')) {
            return false;
        }
        if (i == length || path[i] == '/') {
            const size_t component_length = i - component_start;
            if (component_length == 0U ||
                (component_length == 1U && path[component_start] == '.') ||
                (component_length == 2U && path[component_start] == '.' &&
                 path[component_start + 1U] == '.')) {
                return false;
            }
            component_start = i + 1U;
        }
    }
    return true;
}

bool format_path(char* output, const char* mount, const char* leaf) {
    const int count = std::snprintf(
        output, kFaceSlotPathCapacity, "%s/%s", mount, leaf);
    return count > 0 && static_cast<size_t>(count) < kFaceSlotPathCapacity;
}

bool remove_if_present(const char* path) {
    if (unlink(path) == 0) return true;
    return errno == ENOENT;
}

bool valid_slot_path(const char* path, bool allow_empty) {
    if (path == nullptr) return false;
    if (allow_empty && path[0] == '\0') return true;
    if (path[0] != '/') return false;
    for (size_t i = 0; i < kFaceSlotPathCapacity; ++i) {
        if (path[i] == '\0') return i > 1U;
        if (path[i] == '\\' || path[i] == '\n' || path[i] == '\r') {
            return false;
        }
    }
    return false;
}

bool has_expected_leaf(const char* path, const char* leaf) {
    const size_t path_length = std::strlen(path);
    const size_t leaf_length = std::strlen(leaf);
    return path_length > leaf_length &&
        path[path_length - leaf_length - 1U] == '/' &&
        std::memcmp(path + path_length - leaf_length, leaf, leaf_length) == 0;
}

bool same_parent_directory(const char* first, const char* second) {
    const char* first_separator = std::strrchr(first, '/');
    const char* second_separator = std::strrchr(second, '/');
    if (first_separator == nullptr || second_separator == nullptr) return false;
    const size_t first_parent_length =
        static_cast<size_t>(first_separator - first);
    const size_t second_parent_length =
        static_cast<size_t>(second_separator - second);
    return first_parent_length == second_parent_length &&
        std::memcmp(first, second, first_parent_length) == 0;
}

bool valid_resolved_paths(const FaceSlotPaths& paths) {
    if (paths.target_slot > 1U ||
        !valid_slot_path(paths.inactive_path, false) ||
        !valid_slot_path(paths.staging_path, false) ||
        !valid_slot_path(paths.active_path, true)) {
        return false;
    }

    const bool target_a = paths.target_slot == 0U;
    const char* inactive_leaf = target_a ? "A.wfs" : "B.wfs";
    const char* staging_leaf = target_a ? "A.part" : "B.part";
    const char* active_leaf = target_a ? "B.wfs" : "A.wfs";
    if (!has_expected_leaf(paths.inactive_path, inactive_leaf) ||
        !has_expected_leaf(paths.staging_path, staging_leaf) ||
        !same_parent_directory(paths.inactive_path, paths.staging_path)) {
        return false;
    }

    if (paths.active_path[0] != '\0' &&
        (!has_expected_leaf(paths.active_path, active_leaf) ||
         !same_parent_directory(paths.active_path, paths.inactive_path))) {
        return false;
    }
    return true;
}

}  // namespace

FaceSlotPathError resolve_face_slot_paths(
    const char* mount_path,
    bool has_active_face,
    uint8_t active_slot,
    FaceSlotPaths* output) {
    if (output == nullptr) return FaceSlotPathError::kNullArgument;
    *output = FaceSlotPaths{};
    if (!valid_mount_path(mount_path)) {
        return FaceSlotPathError::kInvalidMountPath;
    }
    if (has_active_face && active_slot > 1U) {
        return FaceSlotPathError::kInvalidActiveSlot;
    }

    const uint8_t target = has_active_face
        ? static_cast<uint8_t>(active_slot == 0U ? 1U : 0U)
        : 0U;
    const char* active_leaf = has_active_face
        ? (active_slot == 0U ? "A.wfs" : "B.wfs")
        : "";
    const char* target_leaf = target == 0U ? "A.wfs" : "B.wfs";
    const char* staging_leaf = target == 0U ? "A.part" : "B.part";

    if ((has_active_face &&
         !format_path(output->active_path, mount_path, active_leaf)) ||
        !format_path(output->inactive_path, mount_path, target_leaf) ||
        !format_path(output->staging_path, mount_path, staging_leaf)) {
        *output = FaceSlotPaths{};
        return FaceSlotPathError::kPathTooLong;
    }
    output->target_slot = target;
    return FaceSlotPathError::kOk;
}

FaceStagingRecoveryError recover_stale_face_staging_files(
    const char* mount_path) {
    if (!valid_mount_path(mount_path)) {
        return FaceStagingRecoveryError::kInvalidMountPath;
    }

    char path_a[kFaceSlotPathCapacity]{};
    char path_b[kFaceSlotPathCapacity]{};
    if (!format_path(path_a, mount_path, "A.part") ||
        !format_path(path_b, mount_path, "B.part")) {
        return FaceStagingRecoveryError::kPathTooLong;
    }

    // Transfers are deliberately non-resumable. A .part file left after reset
    // is never eligible for boot selection and can be safely discarded.
    if (!remove_if_present(path_a) || !remove_if_present(path_b)) {
        return FaceStagingRecoveryError::kRemoveFailed;
    }
    return FaceStagingRecoveryError::kOk;
}

FacePackageStager::FacePackageStager() = default;

FacePackageStager::~FacePackageStager() {
    abort();
}

FacePackageStagerError FacePackageStager::begin(
    const FaceSlotPaths& paths,
    uint64_t expected_length) {
    if (receiving_ || verified_ || write_fd_ >= 0) {
        return FacePackageStagerError::kInvalidState;
    }
    if (!valid_resolved_paths(paths)) {
        return FacePackageStagerError::kNullArgument;
    }
    if (!remove_if_present(paths.staging_path)) {
        return FacePackageStagerError::kRemoveFailed;
    }

    const int fd = open(paths.staging_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) return FacePackageStagerError::kOpenFailed;

    const wfs::v1::PosixPackageWriterError init_result =
        wfs::v1::init_posix_fd_package_writer(fd, expected_length, &writer_);
    if (init_result != wfs::v1::PosixPackageWriterError::kOk) {
        (void)close(fd);
        (void)unlink(paths.staging_path);
        return FacePackageStagerError::kWriterInitFailed;
    }

    paths_ = paths;
    write_fd_ = fd;
    receiving_ = true;
    verified_ = false;
    return FacePackageStagerError::kOk;
}

FacePackageStagerError FacePackageStager::write_chunk(
    uint64_t offset,
    const uint8_t* data,
    size_t length) {
    if (!receiving_ || write_fd_ < 0) {
        return FacePackageStagerError::kInvalidState;
    }
    const wfs::v1::PosixPackageWriterError result =
        wfs::v1::write_posix_package_chunk(&writer_, offset, data, length);
    if (result != wfs::v1::PosixPackageWriterError::kOk) {
        return FacePackageStagerError::kWriteFailed;
    }
    return FacePackageStagerError::kOk;
}

void FacePackageStager::close_write_descriptor() {
    if (write_fd_ >= 0) {
        (void)close(write_fd_);
        write_fd_ = -1;
    }
    receiving_ = false;
}

FacePackageStagerError FacePackageStager::verify_staged(
    FacePackageVerifyCallback verify,
    void* verify_context) {
    if (!receiving_ || write_fd_ < 0 || verify == nullptr) {
        return FacePackageStagerError::kInvalidState;
    }

    const wfs::v1::PosixPackageWriterError finalize_result =
        wfs::v1::finalize_posix_package_writer(&writer_);
    if (finalize_result != wfs::v1::PosixPackageWriterError::kOk) {
        abort();
        return FacePackageStagerError::kFinalizeFailed;
    }

    const int descriptor = write_fd_;
    write_fd_ = -1;
    receiving_ = false;
    if (close(descriptor) != 0) {
        abort();
        return FacePackageStagerError::kCloseFailed;
    }

    const int read_fd = open(paths_.staging_path, O_RDONLY);
    if (read_fd < 0) {
        abort();
        return FacePackageStagerError::kReopenFailed;
    }

    wfs::v1::PosixFdPackageSourceContext source_context{};
    wfs::v1::PackageSource source{};
    const wfs::v1::PosixFdSourceError source_result =
        wfs::v1::init_posix_fd_package_source(read_fd, &source_context, &source);
    if (source_result != wfs::v1::PosixFdSourceError::kOk) {
        (void)close(read_fd);
        abort();
        return FacePackageStagerError::kSourceInitFailed;
    }

    const bool verified = verify(source, verify_context);
    const int close_result = close(read_fd);
    if (!verified) {
        abort();
        return FacePackageStagerError::kVerifyFailed;
    }
    if (close_result != 0) {
        abort();
        return FacePackageStagerError::kCloseFailed;
    }

    writer_ = wfs::v1::PosixFdPackageWriter{};
    verified_ = true;
    return FacePackageStagerError::kOk;
}

FacePackageStagerError FacePackageStager::publish_verified() {
    if (!verified_ || receiving_ || write_fd_ >= 0) {
        return FacePackageStagerError::kInvalidState;
    }

    // The active slot is never this destination. Removing a stale inactive
    // image first avoids relying on replace-existing rename semantics in VFS.
    if (!remove_if_present(paths_.inactive_path)) {
        abort();
        return FacePackageStagerError::kRemoveFailed;
    }
    if (rename(paths_.staging_path, paths_.inactive_path) != 0) {
        abort();
        return FacePackageStagerError::kPublishFailed;
    }

    paths_ = FaceSlotPaths{};
    writer_ = wfs::v1::PosixFdPackageWriter{};
    verified_ = false;
    return FacePackageStagerError::kOk;
}

FacePackageStagerError FacePackageStager::verify_and_publish(
    FacePackageVerifyCallback verify,
    void* verify_context) {
    const FacePackageStagerError verify_result =
        verify_staged(verify, verify_context);
    if (verify_result != FacePackageStagerError::kOk) return verify_result;
    return publish_verified();
}

void FacePackageStager::abort() {
    close_write_descriptor();
    if (paths_.staging_path[0] != '\0') {
        (void)unlink(paths_.staging_path);
    }
    paths_ = FaceSlotPaths{};
    writer_ = wfs::v1::PosixFdPackageWriter{};
    verified_ = false;
}

bool FacePackageStager::is_receiving() const {
    return receiving_;
}

bool FacePackageStager::is_verified() const {
    return verified_;
}

const char* face_slot_path_error_name(FaceSlotPathError error) {
    switch (error) {
        case FaceSlotPathError::kOk: return "ok";
        case FaceSlotPathError::kNullArgument: return "null_argument";
        case FaceSlotPathError::kInvalidMountPath: return "invalid_mount_path";
        case FaceSlotPathError::kInvalidActiveSlot: return "invalid_active_slot";
        case FaceSlotPathError::kPathTooLong: return "path_too_long";
    }
    return "unknown";
}

const char* face_package_stager_error_name(FacePackageStagerError error) {
    switch (error) {
        case FacePackageStagerError::kOk: return "ok";
        case FacePackageStagerError::kInvalidState: return "invalid_state";
        case FacePackageStagerError::kOpenFailed: return "open_failed";
        case FacePackageStagerError::kWriterInitFailed: return "writer_init_failed";
        case FacePackageStagerError::kWriteFailed: return "write_failed";
        case FacePackageStagerError::kFinalizeFailed: return "finalize_failed";
        case FacePackageStagerError::kCloseFailed: return "close_failed";
        case FacePackageStagerError::kReopenFailed: return "reopen_failed";
        case FacePackageStagerError::kSourceInitFailed: return "source_init_failed";
        case FacePackageStagerError::kVerifyFailed: return "verify_failed";
        case FacePackageStagerError::kRemoveFailed: return "remove_failed";
        case FacePackageStagerError::kPublishFailed: return "publish_failed";
        case FacePackageStagerError::kNullArgument: return "null_argument";
    }
    return "unknown";
}

}  // namespace watch::storage
