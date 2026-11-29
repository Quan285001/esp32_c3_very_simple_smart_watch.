#pragma once

#include "rendering_core.h"
#include "wfs1_layout_validator.h"

#include <cstddef>

namespace watch::rendering {

// Converts normalized R1 fields captured by validate_layout() into
// caller-owned renderer records. Text remains a non-owning view into the
// immutable WFS layout JSON; package bytes must outlive rendering.
wfs::v1::LayoutError adapt_wfs_layout_to_scene(
    const wfs::v1::PackageView& package,
    const wfs::v1::LayoutView& layout,
    RenderObject* output_objects,
    size_t output_capacity,
    RenderSceneView* output);

}  // namespace watch::rendering
