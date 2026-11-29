#include "wfs1_posix_package_source.h"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <limits>
#include <unistd.h>

using namespace watch::wfs::v1;

namespace {

void test_regular_file_source_reads_exact_ranges() {
    static constexpr uint8_t expected[] = {
        0x57, 0x46, 0x53, 0x31, 0x10, 0x20, 0x30, 0x40,
        0x50, 0x60, 0x70, 0x80, 0x90, 0xa0, 0xb0, 0xc0
    };
    FILE* file = std::tmpfile();
    assert(file != nullptr);
    assert(std::fwrite(expected, 1, sizeof(expected), file) == sizeof(expected));
    assert(std::fflush(file) == 0);

    PosixFdPackageSourceContext context{};
    PackageSource source{};
    assert(init_posix_fd_package_source(
               fileno(file), &context, &source) == PosixFdSourceError::kOk);
    assert(source.length == sizeof(expected));

    assert(lseek(fileno(file), 1, SEEK_SET) == 1);
    uint8_t actual[5]{};
    assert(read_package_source(source, 3, actual, sizeof(actual)) ==
           PackageSourceError::kOk);
    assert(std::memcmp(actual, expected + 3, sizeof(actual)) == 0);
    assert(lseek(fileno(file), 0, SEEK_CUR) == 1);  // pread preserves file position.

    uint8_t tail[4]{};
    assert(read_package_source(
               source, sizeof(expected) - sizeof(tail), tail, sizeof(tail)) ==
           PackageSourceError::kOk);
    assert(std::memcmp(tail, expected + sizeof(expected) - sizeof(tail),
                       sizeof(tail)) == 0);
    std::fclose(file);
}

void test_rejects_invalid_descriptor_and_arguments() {
    PosixFdPackageSourceContext context{};
    PackageSource source{};
    assert(init_posix_fd_package_source(
               -1, &context, &source) ==
           PosixFdSourceError::kInvalidDescriptor);
    assert(init_posix_fd_package_source(
               0, nullptr, &source) == PosixFdSourceError::kNullArgument);
    assert(init_posix_fd_package_source(
               0, &context, nullptr) == PosixFdSourceError::kNullArgument);
    assert(source.read_at == nullptr);
}

void test_short_read_fails_closed() {
    static constexpr uint8_t expected[] = {1, 2, 3, 4, 5, 6};
    FILE* file = std::tmpfile();
    assert(file != nullptr);
    assert(std::fwrite(expected, 1, sizeof(expected), file) == sizeof(expected));
    assert(std::fflush(file) == 0);

    PosixFdPackageSourceContext context{};
    PackageSource source{};
    assert(init_posix_fd_package_source(
               fileno(file), &context, &source) == PosixFdSourceError::kOk);
    assert(ftruncate(fileno(file), 2) == 0);

    uint8_t output[4]{};
    assert(read_package_source(source, 2, output, sizeof(output)) ==
           PackageSourceError::kReadFailure);
    std::fclose(file);
}

void test_rejects_offsets_not_representable_by_off_t() {
    FILE* file = std::tmpfile();
    assert(file != nullptr);
    PosixFdPackageSourceContext context{};
    PackageSource source{};
    assert(init_posix_fd_package_source(
               fileno(file), &context, &source) == PosixFdSourceError::kOk);

    source.length = UINT64_MAX;
    const uint64_t too_large =
        static_cast<uint64_t>(std::numeric_limits<off_t>::max()) + 1U;
    uint8_t output = 0;
    assert(read_package_source(source, too_large, &output, 1) ==
           PackageSourceError::kReadFailure);
    std::fclose(file);
}

}  // namespace

int main() {
    test_regular_file_source_reads_exact_ranges();
    test_rejects_invalid_descriptor_and_arguments();
    test_short_read_fails_closed();
    test_rejects_offsets_not_representable_by_off_t();
    std::cout << "WFS1 POSIX file source tests: PASS (stat, exact reads, short reads, offset bounds)\n";
    return 0;
}
