#pragma once

#include <cstddef>
#include <cstdint>

namespace watch::wfs::v1 {

struct PosixFdPackageWriter {
    int fd = -1;
    uint64_t expected_length = 0;
    uint64_t next_offset = 0;
    bool active = false;
    bool failed = false;
    bool finalized = false;
};

enum class PosixPackageWriterError : uint8_t {
    kOk = 0,
    kNullWriter,
    kInvalidDescriptor,
    kInvalidExpectedLength,
    kNotRegularFile,
    kDescriptorFlagsFailure,
    kNotWritable,
    kAppendModeUnsupported,
    kFileNotEmpty,
    kNullData,
    kZeroLengthChunk,
    kUnexpectedOffset,
    kTooMuchData,
    kWriteFailure,
    kInvalidState,
    kIncomplete,
    kSyncFailure,
    kStatFailure,
    kSizeMismatch,
    kPreviousFailure,
    kAlreadyFinalized,
};

// Wraps an already-open, empty, writable regular VFS file. The caller opens
// the staging path with O_TRUNC and owns/closes the descriptor.
//
// Chunks must be appended contiguously. A successful write means every byte
// was accepted by pwrite(); it is not a power-loss durability guarantee.
// finalize() performs fsync() and verifies the final file size. The caller
// must not ACK a chunk until write_posix_package_chunk() returns kOk.
PosixPackageWriterError init_posix_fd_package_writer(
    int fd,
    uint64_t expected_length,
    PosixFdPackageWriter* writer);

PosixPackageWriterError write_posix_package_chunk(
    PosixFdPackageWriter* writer,
    uint64_t offset,
    const uint8_t* data,
    size_t length);

PosixPackageWriterError finalize_posix_package_writer(
    PosixFdPackageWriter* writer);

const char* posix_package_writer_error_name(PosixPackageWriterError error);

}  // namespace watch::wfs::v1
