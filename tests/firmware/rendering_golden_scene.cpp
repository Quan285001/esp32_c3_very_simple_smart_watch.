#include "rendering_golden_scene.h"

namespace watch::rendering::test {

RenderError draw_r1_golden_scene(const TileView& tile) {
    static constexpr char kText[] = "A1";
    const RenderObject objects[] = {
        {0, RenderObjectType::kRectangle, kRenderObjectVisible,
         0xf800U, 8, 8, 50, 24, 0U, 0U, 1U, TextAlign::kLeft},
        {1, RenderObjectType::kCircle, kRenderObjectVisible,
         0x07e0U, 28, 18, 46, 46, 0U, 0U, 1U, TextAlign::kLeft},
        {2, RenderObjectType::kText, kRenderObjectVisible,
         0xffffU, 72, 82, 80, 16, 0U, 2U, 1U, TextAlign::kLeft},
        {2, RenderObjectType::kRectangle, kRenderObjectVisible,
         0x001fU, 108, 108, 12, 12, 0U, 0U, 1U, TextAlign::kLeft},
    };
    const RenderSceneView scene{
        0x0841U, objects, sizeof(objects) / sizeof(objects[0]),
        kText, sizeof(kText) - 1U, nullptr};
    return render_scene_tile(tile, scene);
}

}  // namespace watch::rendering::test
