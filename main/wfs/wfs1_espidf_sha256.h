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

// Small SHA-256 known-answer test for the Phase 0 hardware smoke test.
bool espidf_sha256_known_answer_test();

}  // namespace watch::wfs::v1
