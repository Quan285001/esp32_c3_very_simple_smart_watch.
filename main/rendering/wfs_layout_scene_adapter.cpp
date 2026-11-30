#include "wfs_layout_scene_adapter.h"

namespace watch::rendering {

wfs::v1::LayoutError adapt_wfs_layout_to_scene(
    const wfs::v1::PackageView& package,
    const wfs::v1::LayoutView& layout,
    RenderObject* output_objects,
    size_t output_capacity,
    RenderSceneView* output) {
    if (output == nullptr) return wfs::v1::LayoutError::kNullOutput;
    *output = RenderSceneView{};
    if (package.layout_json == nullptr) return wfs::v1::LayoutError::kNullInput;
    if (layout.object_count > 0U && layout.r1_objects == nullptr) {
        return wfs::v1::LayoutError::kNullInput;
    }
    if (layout.object_count > output_capacity ||
        (layout.object_count > 0U && output_objects == nullptr)) {
        return wfs::v1::LayoutError::kScratchTooSmall;
    }

    for (uint16_t i = 0U; i < layout.object_count; ++i) {
        const wfs::v1::R1LayoutObjectView& source = layout.r1_objects[i];
        if (!source.r1_renderable) {
            return wfs::v1::LayoutError::kUnsupportedProperty;
        }
        RenderObject& destination = output_objects[i];
        destination = RenderObject{};
        destination.z_index = source.z_index;
        destination.flags = source.visible ? kRenderObjectVisible : 0U;
        destination.color_rgb565 = source.color_rgb565;
        destination.x = source.x;
        destination.y = source.y;
        destination.width = source.width;
        destination.height = source.height;
        destination.text_offset = source.text_offset;
        destination.text_length = source.text_length;
        destination.text_scale = source.text_scale;
        destination.text_alignment =
            static_cast<TextAlign>(source.text_alignment);

        if (source.type_code == 1U) {
            destination.type = RenderObjectType::kText;
            if (source.text_offset > package.layout_length ||
                source.text_length >
                    package.layout_length - source.text_offset) {
                return wfs::v1::LayoutError::kUnsupportedProperty;
            }
        } else if (source.type_code == 6U && source.shape_code == 1U) {
            destination.type = RenderObjectType::kRectangle;
        } else if (source.type_code == 6U && source.shape_code == 2U) {
            destination.type = RenderObjectType::kCircle;
            if (source.width != source.height) {
                return wfs::v1::LayoutError::kUnsupportedProperty;
            }
        } else {
            return wfs::v1::LayoutError::kUnsupportedProperty;
        }
    }

    output->background_rgb565 = layout.background_rgb565;
    output->objects = layout.object_count == 0U ? nullptr : output_objects;
    output->object_count = layout.object_count;
    output->text_bytes = reinterpret_cast<const char*>(package.layout_json);
    output->text_bytes_length = package.layout_length;
    output->glyph_table_rows = wfs_mono_5x7_v1_glyph_rows();
    return wfs::v1::LayoutError::kOk;
}

}  // namespace watch::rendering
