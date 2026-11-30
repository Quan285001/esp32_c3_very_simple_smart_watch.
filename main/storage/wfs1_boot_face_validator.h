#pragma once

#include "storage/littlefs_boot_storage_backend.h"
#include "wfs/wfs1_package_source.h"
#include "rendering/rendering_core.h"

namespace watch::storage {

// Complete streaming WFS1 envelope + manifest + layout validation callback
// for LittleFS boot. Uses one static bounded workspace and no heap allocation.
// Calls must be serialized with every other user of the WFS boot verifier.
bool verify_littlefs_boot_face(
    const char* path,
    const ActiveFaceMetadata& metadata,
    void* context);

// Optional BEGIN identity supplied by the BLE protocol. The package verifier
// compares these values with the independently verified WFS1 manifest/header.
struct WfsStagedPackageExpectedIdentity {
    const char* design_id = nullptr;
    size_t design_id_length = 0U;
    const uint8_t* payload_sha256 = nullptr;
};

// Synchronous verifier callback for a staged package. On success, returns
// the canonical decoded design ID and full-package SHA-256; generation and
// slot are assigned later by the install transaction.
bool verify_staged_wfs_package(
    const wfs::v1::PackageSource& source,
    ActiveFaceMetadata* output,
    void* context);

// Reopens and verifies the selected package, then builds a bounded R1 scene.
// The returned scene references static storage owned by this module and stays
// valid until the next call. The package descriptor is closed before return.
bool load_littlefs_boot_scene(
    const char* path,
    const ActiveFaceMetadata& metadata,
    rendering::RenderSceneView* output);

}  // namespace watch::storage
