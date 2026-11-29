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

bool espidf_sha256_known_answer_test() {
    static constexpr uint8_t kExpectedAbcDigest[32] = {
        0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea,
        0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
        0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c,
        0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad,
    };
    static constexpr uint8_t kInput[] = {'a', 'b', 'c'};
    uint8_t digest[sizeof(kExpectedAbcDigest)]{};
    return espidf_sha256(kInput, sizeof(kInput), digest, nullptr) &&
           std::memcmp(digest, kExpectedAbcDigest, sizeof(digest)) == 0;
}

}  // namespace watch::wfs::v1
