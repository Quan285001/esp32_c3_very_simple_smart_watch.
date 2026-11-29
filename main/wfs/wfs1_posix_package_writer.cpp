#include "wfs1_posix_package_writer.h"

#include <cerrno>
#include <fcntl.h>
#include <limits>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

namespace watch::wfs::v1 {

PosixPackageWriterError init_posix_fd_package_writer(
    int fd,
    uint64_t expected_length,
    PosixFdPackageWriter* writer) {
    if (writer == nullptr) return PosixPackageWriterError::kNullWriter;
    *writer = PosixFdPackageWriter{};
    if (fd < 0) return PosixPackageWriterError::kInvalidDescriptor;

    const uint64_t max_file_size =
        static_cast<uint64_t>(std::numeric_limits<off_t>::max()) + 1U;
    if (expected_length == 0 || expected_length > max_file_size) {
        return PosixPackageWriterError::kInvalidExpectedLength;
    }

    struct stat info {};
    if (fstat(fd, &info) != 0) return PosixPackageWriterError::kStatFailure;
    if (!S_ISREG(info.st_mode)) return PosixPackageWriterError::kNotRegularFile;
    if (info.st_size < 0) return PosixPackageWriterError::kStatFailure;
    if (info.st_size != 0) return PosixPackageWriterError::kFileNotEmpty;

    const int flags = fcntl(fd, F_GETFL);
    if (flags < 0) return PosixPackageWriterError::kDescriptorFlagsFailure;
    if ((flags & O_ACCMODE) == O_RDONLY) {
        return PosixPackageWriterError::kNotWritable;
    }
    // pwrite() must honor the caller-supplied contiguous offset. Descriptors
    // opened with O_APPEND can override positional-write semantics on some
    // POSIX implementations, so reject them rather than risk corrupt offsets.
    if ((flags & O_APPEND) != 0) {
        return PosixPackageWriterError::kAppendModeUnsupported;
    }

    writer->fd = fd;
    writer->expected_length = expected_length;
    writer->next_offset = 0;
    writer->active = true;
    return PosixPackageWriterError::kOk;
}

PosixPackageWriterError write_posix_package_chunk(
    PosixFdPackageWriter* writer,
    uint64_t offset,
    const uint8_t* data,
    size_t length) {
    if (writer == nullptr) return PosixPackageWriterError::kNullWriter;
    if (writer->finalized) return PosixPackageWriterError::kAlreadyFinalized;
    if (!writer->active || writer->failed) {
        return writer->failed ? PosixPackageWriterError::kPreviousFailure
                              : PosixPackageWriterError::kInvalidState;
    }
    if (length == 0) return PosixPackageWriterError::kZeroLengthChunk;
    if (data == nullptr) return PosixPackageWriterError::kNullData;
    if (offset != writer->next_offset) {
        return PosixPackageWriterError::kUnexpectedOffset;
    }
    if (offset > writer->expected_length ||
        static_cast<uint64_t>(length) > writer->expected_length - offset) {
        return PosixPackageWriterError::kTooMuchData;
    }

    size_t completed = 0;
    while (completed < length) {
        const uint64_t write_offset = offset + completed;
        const ssize_t count = pwrite(
            writer->fd, data + completed, length - completed,
            static_cast<off_t>(write_offset));
        if (count < 0) {
            if (errno == EINTR) continue;
            writer->failed = true;
            writer->active = false;
            return PosixPackageWriterError::kWriteFailure;
        }
        if (count == 0) {
            writer->failed = true;
            writer->active = false;
            return PosixPackageWriterError::kWriteFailure;
        }
        completed += static_cast<size_t>(count);
    }

    writer->next_offset += length;
    return PosixPackageWriterError::kOk;
}

PosixPackageWriterError finalize_posix_package_writer(
    PosixFdPackageWriter* writer) {
    if (writer == nullptr) return PosixPackageWriterError::kNullWriter;
    if (writer->finalized) return PosixPackageWriterError::kAlreadyFinalized;
    if (writer->failed) return PosixPackageWriterError::kPreviousFailure;
    if (!writer->active) return PosixPackageWriterError::kInvalidState;
    if (writer->next_offset != writer->expected_length) {
        return PosixPackageWriterError::kIncomplete;
    }

    if (fsync(writer->fd) != 0) {
        writer->failed = true;
        writer->active = false;
        return PosixPackageWriterError::kSyncFailure;
    }

    struct stat info {};
    if (fstat(writer->fd, &info) != 0) {
        writer->failed = true;
        writer->active = false;
        return PosixPackageWriterError::kStatFailure;
    }
    if (info.st_size < 0 ||
        static_cast<uint64_t>(info.st_size) != writer->expected_length) {
        writer->failed = true;
        writer->active = false;
        return PosixPackageWriterError::kSizeMismatch;
    }

    writer->active = false;
    writer->finalized = true;
    return PosixPackageWriterError::kOk;
}

const char* posix_package_writer_error_name(PosixPackageWriterError error) {
    switch (error) {
        case PosixPackageWriterError::kOk: return "ok";
        case PosixPackageWriterError::kNullWriter: return "null_writer";
        case PosixPackageWriterError::kInvalidDescriptor: return "invalid_descriptor";
        case PosixPackageWriterError::kInvalidExpectedLength: return "invalid_expected_length";
        case PosixPackageWriterError::kNotRegularFile: return "not_regular_file";
        case PosixPackageWriterError::kDescriptorFlagsFailure: return "descriptor_flags_failure";
        case PosixPackageWriterError::kNotWritable: return "not_writable";
        case PosixPackageWriterError::kAppendModeUnsupported: return "append_mode_unsupported";
        case PosixPackageWriterError::kFileNotEmpty: return "file_not_empty";
        case PosixPackageWriterError::kNullData: return "null_data";
        case PosixPackageWriterError::kZeroLengthChunk: return "zero_length_chunk";
        case PosixPackageWriterError::kUnexpectedOffset: return "unexpected_offset";
        case PosixPackageWriterError::kTooMuchData: return "too_much_data";
        case PosixPackageWriterError::kWriteFailure: return "write_failure";
        case PosixPackageWriterError::kInvalidState: return "invalid_state";
        case PosixPackageWriterError::kIncomplete: return "incomplete";
        case PosixPackageWriterError::kSyncFailure: return "sync_failure";
        case PosixPackageWriterError::kStatFailure: return "stat_failure";
        case PosixPackageWriterError::kSizeMismatch: return "size_mismatch";
        case PosixPackageWriterError::kPreviousFailure: return "previous_failure";
        case PosixPackageWriterError::kAlreadyFinalized: return "already_finalized";
    }
    return "unknown";
}

}  // namespace watch::wfs::v1
