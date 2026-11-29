#include "wfs_layout_scene_adapter.h"

#include <cassert>
#include <cstdint>
#include <string>

using namespace watch::wfs::v1;
using namespace watch::rendering;

namespace {

const char kDesignId[] = "\"r1-adapter\"";
const char kName[] = "\"R1 Adapter Test\"";

std::string base(const std::string& objects) {
    return "{\"schemaVersion\":1,\"designId\":\"r1-adapter\","
           "\"name\":\"R1 Adapter Test\","
           "\"deviceProfileId\":\"esp32-c3-gc9a01-240\","
           "\"canvas\":{\"width\":240,\"height\":240,\"shape\":\"circle\","
           "\"backgroundColor\":\"#080B10\"},\"objects\":" +
           objects + "}";
}

const std::string kShape =
    "{\"id\":\"shape1\",\"type\":\"shape\",\"name\":\"Shape\","
    "\"shape\":\"rect\",\"style\":{\"fill\":\"#FF0000\"},"
    "\"transform\":{\"x\":110.5,\"y\":109.5,\"width\":10.4,\"height\":10.4,"
    "\"rotation\":0,\"opacity\":1,\"anchor\":\"top-left\",\"zIndex\":-2}}";

const std::string kText =
    "{\"id\":\"label1\",\"type\":\"text\",\"name\":\"Label\","
    "\"text\":\"A\","
    "\"textStyle\":{\"fontFamily\":\"WFS Mono 5x7 v1\",\"textAlign\":\"center\","
    "\"fontWeight\":400,\"fontSize\":8,\"scaleX\":1,\"scaleY\":1,"
    "\"fill\":\"#FFFFFF\"},"
    "\"transform\":{\"x\":120.5,\"y\":100.5,\"width\":20.5,\"height\":16.5,"
    "\"rotation\":0,\"opacity\":1,\"anchor\":\"top-left\",\"zIndex\":3}}";

struct ValidatedLayout {
    PackageView package{};
    ManifestView manifest{};
    LayoutObjectView object_records[8]{};
    R1LayoutObjectView r1_records[8]{};
    LayoutWorkspace workspace{object_records, 8U, r1_records, 8U};
    LayoutView view{};
    std::string json;
};

LayoutError validate_fixture(
    const std::string& objects,
    uint16_t capabilities,
    ValidatedLayout* fixture) {
    fixture->json = base(objects);
    fixture->package.layout_json =
        reinterpret_cast<const uint8_t*>(fixture->json.data());
    fixture->package.layout_length = fixture->json.size();
    fixture->manifest.design_id_json =
        reinterpret_cast<const uint8_t*>(kDesignId);
    fixture->manifest.design_id_json_length = sizeof(kDesignId) - 1U;
    fixture->manifest.name_json =
        reinterpret_cast<const uint8_t*>(kName);
    fixture->manifest.name_json_length = sizeof(kName) - 1U;
    fixture->manifest.required_capabilities = capabilities;
    fixture->manifest.asset_count = 0U;
    fixture->manifest.assets = nullptr;
    LayoutLimits limits{};
    return validate_layout(
        fixture->package, fixture->manifest, limits,
        &fixture->workspace, &fixture->view);
}

void test_text_and_shape_to_scene() {
    ValidatedLayout fixture{};
    const uint16_t capabilities =
        kManifestCapabilityTextBasic | kManifestCapabilityShapeBasic;
    assert(validate_fixture("[" + kShape + "," + kText + "]",
                            capabilities, &fixture) == LayoutError::kOk);

    RenderObject objects[8]{};
    RenderSceneView scene{};
    assert(adapt_wfs_layout_to_scene(
        fixture.package, fixture.view, objects, 8U, &scene) ==
        LayoutError::kOk);
    assert(scene.background_rgb565 == 0x0842U);
    assert(scene.object_count == 2U && scene.objects == objects);
    assert(scene.text_bytes == reinterpret_cast<const char*>(fixture.package.layout_json));

    uint16_t framebuffer[kCanvasWidth * kCanvasHeight]{};
    const TileView tile{
        framebuffer, 0U, 0U, kCanvasWidth, kCanvasHeight, kCanvasWidth};
    assert(render_scene_tile(tile, scene) == RenderError::kOk);
    assert(framebuffer[110U * kCanvasWidth + 111U] == 0xf800U);
    // WFS Mono A's top row has its center pixel set after text-box alignment.
    assert(framebuffer[105U * kCanvasWidth + 130U] == 0xffffU);
    assert(framebuffer[112U * kCanvasWidth + 130U] == 0x0842U);
}

void test_adapter_rejects_dynamic_text_binding() {
    ValidatedLayout fixture{};
    std::string dynamic_text = kText;
    const std::string text_property = "\"text\":\"A\",";
    const size_t position = dynamic_text.find(text_property);
    assert(position != std::string::npos);
    dynamic_text.insert(position + text_property.size(),
        "\"dataBinding\":{\"source\":\"battery\",\"format\":\"\"},");
    assert(validate_fixture("[" + dynamic_text + "]",
                            kManifestCapabilityTextBasic, &fixture) ==
           LayoutError::kOk);
    assert(fixture.view.r1_objects != nullptr);
    assert(!fixture.view.r1_objects[0].r1_renderable);

    RenderObject objects[8]{};
    RenderSceneView scene{};
    assert(adapt_wfs_layout_to_scene(
        fixture.package, fixture.view, objects, 8U, &scene) ==
        LayoutError::kUnsupportedProperty);
}

void test_adapter_rejects_non_r1_and_short_workspace() {
    ValidatedLayout fixture{};
    assert(validate_fixture("[" + kShape + "]",
                            kManifestCapabilityShapeBasic, &fixture) ==
           LayoutError::kOk);
    RenderObject no_objects[1]{};
    RenderSceneView scene{};
    assert(adapt_wfs_layout_to_scene(
        fixture.package, fixture.view, no_objects, 0U, &scene) ==
        LayoutError::kScratchTooSmall);

    const std::string rounded =
        "{\"id\":\"rounded\",\"type\":\"shape\",\"name\":\"Rounded\","
        "\"shape\":\"rounded-rect\",\"style\":{\"fill\":\"#FFFFFF\"},"
        "\"transform\":{\"x\":10,\"y\":10,\"width\":20,\"height\":20,"
        "\"rotation\":0,\"opacity\":1,\"anchor\":\"top-left\"}}";
    assert(validate_fixture("[" + rounded + "]",
                            kManifestCapabilityShapeBasic, &fixture) ==
           LayoutError::kOk);
    assert(adapt_wfs_layout_to_scene(
        fixture.package, fixture.view, no_objects, 1U, &scene) ==
        LayoutError::kUnsupportedProperty);
}

}  // namespace

int main() {
    test_text_and_shape_to_scene();
    test_adapter_rejects_non_r1_and_short_workspace();
    test_adapter_rejects_dynamic_text_binding();
    return 0;
}
