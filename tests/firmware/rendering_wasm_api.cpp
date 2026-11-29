#include "rendering_core.h"
#include "rendering_golden_scene.h"
#include "wfs1_layout_scene_fixture.h"

#include <cstdint>

namespace {

uint16_t framebuffer[watch::rendering::kCanvasWidth *
                     watch::rendering::kCanvasHeight]{};

}  // namespace

extern "C" uint32_t render_r1_golden_scene() {
    using namespace watch::rendering;
    const TileView tile{
        framebuffer, 0U, 0U,
        kCanvasWidth, kCanvasHeight, kCanvasWidth};
    if (test::draw_r1_golden_scene(tile) != RenderError::kOk) return 0U;
    return static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(framebuffer));
}

extern "C" uint32_t render_wfs_r1_golden_scene() {
    using namespace watch::rendering;
    const TileView tile{
        framebuffer, 0U, 0U,
        kCanvasWidth, kCanvasHeight, kCanvasWidth};
    RenderError render_error = RenderError::kInvalidObjectType;
    if (test::draw_wfs_r1_golden_scene(tile, &render_error) !=
            watch::wfs::v1::LayoutError::kOk ||
        render_error != RenderError::kOk) {
        return 0U;
    }
    return static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(framebuffer));
}

extern "C" uint32_t render_r1_golden_framebuffer_bytes() {
    return static_cast<uint32_t>(sizeof(framebuffer));
}
