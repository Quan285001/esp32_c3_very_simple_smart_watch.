#pragma once

#include "wfs1_package_source.h"

namespace watch::wfs::v1 {

struct PosixFdPackageSourceContext {
    int fd = -1;
};

enum class PosixFdSourceError : uint8_t {
    kOk = 0,
    kNullArgument,
    kInvalidDescriptor,
    kStatFailure,
    kNotRegularFile,
    kInvalidFileSize,
};

// Wraps an already-open regular VFS file descriptor (including a LittleFS
// VFS file) as a random-access PackageSource. Does not take ownership of fd.
// The context and descriptor must remain alive/open while the source is used.
// No other task may read/write through this fd, and no writer may modify the
// backing file until the returned PackageVerifyView is no longer used.
PosixFdSourceError init_posix_fd_package_source(
    int fd,
    PosixFdPackageSourceContext* context,
    PackageSource* output);

const char* posix_fd_source_error_name(PosixFdSourceError error);

}  // namespace watch::wfs::v1
