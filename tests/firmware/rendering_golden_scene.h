#pragma once

#include "rendering_core.h"

namespace watch::rendering::test {

// Shared deterministic scene used by native and WebAssembly framebuffer tests.
RenderError draw_r1_golden_scene(const TileView& tile);

}  // namespace watch::rendering::test
