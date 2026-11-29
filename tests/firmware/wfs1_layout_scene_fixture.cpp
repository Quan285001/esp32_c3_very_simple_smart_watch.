#include "wfs1_layout_scene_fixture.h"
#include "wfs_layout_scene_adapter.h"

namespace watch::rendering::test {
namespace {

constexpr char kDesignIdJson[] = "\"r1-golden\"";
constexpr char kNameJson[] = "\"R1 Golden Scene\"";
constexpr char kLayoutJson[] =
    "{\"schemaVersion\":1,\"designId\":\"r1-golden\","
    "\"name\":\"R1 Golden Scene\","
    "\"deviceProfileId\":\"esp32-c3-gc9a01-240\","
    "\"canvas\":{\"width\":240,\"height\":240,\"shape\":\"circle\","
    "\"backgroundColor\":\"#080808\"},"
    "\"objects\":["
    "{\"id\":\"background-accent\",\"type\":\"shape\",\"name\":\"Accent\","
    "\"shape\":\"rect\",\"style\":{\"fill\":\"#FF0000\"},"
    "\"transform\":{\"x\":8,\"y\":8,\"width\":50,\"height\":24,"
    "\"rotation\":0,\"opacity\":1,\"anchor\":\"top-left\",\"zIndex\":0}},"
    "{\"id\":\"dial\",\"type\":\"shape\",\"name\":\"Dial\","
    "\"shape\":\"circle\",\"style\":{\"fill\":\"#00FF00\"},"
    "\"transform\":{\"x\":28,\"y\":18,\"width\":46,\"height\":46,"
    "\"rotation\":0,\"opacity\":1,\"anchor\":\"top-left\",\"zIndex\":1}},"
    "{\"id\":\"readout\",\"type\":\"text\",\"name\":\"Readout\","
    "\"text\":\"A1\","
    "\"textStyle\":{\"fontFamily\":\"WFS Mono 5x7 v1\",\"textAlign\":\"left\","
    "\"fontWeight\":400,\"fontSize\":8,\"fill\":\"#FFFFFF\"},"
    "\"transform\":{\"x\":72,\"y\":82,\"width\":80,\"height\":16,"
    "\"rotation\":0,\"opacity\":1,\"anchor\":\"top-left\",\"zIndex\":2}},"
    "{\"id\":\"blue-marker\",\"type\":\"shape\",\"name\":\"Marker\","
    "\"shape\":\"rect\",\"style\":{\"fill\":\"#0000FF\"},"
    "\"transform\":{\"x\":108,\"y\":108,\"width\":12,\"height\":12,"
    "\"rotation\":0,\"opacity\":1,\"anchor\":\"top-left\",\"zIndex\":2}}]}";

}  // namespace

wfs::v1::LayoutError draw_wfs_r1_golden_scene(
    const TileView& tile,
    RenderError* render_error) {
    if (render_error == nullptr) return wfs::v1::LayoutError::kNullOutput;
    *render_error = RenderError::kInvalidObjectType;

    wfs::v1::PackageView package{};
    package.layout_json = reinterpret_cast<const uint8_t*>(kLayoutJson);
    package.layout_length = sizeof(kLayoutJson) - 1U;

    wfs::v1::ManifestView manifest{};
    manifest.design_id_json =
        reinterpret_cast<const uint8_t*>(kDesignIdJson);
    manifest.design_id_json_length = sizeof(kDesignIdJson) - 1U;
    manifest.name_json = reinterpret_cast<const uint8_t*>(kNameJson);
    manifest.name_json_length = sizeof(kNameJson) - 1U;
    manifest.required_capabilities =
        wfs::v1::kManifestCapabilityTextBasic |
        wfs::v1::kManifestCapabilityShapeBasic;
    manifest.asset_count = 0U;
    manifest.assets = nullptr;

    wfs::v1::LayoutObjectView layout_objects[4]{};
    wfs::v1::R1LayoutObjectView r1_objects[4]{};
    wfs::v1::LayoutWorkspace layout_workspace{
        layout_objects, 4U, r1_objects, 4U};
    wfs::v1::LayoutLimits limits{};
    wfs::v1::LayoutView layout{};
    const wfs::v1::LayoutError validation = wfs::v1::validate_layout(
        package, manifest, limits, &layout_workspace, &layout);
    if (validation != wfs::v1::LayoutError::kOk) return validation;

    RenderObject scene_objects[4]{};
    RenderSceneView scene{};
    const wfs::v1::LayoutError adaptation =
        adapt_wfs_layout_to_scene(
            package, layout, scene_objects, 4U, &scene);
    if (adaptation != wfs::v1::LayoutError::kOk) return adaptation;

    *render_error = render_scene_tile(tile, scene);
    return wfs::v1::LayoutError::kOk;
}

}  // namespace watch::rendering::test
