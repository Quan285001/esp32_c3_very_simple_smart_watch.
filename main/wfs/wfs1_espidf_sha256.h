#pragma once

#include "wfs1_package_reader.h"

namespace watch::wfs::v1 {

// ESP-IDF mbedTLS SHA-256 adapter. The signature matches Sha256Function and
// can be passed directly to verify_package(). The context argument is unused.
bool espidf_sha256(
    const uint8_t* data,
    size_t length,
    uint8_t output[32],
    void* context);

}  // namespace watch::wfs::v1
