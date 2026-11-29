#pragma once

#include "wfs1_package_reader.h"

#include <cstddef>
#include <cstdint>

namespace watch::wfs::v1 {

constexpr size_t kWfsV1MaximumAssets = 16;
constexpr size_t kWfsV1AssetIdCapacity = 65;
constexpr const char* kWfsV1DefaultProfileId = "esp32-c3-gc9a01-240";

enum class ManifestError : uint8_t {
    kOk = 0,
    kNullInput,
    kNullOutput,
    kNullWorkspace,
    kSha256Unavailable,
    kJsonSyntax,
    kExpectedObject,
    kExpectedArray,
    kExpectedString,
    kExpectedInteger,
    kUnexpectedToken,
    kUnknownField,
    kDuplicateField,
    kMissingField,
    kUnsupportedPackageVersion,
    kUnsupportedSchemaVersion,
    kInvalidDesignId,
    kInvalidName,
    kProfileMismatch,
    kInvalidCapability,
    kDuplicateCapability,
    kTooManyCapabilities,
    kTooManyAssets,
    kAssetCountMismatch,
    kInvalidAssetId,
    kDuplicateAssetId,
    kInvalidMediaType,
    kInvalidEncoding,
    kInvalidDimensions,
    kInvalidByteLength,
    kInvalidHash,
    kHashMismatch,
    kInvalidOffset,
    kAssetDataLengthMismatch,
};

struct ManifestLimits {
    const char* expected_profile_id = kWfsV1DefaultProfileId;
    uint16_t max_bitmap_width = 240;
    uint16_t max_bitmap_height = 240;
    uint8_t max_assets = static_cast<uint8_t>(kWfsV1MaximumAssets);
};

struct ManifestAssetView {
    char asset_id[kWfsV1AssetIdCapacity]{};
    uint16_t width = 0;
    uint16_t height = 0;
    uint32_t byte_length = 0;
    uint32_t offset = 0;
    const uint8_t* sha256_hex = nullptr;  // 64 ASCII hex bytes in the manifest.
};

struct ManifestWorkspace {
    // Caller-owned bounded scratch. About 1.5 KiB; keep it out of small task
    // stacks (e.g. make it static or owned by the transfer coordinator).
    ManifestAssetView assets[kWfsV1MaximumAssets]{};
};

struct ManifestView {
    // These pointers are non-owning and refer into PackageView's manifest bytes.
    const uint8_t* design_id_json = nullptr;  // Quoted JSON string, including quotes.
    size_t design_id_json_length = 0;
    const uint8_t* name_json = nullptr;
    size_t name_json_length = 0;
    uint16_t required_capabilities = 0;
    uint16_t asset_count = 0;
    const ManifestAssetView* assets = nullptr;  // Points into caller-owned workspace.
};

// Validates the WFS v1 manifest and asset-data region without heap allocation.
// The package input and workspace must outlive the returned view. The current
// exporter emits assets contiguously in manifest order; gaps and overlaps fail.
// Layout object semantics are intentionally not parsed in this gate.
ManifestError validate_manifest(
    const PackageView& package,
    const ManifestLimits& limits,
    Sha256Function sha256,
    void* sha256_context,
    ManifestWorkspace* workspace,
    ManifestView* output);

const char* manifest_error_name(ManifestError error);

}  // namespace watch::wfs::v1
