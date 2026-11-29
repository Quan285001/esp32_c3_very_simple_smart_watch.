#pragma once

#include "rendering_core.h"
#include "wfs1_layout_validator.h"

namespace watch::rendering::test {

wfs::v1::LayoutError draw_wfs_r1_golden_scene(
    const TileView& tile,
    RenderError* render_error);

}  // namespace watch::rendering::test
