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
    if (offset > static_cast<uint64_t>(std::numeric_limits<off_t>::max())) {
        return false;
    }
    if (length == 0) return true;

    // The verifier owns this descriptor exclusively during validation because
    // lseek()+read() share the descriptor's current file position.
    if (lseek(context->fd, static_cast<off_t>(offset), SEEK_SET) < 0) {
        return false;
    }

    size_t completed = 0;
    while (completed < length) {
        const ssize_t count = read(
            context->fd, destination + completed, length - completed);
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
