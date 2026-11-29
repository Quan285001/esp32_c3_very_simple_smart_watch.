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
// pread() does not change the shared file position, so concurrent readers are
// supported. No writer may modify the backing file while a returned view is used.
PosixFdSourceError init_posix_fd_package_source(
    int fd,
    PosixFdPackageSourceContext* context,
    PackageSource* output);

const char* posix_fd_source_error_name(PosixFdSourceError error);

}  // namespace watch::wfs::v1
