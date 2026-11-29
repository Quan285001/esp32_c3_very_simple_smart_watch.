#include "wfs1_layout_validator.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

using namespace watch::wfs::v1;

namespace {
const char kDesignId[] = "\"design-1\"";
const char kName[] = "\"Test Face\"";

std::string base(const std::string& objects) {
    return "{\"schemaVersion\":1,\"designId\":\"design-1\",\"name\":\"Test Face\","
           "\"deviceProfileId\":\"esp32-c3-gc9a01-240\","
           "\"canvas\":{\"width\":240,\"height\":240,\"shape\":\"circle\","
           "\"backgroundColor\":\"#080B10\"},\"objects\":" + objects + "}";
}
std::string text_object(const char* id = "label") {
    return std::string("{\"id\":\"") + id +
        "\",\"type\":\"text\",\"name\":\"Label\","
        "\"transform\":{\"x\":1,\"y\":2,\"width\":30,\"height\":12,"
        "\"rotation\":0,\"opacity\":1,\"anchor\":\"top-left\"},"
        "\"text\":\"Hello\"}";
}
LayoutError validate(const std::string& json, uint16_t caps,
                     const ManifestAssetView* assets = nullptr, uint16_t asset_count = 0,
                     uint16_t max_objects = 128, size_t scratch_count = 128,
                     LayoutView* returned = nullptr) {
    PackageView package{};
    package.layout_json = reinterpret_cast<const uint8_t*>(json.data());
    package.layout_length = json.size();
    ManifestView manifest{};
    manifest.design_id_json = reinterpret_cast<const uint8_t*>(kDesignId);
    manifest.design_id_json_length = sizeof(kDesignId)-1;
    manifest.name_json = reinterpret_cast<const uint8_t*>(kName);
    manifest.name_json_length = sizeof(kName)-1;
    manifest.required_capabilities = caps;
    manifest.asset_count = asset_count;
    manifest.assets = assets;
    LayoutLimits limits{};
    limits.max_objects = max_objects;
    std::vector<LayoutObjectView> records(scratch_count);
    LayoutWorkspace workspace{records.empty() ? nullptr : records.data(), records.size()};
    LayoutView output{};
    const LayoutError result = validate_layout(package, manifest, limits, &workspace, &output);
    if (returned != nullptr) *returned = output;
    return result;
}

void test_valid_text_and_empty_layout() {
    LayoutView view{};
    assert(validate(base("[" + text_object() + "]"), kManifestCapabilityTextBasic,
                    nullptr, 0, 128, 128, &view) == LayoutError::kOk);
    assert(view.object_count == 1);
    assert(view.actual_capabilities == kManifestCapabilityTextBasic);
    assert(view.objects != nullptr);
    assert(validate(base("[]"), 0) == LayoutError::kOk);
}

void test_root_canvas_and_manifest_rejections() {
    std::string json = base("[]");
    std::string bad = json;
    bad.replace(bad.find("\"schemaVersion\":1"), 17, "\"schemaVersion\":2");
    assert(validate(bad, 0) == LayoutError::kUnsupportedVersion);
    bad = json;
    bad.replace(bad.find("\"width\":240"), 11, "\"width\":239");
    assert(validate(bad, 0) == LayoutError::kInvalidCanvas);
    bad = json;
    bad.insert(1, "\"unknown\":0,");
    assert(validate(bad, 0) == LayoutError::kUnknownField);
    bad = json;
    bad.replace(bad.find("Test Face"), 9, "OtherFace");
    assert(validate(bad, 0) == LayoutError::kManifestMismatch);
    bad = json;
    bad.insert(bad.size()-1, ",\"schemaVersion\":1");
    assert(validate(bad, 0) == LayoutError::kDuplicateField);
}

void test_object_identity_and_transform_rejections() {
    assert(validate(base("[" + text_object("same") + "," + text_object("same") + "]"),
                    kManifestCapabilityTextBasic) == LayoutError::kDuplicateObjectId);
    std::string bad = text_object();
    bad.replace(bad.find("\"width\":30"), 10, "\"width\":0");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kInvalidTransform);
    bad = text_object();
    bad.insert(bad.find("\"type\""), "\"unknown\":1,");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnknownField);
    bad = text_object();
    bad.replace(bad.find("\"rotation\":0"), 12, "\"rotation\":15");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kInvalidTransform);
    assert(validate(base("[" + text_object("bad.id") + "]"),
                    kManifestCapabilityTextBasic) == LayoutError::kInvalidObjectId);
}

void test_object_limit_and_scratch() {
    const std::string json = base("[" + text_object("one") + "," + text_object("two") + "]");
    assert(validate(json, kManifestCapabilityTextBasic, nullptr, 0, 1, 128) ==
           LayoutError::kTooManyObjects);
    assert(validate(base("[" + text_object() + "]"), kManifestCapabilityTextBasic,
                    nullptr, 0, 128, 0) == LayoutError::kScratchTooSmall);
}

void test_image_reference_and_asset_usage() {
    ManifestAssetView asset{};
    std::strcpy(asset.asset_id, "asset_one");
    const std::string image =
        "{\"id\":\"photo\",\"type\":\"image\",\"name\":\"Photo\","
        "\"assetId\":\"asset_one\",\"transform\":{\"x\":0,\"y\":0,\"width\":2,\"height\":2}}";
    LayoutView view{};
    assert(validate(base("[" + image + "]"), kManifestCapabilityImageRgb565,
                    &asset, 1, 128, 128, &view) == LayoutError::kOk);
    assert(view.referenced_asset_mask == 1);
    assert(view.objects[0].asset_index == 0);

    std::string unknown = image;
    unknown.replace(unknown.find("asset_one"), 9, "asset_two");
    assert(validate(base("[" + unknown + "]"), kManifestCapabilityImageRgb565,
                    &asset, 1) == LayoutError::kInvalidAssetReference);

    assert(validate(base("[" + text_object() + "]"), kManifestCapabilityTextBasic,
                    &asset, 1) == LayoutError::kUnusedAsset);
}

void test_capability_and_type_specific_fields() {
    const std::string weather =
        "{\"id\":\"weather\",\"type\":\"weather\",\"name\":\"Weather\","
        "\"weatherFields\":[\"temperature\",\"condition\"],"
        "\"transform\":{\"x\":0,\"y\":0,\"width\":80,\"height\":30}}";
    assert(validate(base("[" + weather + "]"),
                    kManifestCapabilityWeatherTemperature |
                    kManifestCapabilityWeatherCondition) == LayoutError::kOk);
    assert(validate(base("[" + weather + "]"),
                    kManifestCapabilityWeatherTemperature) == LayoutError::kCapabilityMismatch);

    std::string wrong = text_object();
    wrong.insert(wrong.find("\"transform\""), "\"showSeconds\":true,");
    assert(validate(base("[" + wrong + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);
}

void test_syntax_and_depth() {
    assert(validate("{", 0) == LayoutError::kJsonSyntax);
    std::string deep = base("[]");
    deep.insert(deep.find("\"objects\""), "\"metadata\":{\"a\":{\"b\":{\"c\":{\"d\":{\"e\":{\"f\":{\"g\":1}}}}}}}},");
    assert(validate(deep, 0) == LayoutError::kJsonSyntax);
}

}  // namespace

int main() {
    test_valid_text_and_empty_layout();
    test_root_canvas_and_manifest_rejections();
    test_object_identity_and_transform_rejections();
    test_object_limit_and_scratch();
    test_image_reference_and_asset_usage();
    test_capability_and_type_specific_fields();
    test_syntax_and_depth();
    std::cout << "WFS1 layout validator tests: PASS\n";
    return 0;
}
