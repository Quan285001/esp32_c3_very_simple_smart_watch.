#pragma once

#include "storage/littlefs_boot_storage_backend.h"

namespace watch::storage {

// Complete streaming WFS1 envelope + manifest + layout validation callback
// for LittleFS boot. Uses one static bounded workspace and no heap allocation.
// Calls must be serialized with every other user of the WFS boot verifier.
bool verify_littlefs_boot_face(
    const char* path,
    const ActiveFaceMetadata& metadata,
    void* context);

}  // namespace watch::storage
