#include "wfs1_espidf_sha256.h"

#include "mbedtls/sha256.h"

namespace watch::wfs::v1 {

bool espidf_sha256(
    const uint8_t* data,
    size_t length,
    uint8_t output[32],
    void* context) {
    (void)context;
    if (data == nullptr || output == nullptr) return false;
    return mbedtls_sha256_ret(data, length, output, 0) == 0;
}

}  // namespace watch::wfs::v1
