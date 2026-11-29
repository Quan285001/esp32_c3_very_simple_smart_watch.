#include "wfs1_espidf_sha256.h"

#include "mbedtls/sha256.h"

#include <cstring>

namespace watch::wfs::v1 {

bool espidf_sha256(
    const uint8_t* data,
    size_t length,
    uint8_t output[32],
    void* context) {
    (void)context;
    if (data == nullptr || output == nullptr) return false;
    return mbedtls_sha256(data, length, output, 0) == 0;
}

PackageRangeHashError espidf_sha256_range(
    const PackageSource& source,
    uint64_t offset,
    size_t length,
    uint8_t digest[32],
    uint8_t* scratch,
    size_t scratch_capacity,
    void* context) {
    (void)context;
    if (offset > source.length ||
        static_cast<uint64_t>(length) > source.length - offset) {
        return PackageRangeHashError::kInvalidRange;
    }
    if (length != 0 && (scratch == nullptr || scratch_capacity == 0)) {
        return PackageRangeHashError::kScratchTooSmall;
    }
    if (digest == nullptr) return PackageRangeHashError::kHashFailure;

    mbedtls_sha256_context hash_context;
    mbedtls_sha256_init(&hash_context);
    bool ok = mbedtls_sha256_starts(&hash_context, 0) == 0;
    size_t processed = 0;

    while (ok && processed < length) {
        const size_t remaining = length - processed;
        const size_t chunk = remaining < scratch_capacity
                                 ? remaining
                                 : scratch_capacity;
        if (read_package_source(
                source, offset + processed, scratch, chunk) !=
            PackageSourceError::kOk) {
            mbedtls_sha256_free(&hash_context);
            return PackageRangeHashError::kReadFailure;
        }
        if (mbedtls_sha256_update(&hash_context, scratch, chunk) != 0) {
            ok = false;
            break;
        }
        processed += chunk;
    }

    if (ok) {
        ok = mbedtls_sha256_finish(&hash_context, digest) == 0;
    }
    mbedtls_sha256_free(&hash_context);
    return ok ? PackageRangeHashError::kOk : PackageRangeHashError::kHashFailure;
}

bool espidf_sha256_known_answer_test() {
    static constexpr uint8_t kExpectedAbcDigest[32] = {
        0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea,
        0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
        0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c,
        0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad,
    };
    static constexpr uint8_t kInput[] = {'a', 'b', 'c'};
    uint8_t digest[sizeof(kExpectedAbcDigest)]{};
    if (!espidf_sha256(kInput, sizeof(kInput), digest, nullptr) ||
        std::memcmp(digest, kExpectedAbcDigest, sizeof(digest)) != 0) {
        return false;
    }

    struct StaticAbcSource {
        static bool read(
            void*,
            uint64_t offset,
            uint8_t* destination,
            size_t length) {
            static constexpr uint8_t kBytes[] = {'a', 'b', 'c'};
            if (offset > sizeof(kBytes) ||
                static_cast<uint64_t>(length) > sizeof(kBytes) - offset) {
                return false;
            }
            std::memcpy(destination, kBytes + offset, length);
            return true;
        }
    };

    const PackageSource source{
        sizeof(kInput), StaticAbcSource::read, nullptr};
    uint8_t one_byte_scratch[1]{};
    return espidf_sha256_range(
               source, 0, sizeof(kInput), digest, one_byte_scratch,
               sizeof(one_byte_scratch), nullptr) == PackageRangeHashError::kOk &&
           std::memcmp(digest, kExpectedAbcDigest, sizeof(digest)) == 0;
}

}  // namespace watch::wfs::v1
