#include "wfs1_package_source.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <openssl/evp.h>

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

PackageRangeHashError openssl_sha256_range(
    const PackageSource& source,
    uint64_t offset,
    size_t length,
    uint8_t digest[32],
    uint8_t* scratch,
    size_t scratch_capacity,
    void*) {
    if (offset > source.length ||
        static_cast<uint64_t>(length) > source.length - offset) {
        return PackageRangeHashError::kInvalidRange;
    }
    if (length != 0 && (scratch == nullptr || scratch_capacity == 0)) {
        return PackageRangeHashError::kScratchTooSmall;
    }
    if (digest == nullptr) return PackageRangeHashError::kHashFailure;
    EVP_MD_CTX* context = EVP_MD_CTX_new();
    if (context == nullptr) return PackageRangeHashError::kHashFailure;
    bool ok = EVP_DigestInit_ex(context, EVP_sha256(), nullptr) == 1;
    size_t processed = 0;
    while (ok && processed < length) {
        const size_t chunk = (length - processed < scratch_capacity)
                                 ? length - processed
                                 : scratch_capacity;
        if (read_package_source(source, offset + processed, scratch, chunk) !=
            PackageSourceError::kOk) {
            ok = false;
            break;
        }
        ok = EVP_DigestUpdate(context, scratch, chunk) == 1;
        processed += chunk;
    }
    unsigned int digest_length = 0;
    ok = ok && EVP_DigestFinal_ex(context, digest, &digest_length) == 1 &&
         digest_length == 32;
    EVP_MD_CTX_free(context);
    return ok ? PackageRangeHashError::kOk : PackageRangeHashError::kReadFailure;
}

void test_incremental_sha256_range_contract() {
    static constexpr uint8_t input[] = {'x', 'a', 'b', 'c', 'y'};
    static constexpr uint8_t expected_abc[32] = {
        0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea,
        0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
        0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c,
        0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad,
    };
    MemorySource memory{input, sizeof(input)};
    PackageSource source{sizeof(input), memory_read_at, &memory};
    uint8_t scratch[2]{};
    uint8_t digest[32]{};

    assert(openssl_sha256_range(source, 1, 3, digest, scratch,
                                sizeof(scratch), nullptr) == PackageRangeHashError::kOk);
    assert(std::memcmp(digest, expected_abc, sizeof(digest)) == 0);
    assert(memory.calls == 2);

    assert(openssl_sha256_range(source, 4, 3, digest, scratch,
                                 sizeof(scratch), nullptr) ==
           PackageRangeHashError::kInvalidRange);
    assert(openssl_sha256_range(source, 1, 3, digest, nullptr, 0, nullptr) ==
           PackageRangeHashError::kScratchTooSmall);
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
    test_incremental_sha256_range_contract();
    test_rejects_out_of_range_without_callback();
    test_null_destination_and_missing_reader();
    test_propagates_storage_read_failure();
    std::cout << "WFS1 package source tests: PASS (exact reads, bounds, failures, chunked SHA-256 range)\n";
    return 0;
}
