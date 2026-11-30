#pragma once

#include "storage/littlefs_boot_storage_backend.h"
#include "rendering/rendering_core.h"

namespace watch::storage {

// Complete streaming WFS1 envelope + manifest + layout validation callback
// for LittleFS boot. Uses one static bounded workspace and no heap allocation.
// Calls must be serialized with every other user of the WFS boot verifier.
bool verify_littlefs_boot_face(
    const char* path,
    const ActiveFaceMetadata& metadata,
    void* context);

// Reopens and verifies the selected package, then builds a bounded R1 scene.
// The returned scene references static storage owned by this module and stays
// valid until the next call. The package descriptor is closed before return.
bool load_littlefs_boot_scene(
    const char* path,
    const ActiveFaceMetadata& metadata,
    rendering::RenderSceneView* output);

}  // namespace watch::storage
