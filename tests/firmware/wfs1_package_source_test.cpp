#include "wfs1_package_source.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>

using namespace watch::wfs::v1;

namespace {

struct MemorySource {
    const uint8_t* bytes = nullptr;
    size_t length = 0;
    bool fail_reads = false;
    size_t calls = 0;
};

bool memory_read_at(void* context, uint64_t offset, uint8_t* destination, size_t length) {
    auto* memory = static_cast<MemorySource*>(context);
    ++memory->calls;
    if (memory->fail_reads || memory->bytes == nullptr ||
        offset > memory->length ||
        static_cast<uint64_t>(length) > memory->length - offset) {
        return false;
    }
    std::memcpy(destination, memory->bytes + static_cast<size_t>(offset), length);
    return true;
}

void test_exact_read_and_end_boundary() {
    const uint8_t input[] = {0, 1, 2, 3, 4, 5};
    MemorySource memory{input, sizeof(input)};
    PackageSource source{sizeof(input), memory_read_at, &memory};
    uint8_t output[3]{};

    assert(read_package_source(source, 2, output, sizeof(output)) ==
           PackageSourceError::kOk);
    assert(output[0] == 2 && output[1] == 3 && output[2] == 4);
    assert(read_package_source(source, sizeof(input), nullptr, 0) ==
           PackageSourceError::kOk);
    assert(memory.calls == 1);
}

void test_rejects_out_of_range_without_callback() {
    const uint8_t input[] = {1, 2, 3};
    MemorySource memory{input, sizeof(input)};
    PackageSource source{sizeof(input), memory_read_at, &memory};
    uint8_t output[2]{};

    assert(read_package_source(source, 2, output, sizeof(output)) ==
           PackageSourceError::kOutOfRange);
    assert(read_package_source(source, UINT64_MAX, output, 1) ==
           PackageSourceError::kOutOfRange);
    assert(memory.calls == 0);
}

void test_null_destination_and_missing_reader() {
    PackageSource source{10, nullptr, nullptr};
    assert(read_package_source(source, 0, nullptr, 1) ==
           PackageSourceError::kNullDestination);
    uint8_t output = 0;
    assert(read_package_source(source, 0, &output, 1) ==
           PackageSourceError::kReadUnavailable);
}

void test_propagates_storage_read_failure() {
    const uint8_t input[] = {7, 8, 9};
    MemorySource memory{input, sizeof(input), true};
    PackageSource source{sizeof(input), memory_read_at, &memory};
    uint8_t output = 0;
    assert(read_package_source(source, 1, &output, 1) ==
           PackageSourceError::kReadFailure);
    assert(memory.calls == 1);
}

}  // namespace

int main() {
    test_exact_read_and_end_boundary();
    test_rejects_out_of_range_without_callback();
    test_null_destination_and_missing_reader();
    test_propagates_storage_read_failure();
    std::cout << "WFS1 package source tests: PASS (exact reads, bounds, overflow, failures)\n";
    return 0;
}
