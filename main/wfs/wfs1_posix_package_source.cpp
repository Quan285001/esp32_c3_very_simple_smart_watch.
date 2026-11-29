#include "wfs1_posix_package_source.h"

#include <cerrno>
#include <limits>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

namespace watch::wfs::v1 {
namespace {

bool posix_fd_read_at(
    void* opaque,
    uint64_t offset,
    uint8_t* destination,
    size_t length) {
    auto* context = static_cast<PosixFdPackageSourceContext*>(opaque);
    if (context == nullptr || context->fd < 0 ||
        (length != 0 && destination == nullptr)) {
        return false;
    }
    const uint64_t max_offset =
        static_cast<uint64_t>(std::numeric_limits<off_t>::max());
    if (offset > max_offset ||
        (length != 0 &&
         static_cast<uint64_t>(length - 1U) > max_offset - offset)) {
        return false;
    }
    if (length == 0) return true;

    // pread() preserves the descriptor's shared file position. The LittleFS
    // VFS implements pread and serializes its internal file operations.
    size_t completed = 0;
    while (completed < length) {
        const ssize_t count = pread(
            context->fd, destination + completed, length - completed,
            static_cast<off_t>(offset + completed));
        if (count < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (count == 0) return false;  // Unexpected EOF / short read.
        completed += static_cast<size_t>(count);
    }
    return true;
}

}  // namespace

PosixFdSourceError init_posix_fd_package_source(
    int fd,
    PosixFdPackageSourceContext* context,
    PackageSource* output) {
    if (context == nullptr || output == nullptr) {
        return PosixFdSourceError::kNullArgument;
    }
    *output = PackageSource{};
    if (fd < 0) return PosixFdSourceError::kInvalidDescriptor;

    struct stat info {};
    if (fstat(fd, &info) != 0) return PosixFdSourceError::kStatFailure;
    if (!S_ISREG(info.st_mode)) return PosixFdSourceError::kNotRegularFile;
    if (info.st_size < 0) return PosixFdSourceError::kInvalidFileSize;

    context->fd = fd;
    output->length = static_cast<uint64_t>(info.st_size);
    output->read_at = posix_fd_read_at;
    output->context = context;
    return PosixFdSourceError::kOk;
}

const char* posix_fd_source_error_name(PosixFdSourceError error) {
    switch (error) {
        case PosixFdSourceError::kOk: return "ok";
        case PosixFdSourceError::kNullArgument: return "null_argument";
        case PosixFdSourceError::kInvalidDescriptor: return "invalid_descriptor";
        case PosixFdSourceError::kStatFailure: return "stat_failure";
        case PosixFdSourceError::kNotRegularFile: return "not_regular_file";
        case PosixFdSourceError::kInvalidFileSize: return "invalid_file_size";
    }
    return "unknown";
}

}  // namespace watch::wfs::v1
