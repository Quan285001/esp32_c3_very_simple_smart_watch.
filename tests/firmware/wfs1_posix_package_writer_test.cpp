#include "wfs1_posix_package_writer.h"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <limits>
#include <sys/stat.h>
#include <unistd.h>

using namespace watch::wfs::v1;

namespace {

int make_temp_file() {
    char path[] = "/tmp/wfs-writer-XXXXXX";
    const int fd = mkstemp(path);
    assert(fd >= 0);
    assert(unlink(path) == 0);
    return fd;
}

void test_sequential_chunks_and_finalize() {
    static constexpr uint8_t expected[] = {'W', 'F', 'S', '1', 1, 2, 3, 4};
    const int fd = make_temp_file();
    PosixFdPackageWriter writer{};
    assert(init_posix_fd_package_writer(
               fd, sizeof(expected), &writer) == PosixPackageWriterError::kOk);

    assert(lseek(fd, 1, SEEK_SET) == 1);
    assert(write_posix_package_chunk(&writer, 0, expected, 3) ==
           PosixPackageWriterError::kOk);
    assert(lseek(fd, 0, SEEK_CUR) == 1);
    assert(write_posix_package_chunk(&writer, 3, expected + 3, 2) ==
           PosixPackageWriterError::kOk);
    assert(write_posix_package_chunk(&writer, 5, expected + 5, 3) ==
           PosixPackageWriterError::kOk);
    assert(writer.next_offset == sizeof(expected));
    assert(finalize_posix_package_writer(&writer) == PosixPackageWriterError::kOk);
    assert(writer.finalized);
    assert(finalize_posix_package_writer(&writer) ==
           PosixPackageWriterError::kAlreadyFinalized);

    struct stat info {};
    assert(fstat(fd, &info) == 0);
    assert(static_cast<size_t>(info.st_size) == sizeof(expected));
    uint8_t actual[sizeof(expected)]{};
    assert(pread(fd, actual, sizeof(actual), 0) ==
           static_cast<ssize_t>(sizeof(actual)));
    assert(std::memcmp(actual, expected, sizeof(actual)) == 0);
    close(fd);
}

void test_rejects_bad_offsets_and_chunk_lengths_without_advancing() {
    const int fd = make_temp_file();
    PosixFdPackageWriter writer{};
    assert(init_posix_fd_package_writer(fd, 4, &writer) ==
           PosixPackageWriterError::kOk);
    static constexpr uint8_t bytes[] = {1, 2, 3, 4, 5};

    assert(write_posix_package_chunk(&writer, 1, bytes, 1) ==
           PosixPackageWriterError::kUnexpectedOffset);
    assert(write_posix_package_chunk(&writer, 0, bytes, 5) ==
           PosixPackageWriterError::kTooMuchData);
    assert(write_posix_package_chunk(&writer, 0, nullptr, 1) ==
           PosixPackageWriterError::kNullData);
    assert(write_posix_package_chunk(&writer, 0, bytes, 0) ==
           PosixPackageWriterError::kZeroLengthChunk);
    assert(writer.next_offset == 0);

    assert(write_posix_package_chunk(&writer, 0, bytes, 4) ==
           PosixPackageWriterError::kOk);
    assert(finalize_posix_package_writer(&writer) == PosixPackageWriterError::kOk);
    close(fd);
}

void test_incomplete_finalize_can_be_completed() {
    const int fd = make_temp_file();
    PosixFdPackageWriter writer{};
    assert(init_posix_fd_package_writer(fd, 4, &writer) ==
           PosixPackageWriterError::kOk);
    static constexpr uint8_t bytes[] = {10, 11, 12, 13};

    assert(write_posix_package_chunk(&writer, 0, bytes, 2) ==
           PosixPackageWriterError::kOk);
    assert(finalize_posix_package_writer(&writer) ==
           PosixPackageWriterError::kIncomplete);
    assert(writer.active && !writer.failed);
    assert(write_posix_package_chunk(&writer, 2, bytes + 2, 2) ==
           PosixPackageWriterError::kOk);
    assert(finalize_posix_package_writer(&writer) == PosixPackageWriterError::kOk);
    close(fd);
}

void test_rejects_invalid_files_and_lengths() {
    PosixFdPackageWriter writer{};
    assert(init_posix_fd_package_writer(-1, 4, &writer) ==
           PosixPackageWriterError::kInvalidDescriptor);
    assert(init_posix_fd_package_writer(0, 0, &writer) ==
           PosixPackageWriterError::kInvalidExpectedLength);

    const uint64_t max_size =
        static_cast<uint64_t>(std::numeric_limits<off_t>::max()) + 1U;
    assert(init_posix_fd_package_writer(0, max_size + 1U, &writer) ==
           PosixPackageWriterError::kInvalidExpectedLength);

    int pipe_fds[2]{};
    assert(pipe(pipe_fds) == 0);
    assert(init_posix_fd_package_writer(
               pipe_fds[1], 4, &writer) ==
           PosixPackageWriterError::kNotRegularFile);
    close(pipe_fds[0]);
    close(pipe_fds[1]);

    const int nonempty = make_temp_file();
    static constexpr uint8_t one = 1;
    assert(write(nonempty, &one, 1) == 1);
    assert(init_posix_fd_package_writer(
               nonempty, 4, &writer) ==
           PosixPackageWriterError::kFileNotEmpty);
    close(nonempty);
}

void test_rejects_read_only_descriptor() {
    char path[] = "/tmp/wfs-readonly-XXXXXX";
    const int writable = mkstemp(path);
    assert(writable >= 0);
    close(writable);
    const int readonly = open(path, O_RDONLY);
    assert(readonly >= 0);
    unlink(path);

    PosixFdPackageWriter writer{};
    assert(init_posix_fd_package_writer(
               readonly, 4, &writer) == PosixPackageWriterError::kNotWritable);
    close(readonly);
}

void test_rejects_append_mode_descriptor() {
    char path[] = "/tmp/wfs-append-XXXXXX";
    const int base = mkstemp(path);
    assert(base >= 0);
    close(base);
    const int append_fd = open(path, O_WRONLY | O_APPEND);
    assert(append_fd >= 0);
    unlink(path);

    PosixFdPackageWriter writer{};
    assert(init_posix_fd_package_writer(
               append_fd, 4, &writer) ==
           PosixPackageWriterError::kAppendModeUnsupported);
    assert(!writer.active);
    close(append_fd);
}

void test_io_failures_poison_writer() {
    const int fd = make_temp_file();
    PosixFdPackageWriter writer{};
    assert(init_posix_fd_package_writer(fd, 2, &writer) ==
           PosixPackageWriterError::kOk);
    close(fd);
    static constexpr uint8_t bytes[] = {1, 2};
    assert(write_posix_package_chunk(&writer, 0, bytes, sizeof(bytes)) ==
           PosixPackageWriterError::kWriteFailure);
    assert(writer.failed && !writer.active);
    assert(finalize_posix_package_writer(&writer) ==
           PosixPackageWriterError::kPreviousFailure);
}

void test_sync_failure_poison_writer() {
    const int fd = make_temp_file();
    PosixFdPackageWriter writer{};
    assert(init_posix_fd_package_writer(fd, 1, &writer) ==
           PosixPackageWriterError::kOk);
    static constexpr uint8_t byte = 0x5a;
    assert(write_posix_package_chunk(&writer, 0, &byte, 1) ==
           PosixPackageWriterError::kOk);
    close(fd);
    assert(finalize_posix_package_writer(&writer) ==
           PosixPackageWriterError::kSyncFailure);
    assert(writer.failed && !writer.active);
}

}  // namespace

int main() {
    test_sequential_chunks_and_finalize();
    test_rejects_bad_offsets_and_chunk_lengths_without_advancing();
    test_incomplete_finalize_can_be_completed();
    test_rejects_invalid_files_and_lengths();
    test_rejects_read_only_descriptor();
    test_rejects_append_mode_descriptor();
    test_io_failures_poison_writer();
    test_sync_failure_poison_writer();
    std::cout << "WFS1 POSIX package writer tests: PASS (sequential chunks, bounds, fsync, failures)\n";
    return 0;
}
