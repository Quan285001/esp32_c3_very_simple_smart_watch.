#pragma once

#include "wfs1_manifest_validator.h"

#include <cstddef>
#include <cstdint>

namespace watch::wfs::v1 {

constexpr size_t kWfsV1MaximumLayoutObjects = 128;

enum class LayoutError : uint8_t {
    kOk = 0,
    kNullInput,
    kNullOutput,
    kNullWorkspace,
    kLayoutTooLarge,
    kJsonSyntax,
    kExpectedObject,
    kExpectedArray,
    kExpectedString,
    kExpectedNumber,
    kUnexpectedToken,
    kUnknownField,
    kDuplicateField,
    kMissingField,
    kUnsupportedVersion,
    kProfileMismatch,
    kManifestMismatch,
    kInvalidCanvas,
    kTooManyObjects,
    kScratchTooSmall,
    kInvalidObjectId,
    kDuplicateObjectId,
    kInvalidObjectType,
    kInvalidTransform,
    kUnsupportedProperty,
    kInvalidAssetReference,
    kUnusedAsset,
    kInvalidWeatherFields,
    kCapabilityMismatch,
};

struct LayoutLimits {
    const char* expected_profile_id = kWfsV1DefaultProfileId;
    uint32_t max_layout_bytes = 16384;
    uint16_t max_objects = static_cast<uint16_t>(kWfsV1MaximumLayoutObjects);
    uint16_t canvas_width = 240;
    uint16_t canvas_height = 240;
    const char* canvas_shape = "circle";
};

// Offsets point into PackageView::layout_json. The package buffer must remain
// alive while these records are used. The workspace is caller-owned.
struct LayoutObjectView {
    uint32_t object_offset = 0;
    uint32_t object_length = 0;
    uint32_t id_offset = 0;
    uint8_t id_length = 0;
    uint8_t type_code = 0;
    uint8_t asset_index = 0xff;
};

// Optional normalized R1 projection. Callers that need R1 rendering
// provide this separate workspace; generic WFS verification does not pay
// the per-object RAM cost.
struct R1LayoutObjectView {
    uint8_t type_code = 0U;
    int16_t x = 0;
    int16_t y = 0;
    int16_t width = 0;
    int16_t height = 0;
    int16_t z_index = 0;
    uint16_t color_rgb565 = 0U;
    uint32_t text_offset = 0U;
    uint16_t text_length = 0U;
    uint8_t shape_code = 0U;
    uint8_t text_scale = 1U;
    uint8_t text_alignment = 0U;
    bool visible = true;
    bool r1_renderable = false;
};

struct LayoutWorkspace {
    LayoutObjectView* objects = nullptr;
    size_t object_capacity = 0;
    R1LayoutObjectView* r1_objects = nullptr;
    size_t r1_object_capacity = 0;
};

struct LayoutView {
    uint16_t object_count = 0;
    uint16_t actual_capabilities = 0;
    uint16_t referenced_asset_mask = 0;
    uint16_t background_rgb565 = 0U;
    const LayoutObjectView* objects = nullptr;
    const R1LayoutObjectView* r1_objects = nullptr;
};

// Structural WFS v1 validation. Checks the fixed root/canvas contract,
// supported top-level object types, required identity/transform fields,
// duplicate IDs, image references, unused assets and manifest capability
// parity. Nested renderer-property validation is deliberately a later gate.
LayoutError validate_layout(
    const PackageView& package,
    const ManifestView& manifest,
    const LayoutLimits& limits,
    LayoutWorkspace* workspace,
    LayoutView* output);

const char* layout_error_name(LayoutError error);

}  // namespace watch::wfs::v1
