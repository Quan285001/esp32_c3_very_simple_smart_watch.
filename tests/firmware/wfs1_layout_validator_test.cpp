#include "wfs1_layout_validator.h"

#include <cassert>
#include <cstdio>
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
    // Keep backing records alive after this helper returns because LayoutView
    // intentionally exposes non-owning pointers into caller-owned workspace.
    static std::vector<LayoutObjectView> records(kWfsV1MaximumLayoutObjects);
    static std::vector<R1LayoutObjectView> r1_records(kWfsV1MaximumLayoutObjects);
    LayoutWorkspace workspace{records.data(), scratch_count,
                              r1_records.data(), scratch_count};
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
        "\"weatherFields\":[\"temperature\",\"condition\"],\"dataBinding\":{\"source\":\"temperature\",\"format\":\"0.0 C\"},"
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




void test_wave_config_ranges_and_types() {
    const std::string prefix =
        "{\"id\":\"wave1\",\"type\":\"wave\",\"name\":\"Wave\","
        "\"transform\":{\"x\":0,\"y\":0,\"width\":100,\"height\":40},"
        "\"waveConfig\":";
    const std::string suffix = "}";
    const uint16_t capability = kManifestCapabilityWaveParametric;

    assert(validate(base("[" + prefix +
        "{\"lineCount\":12,\"segments\":24,\"updateMs\":1000,"
        "\"speed\":4,\"amplitude\":2,\"phase\":-6.2832,"
        "\"color\":\"#aAbB09\",\"highlightColor\":\"#FFFFFF\",\"animate\":true}" +
        suffix + "]"), capability) == LayoutError::kOk);

    assert(validate(base("[" + prefix + "{\"lineCount\":1}" + suffix + "]"),
                    capability) == LayoutError::kUnsupportedProperty);
    assert(validate(base("[" + prefix + "{\"segments\":24.0}" + suffix + "]"),
                    capability) == LayoutError::kUnsupportedProperty);
    assert(validate(base("[" + prefix + "{\"speed\":4.01}" + suffix + "]"),
                    capability) == LayoutError::kUnsupportedProperty);
    assert(validate(base("[" + prefix + "{\"phase\":-6.2833}" + suffix + "]"),
                    capability) == LayoutError::kUnsupportedProperty);
    assert(validate(base("[" + prefix + "{\"color\":\"#12FG00\"}" + suffix + "]"),
                    capability) == LayoutError::kUnsupportedProperty);
    assert(validate(base("[" + prefix + "{\"animate\":1}" + suffix + "]"),
                    capability) == LayoutError::kUnexpectedToken);
    assert(validate(base("[" + prefix + "{\"mystery\":1}" + suffix + "]"),
                    capability) == LayoutError::kUnknownField);
    assert(validate(base("[" + prefix + "{\"lineCount\":8,\"lineCount\":9}" + suffix + "]"),
                    capability) == LayoutError::kDuplicateField);
}

void test_required_type_properties() {
    const std::string digital =
        "{\"id\":\"clock\",\"type\":\"digital-clock\",\"name\":\"Clock\","
        "\"dataBinding\":{\"source\":\"time\"},"
        "\"transform\":{\"x\":0,\"y\":0,\"width\":100,\"height\":30}}";
    assert(validate(base("[" + digital + "]"), kManifestCapabilityClockDigital) == LayoutError::kOk);

    const std::string date =
        "{\"id\":\"date\",\"type\":\"date\",\"name\":\"Date\","
        "\"dataBinding\":{\"source\":\"date\"},"
        "\"transform\":{\"x\":0,\"y\":0,\"width\":100,\"height\":30}}";
    assert(validate(base("[" + date + "]"), kManifestCapabilityDateBasic) == LayoutError::kOk);

    std::string missing_text = text_object();
    const size_t text_at = missing_text.find(",\"text\":\"Hello\"");
    assert(text_at != std::string::npos);
    missing_text.erase(text_at, std::string(",\"text\":\"Hello\"").size());
    assert(validate(base("[" + missing_text + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    std::string missing_wave =
        "{\"id\":\"wave\",\"type\":\"wave\",\"name\":\"Wave\","
        "\"transform\":{\"x\":0,\"y\":0,\"width\":20,\"height\":20}}";
    assert(validate(base("[" + missing_wave + "]"), kManifestCapabilityWaveParametric) ==
           LayoutError::kUnsupportedProperty);

    std::string wrong_binding = digital;
    wrong_binding.replace(wrong_binding.find("\"source\":\"time\""),
                          std::string("\"source\":\"time\"").size(),
                          "\"source\":\"date\"");
    assert(validate(base("[" + wrong_binding + "]"), kManifestCapabilityClockDigital) ==
           LayoutError::kUnsupportedProperty);
}

void test_data_binding_format_tokens() {
    const std::string digital =
        "{\"id\":\"clock\",\"type\":\"digital-clock\",\"name\":\"Clock\","
        "\"dataBinding\":{\"source\":\"time\",\"format\":\"HH:mm:ss\"},"
        "\"transform\":{\"x\":0,\"y\":0,\"width\":100,\"height\":30}}";
    assert(validate(base("[" + digital + "]"), kManifestCapabilityClockDigital) ==
           LayoutError::kOk);

    std::string bad = digital;
    bad.replace(bad.find("HH:mm:ss"), 8, "HH:QQ:ss");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityClockDigital) ==
           LayoutError::kUnsupportedProperty);

    bad = digital;
    bad.replace(bad.find("HH:mm:ss"), 8, "HH:mm:ss\\n");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityClockDigital) ==
           LayoutError::kExpectedString);

    const std::string date =
        "{\"id\":\"date\",\"type\":\"date\",\"name\":\"Date\","
        "\"dataBinding\":{\"source\":\"date\",\"format\":\"ddd, DD MMM YYYY\"},"
        "\"transform\":{\"x\":0,\"y\":0,\"width\":100,\"height\":30}}";
    assert(validate(base("[" + date + "]"), kManifestCapabilityDateBasic) ==
           LayoutError::kOk);

    bad = date;
    bad.replace(bad.find("ddd, DD MMM YYYY"), 16, "ddd, DD MMM YY");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityDateBasic) ==
           LayoutError::kUnsupportedProperty);
}

void test_text_style_semantics() {
    std::string valid = text_object();
    valid.insert(valid.find("\"transform\""),
        "\"textStyle\":{\"fontFamily\":\"system-ui\",\"fontSize\":18,"
        "\"fontWeight\":600,\"letterSpacing\":0,\"scaleX\":1,\"scaleY\":1,"
        "\"fill\":\"#aAbB09\",\"textAlign\":\"center\"},");
    assert(validate(base("[" + valid + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kOk);

    std::string bad = valid;
    bad.replace(bad.find("system-ui"), 9, "Comic Sans");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    bad = valid;
    bad.replace(bad.find("\"fontSize\":18"), 13, "\"fontSize\":257");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    bad = valid;
    bad.replace(bad.find("\"fontWeight\":600"), 16, "\"fontWeight\":700");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    bad = valid;
    bad.insert(bad.find("\"textAlign\""), "\"width\":10,");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    bad = valid;
    bad.replace(bad.find("\"letterSpacing\":0"), 17, "\"letterSpacing\":1");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    bad = valid;
    bad.replace(bad.find("#aAbB09"), 7, "#xyzxyz");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    bad = valid;
    bad.insert(bad.find("\"textAlign\""), "\"scaleX\":2,");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kDuplicateField);
}

void test_style_semantics() {
    const std::string rounded =
        "{\"id\":\"shape1\",\"type\":\"shape\",\"name\":\"Rounded\","
        "\"shape\":\"rounded-rect\",\"style\":{\"fill\":\"#112233\","
        "\"stroke\":\"#AABBCC\",\"strokeWidth\":3,\"cornerRadius\":12},"
        "\"transform\":{\"x\":0,\"y\":0,\"width\":50,\"height\":30}}";
    assert(validate(base("[" + rounded + "]"), kManifestCapabilityShapeBasic) ==
           LayoutError::kOk);

    std::string bad = rounded;
    bad.replace(bad.find("\"strokeWidth\":3"), 15, "\"strokeWidth\":33");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityShapeBasic) ==
           LayoutError::kUnsupportedProperty);

    bad = rounded;
    bad.replace(bad.find("\"cornerRadius\":12"), 17, "\"cornerRadius\":256");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityShapeBasic) ==
           LayoutError::kUnsupportedProperty);

    bad = rounded;
    bad.insert(bad.find("\"cornerRadius\""), "\"backgroundColor\":\"#FFFFFF\",");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityShapeBasic) ==
           LayoutError::kUnsupportedProperty);

    std::string text_with_style = text_object();
    text_with_style.insert(text_with_style.find("\"transform\""),
        "\"style\":{\"fill\":\"#112233\"},");
    assert(validate(base("[" + text_with_style + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    text_with_style.insert(text_with_style.find("\"transform\""),
        "\"textStyle\":{\"fill\":\"#FFFFFF\"},");
    assert(validate(base("[" + text_with_style + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kOk);

    std::string wrong_stroke = text_object();
    wrong_stroke.insert(wrong_stroke.find("\"transform\""),
        "\"style\":{\"stroke\":\"#112233\"},");
    assert(validate(base("[" + wrong_stroke + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    std::string wrong_radius =
        "{\"id\":\"shape2\",\"type\":\"shape\",\"name\":\"Square\","
        "\"shape\":\"rect\",\"style\":{\"cornerRadius\":8},"
        "\"transform\":{\"x\":0,\"y\":0,\"width\":20,\"height\":20}}";
    assert(validate(base("[" + wrong_radius + "]"), kManifestCapabilityShapeBasic) ==
           LayoutError::kUnsupportedProperty);
}

void test_render_hints_semantics() {
    std::string valid = text_object();
    valid.insert(valid.find("\"transform\""),
        "\"renderHints\":{\"preferredUpdateMs\":100,\"staticLayer\":true,"
        "\"requiresAntialias\":false,\"requiresBitmap\":false},");
    assert(validate(base("[" + valid + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kOk);

    std::string bad = valid;
    bad.replace(bad.find("\"preferredUpdateMs\":100"), 23,
                "\"preferredUpdateMs\":99");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    bad = valid;
    bad.replace(bad.find("\"preferredUpdateMs\":100"), 23,
                "\"preferredUpdateMs\":100.5");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    bad = valid;
    bad.replace(bad.find("\"requiresBitmap\":false"), 22,
                "\"requiresBitmap\":true");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    bad = valid;
    bad.insert(bad.find("\"staticLayer\""), "\"unknownHint\":true,");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnknownField);

    bad = valid;
    bad.insert(bad.find("\"staticLayer\""), "\"staticLayer\":false,");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kDuplicateField);
}

void test_hand_config_semantics() {
    const std::string analog =
        "{\"id\":\"analog\",\"type\":\"analog-clock\",\"name\":\"Analog\","
        "\"handConfig\":{\"hour\":{\"length\":0,\"width\":0.25,\"tail\":0,"
        "\"color\":\"#112233\",\"visible\":true},"
        "\"minute\":{\"length\":72,\"width\":3,\"tail\":5},"
        "\"second\":{\"length\":100,\"width\":16,\"tail\":50},"
        "\"centerRadius\":12,\"centerColor\":\"#AABBCC\","
        "\"showOuterRing\":false,\"showHourTicks\":true},"
        "\"transform\":{\"x\":0,\"y\":0,\"width\":200,\"height\":200}}";
    assert(validate(base("[" + analog + "]"), kManifestCapabilityClockAnalog) ==
           LayoutError::kOk);

    std::string bad = analog;
    bad.replace(bad.find("\"length\":100"), 12, "\"length\":101");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityClockAnalog) ==
           LayoutError::kUnsupportedProperty);

    bad = analog;
    bad.replace(bad.find("\"width\":0.25"), 12, "\"width\":0.1");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityClockAnalog) ==
           LayoutError::kUnsupportedProperty);

    bad = analog;
    bad.replace(bad.find("\"centerRadius\":12"), 17, "\"centerRadius\":12.5");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityClockAnalog) ==
           LayoutError::kUnsupportedProperty);

    bad = analog;
    bad.replace(bad.find("#112233"), 7, "#GGGGGG");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityClockAnalog) ==
           LayoutError::kUnsupportedProperty);

    bad = analog;
    bad.insert(bad.find("\"tail\":0"), "\"unknown\":1,");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityClockAnalog) ==
           LayoutError::kUnknownField);

    bad = analog;
    bad.insert(bad.find("\"tail\":0"), "\"length\":10,");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityClockAnalog) ==
           LayoutError::kDuplicateField);

    std::string wrong_type = text_object();
    wrong_type.insert(wrong_type.find("\"transform\""), "\"handConfig\":{\"hour\":{}},");
    assert(validate(base("[" + wrong_type + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    std::string empty_on_text = text_object();
    empty_on_text.insert(empty_on_text.find("\"transform\""), "\"handConfig\":{},");
    assert(validate(base("[" + empty_on_text + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kOk);
}

void test_clock_mode_and_format_semantics() {
    const std::string digital =
        "{\"id\":\"clock\",\"type\":\"digital-clock\",\"name\":\"Clock\","
        "\"clockMode\":\"digital\",\"timeFormat\":\"12h\","
        "\"showSeconds\":true,\"showAmPm\":true,"
        "\"dataBinding\":{\"source\":\"time\"},"
        "\"transform\":{\"x\":0,\"y\":0,\"width\":100,\"height\":30}}";
    assert(validate(base("[" + digital + "]"), kManifestCapabilityClockDigital) ==
           LayoutError::kOk);

    std::string bad = digital;
    bad.replace(bad.find("\"clockMode\":\"digital\""), 21,
                "\"clockMode\":\"analog\"");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityClockDigital) ==
           LayoutError::kUnsupportedProperty);

    bad = digital;
    bad.replace(bad.find("\"clockMode\":\"digital\""), 21,
                "\"clockMode\":\"hybrid\"");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityClockDigital) ==
           LayoutError::kUnsupportedProperty);

    bad = digital;
    bad.replace(bad.find("\"timeFormat\":\"12h\""), 18,
                "\"timeFormat\":\"24-hour\"");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityClockDigital) ==
           LayoutError::kUnsupportedProperty);

    bad = digital;
    bad.erase(bad.find("\"timeFormat\":\"12h\","), 19);
    assert(validate(base("[" + bad + "]"), kManifestCapabilityClockDigital) ==
           LayoutError::kUnsupportedProperty);

    bad = digital;
    bad.replace(bad.find("\"showAmPm\":true"), 15, "\"showAmPm\":false");
    assert(validate(base("[" + bad + "]"), kManifestCapabilityClockDigital) ==
           LayoutError::kUnsupportedProperty);

    std::string twenty_four = digital;
    twenty_four.replace(twenty_four.find("\"timeFormat\":\"12h\""), 18,
                        "\"timeFormat\":\"24h\"");
    twenty_four.replace(twenty_four.find("\"showAmPm\":true"), 15,
                        "\"showAmPm\":false");
    assert(validate(base("[" + twenty_four + "]"), kManifestCapabilityClockDigital) ==
           LayoutError::kOk);

    std::string wrong_type = text_object();
    wrong_type.insert(wrong_type.find("\"transform\""), "\"showSeconds\":false,");
    assert(validate(base("[" + wrong_type + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    const std::string analog =
        "{\"id\":\"analog\",\"type\":\"analog-clock\",\"name\":\"Analog\","
        "\"clockMode\":\"analog\","
        "\"transform\":{\"x\":0,\"y\":0,\"width\":200,\"height\":200}}";
    assert(validate(base("[" + analog + "]"), kManifestCapabilityClockAnalog) ==
           LayoutError::kOk);
}

void test_text_content_limits() {
    std::string object = text_object();
    object.replace(object.find("\"Hello\""), 7, "\"" + std::string(256,'A') + "\"");
    assert(validate(base("[" + object + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kOk);

    object = text_object();
    object.replace(object.find("\"Hello\""), 7, "\"" + std::string(257,'A') + "\"");
    assert(validate(base("[" + object + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    object = text_object();
    object.replace(object.find("\"Hello\""), 7, "\"café\"");
    assert(validate(base("[" + object + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    object = text_object();
    object.replace(object.find("\"Hello\""), 7, "\"line\\nfeed\"");
    assert(validate(base("[" + object + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    object = text_object();
    object.replace(object.find("\"Hello\""), 7, "\"quote: \\\"\\u0041\"");
    assert(validate(base("[" + object + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kOk);
}

void test_duplicate_keys_and_type_order() {
    std::string duplicate = text_object();
    duplicate.insert(duplicate.find("\"transform\""), "\"name\":\"Second\",");
    assert(validate(base("[" + duplicate + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kDuplicateField);

    const std::string transform_duplicate =
        "{\"id\":\"x\",\"type\":\"text\",\"name\":\"X\","
        "\"transform\":{\"x\":1,\"x\":2,\"y\":1,\"width\":10,\"height\":10}}";
    assert(validate(base("[" + transform_duplicate + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kDuplicateField);

    const std::string shape_before_type =
        "{\"id\":\"shape1\",\"shape\":\"rounded-rect\","
        "\"type\":\"shape\",\"name\":\"Shape\","
        "\"transform\":{\"x\":0,\"y\":0,\"width\":20,\"height\":20}}";
    assert(validate(base("[" + shape_before_type + "]"), kManifestCapabilityShapeBasic) ==
           LayoutError::kOk);

    const std::string wave_before_type =
        "{\"id\":\"wave1\",\"waveConfig\":{\"lineCount\":8},"
        "\"type\":\"wave\",\"name\":\"Wave\","
        "\"transform\":{\"x\":0,\"y\":0,\"width\":20,\"height\":20}}";
    assert(validate(base("[" + wave_before_type + "]"), kManifestCapabilityWaveParametric) ==
           LayoutError::kOk);
}

void test_asset_dedup_and_unsupported_combinations() {
    ManifestAssetView asset{};
    std::strcpy(asset.asset_id, "asset_one");
    const std::string first =
        "{\"id\":\"photo1\",\"type\":\"image\",\"name\":\"Photo 1\","
        "\"assetId\":\"asset_one\",\"transform\":{\"x\":0,\"y\":0,\"width\":2,\"height\":2}}";
    const std::string second =
        "{\"id\":\"photo2\",\"type\":\"image\",\"name\":\"Photo 2\","
        "\"assetId\":\"asset_one\",\"transform\":{\"x\":2,\"y\":2,\"width\":2,\"height\":2}}";
    LayoutView view{};
    assert(validate(base("[" + first + "," + second + "]"), kManifestCapabilityImageRgb565,
                    &asset, 1, 128, 128, &view) == LayoutError::kOk);
    assert(view.object_count == 2 && view.referenced_asset_mask == 1);
    assert(view.objects[0].asset_index == 0 && view.objects[1].asset_index == 0);

    std::string non_image_asset = text_object();
    non_image_asset.insert(non_image_asset.find("\"transform\""), "\"assetId\":\"asset_one\",");
    assert(validate(base("[" + non_image_asset + "]"), kManifestCapabilityTextBasic,
                    &asset, 1) == LayoutError::kUnsupportedProperty);

    std::string children = text_object();
    children.insert(children.find("\"transform\""), "\"children\":[{}],");
    assert(validate(base("[" + children + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);

    std::string wrong_shape = text_object();
    wrong_shape.insert(wrong_shape.find("\"transform\""), "\"shape\":\"circle\",");
    assert(validate(base("[" + wrong_shape + "]"), kManifestCapabilityTextBasic) ==
           LayoutError::kUnsupportedProperty);
}

void test_r1_normalized_scene_fields() {
    const std::string shape =
        "{\"id\":\"shape1\",\"type\":\"shape\",\"name\":\"Shape\","
        "\"shape\":\"rect\",\"style\":{\"fill\":\"#FF0000\"},"
        "\"transform\":{\"x\":110.5,\"y\":109.5,\"width\":10.4,\"height\":10.4,"
        "\"rotation\":0,\"opacity\":1,\"anchor\":\"top-left\",\"zIndex\":-2}}";
    const std::string text =
        "{\"id\":\"label1\",\"type\":\"text\",\"name\":\"Label\","
        "\"text\":\"A\","
        "\"textStyle\":{\"fontFamily\":\"WFS Mono 5x7 v1\",\"textAlign\":\"center\","
        "\"fontWeight\":400,\"fontSize\":8,\"scaleX\":1,\"scaleY\":1,"
        "\"fill\":\"#FFFFFF\"},"
        "\"transform\":{\"x\":120.5,\"y\":100.5,\"width\":20.5,\"height\":16.5,"
        "\"rotation\":0,\"opacity\":1,\"anchor\":\"top-left\",\"zIndex\":3}}";
    LayoutView view{};
    const uint16_t capabilities =
        kManifestCapabilityTextBasic | kManifestCapabilityShapeBasic;
    assert(validate(base("[" + shape + "," + text + "]"), capabilities,
                    nullptr, 0, 128, 128, &view) == LayoutError::kOk);
    assert(view.background_rgb565 == 0x0842U);
    assert(view.object_count == 2U && view.objects != nullptr);

    std::fprintf(stderr, "R1 DEBUG ptr=%p count=%u type=%u shape=%u render=%d\\n",
        static_cast<const void*>(view.r1_objects), view.object_count,
        view.r1_objects == nullptr ? 0U : view.r1_objects[0].type_code,
        view.r1_objects == nullptr ? 0U : view.r1_objects[0].shape_code,
        view.r1_objects == nullptr ? 0 : view.r1_objects[0].r1_renderable ? 1 : 0);
    const R1LayoutObjectView& shape_view = view.r1_objects[0];
    assert(shape_view.type_code == 6U && shape_view.shape_code == 1U);
    assert(shape_view.x == 111 && shape_view.y == 110);
    assert(shape_view.width == 10 && shape_view.height == 10);
    assert(shape_view.z_index == -2 && shape_view.visible);
    assert(shape_view.color_rgb565 == 0xf800U && shape_view.r1_renderable);

    const R1LayoutObjectView& text_view = view.r1_objects[1];
    assert(text_view.type_code == 1U && text_view.r1_renderable);
    assert(text_view.x == 121 && text_view.y == 101);
    assert(text_view.width == 21 && text_view.height == 17);
    assert(text_view.z_index == 3 && text_view.visible);
    assert(text_view.color_rgb565 == 0xffffU);
    assert(text_view.text_scale == 1U && text_view.text_alignment == 1U);
    assert(text_view.text_length == 1U);
}

void test_r1_subset_marks_non_matching_objects() {
    std::string system_font = text_object();
    system_font.insert(system_font.find("\"text\":\"Hello\""),
        "\"textStyle\":{\"fontFamily\":\"system-ui\",\"fontSize\":16,"
        "\"fontWeight\":400,\"textAlign\":\"left\",\"fill\":\"#FFFFFF\"},");
    LayoutView view{};
    assert(validate(base("[" + system_font + "]"), kManifestCapabilityTextBasic,
                    nullptr, 0, 128, 128, &view) == LayoutError::kOk);
    assert(view.object_count == 1U);
    assert(!view.r1_objects[0].r1_renderable);

    std::string escaped_text = text_object();
    escaped_text.replace(escaped_text.find("\"Hello\""), 7, "\"A\\\\u0042\"");
    assert(validate(base("[" + escaped_text + "]"), kManifestCapabilityTextBasic,
                    nullptr, 0, 128, 128, &view) == LayoutError::kOk);
    assert(!view.r1_objects[0].r1_renderable);
}

void test_r1_capture_does_not_narrow_general_layout_acceptance() {
    std::string tiny = text_object();
    const std::string transform = "\"width\":30,\"height\":12";
    const std::string tiny_transform = "\"width\":0.1,\"height\":0.1";
    const size_t pos = tiny.find(transform);
    assert(pos != std::string::npos);
    tiny.replace(pos, transform.size(), tiny_transform);
    LayoutView view{};
    assert(validate(base("[" + tiny + "]"), kManifestCapabilityTextBasic,
                    nullptr, 0, 128, 128, &view) == LayoutError::kOk);
    assert(view.object_count == 1U);
    assert(!view.r1_objects[0].r1_renderable);
}

void test_failure_clears_output() {
    LayoutView view{};
    view.object_count = 77;
    view.actual_capabilities = 0xffff;
    assert(validate(base("[" + text_object("same") + "," + text_object("same") + "]"),
                    kManifestCapabilityTextBasic, nullptr, 0, 128, 128, &view) ==
           LayoutError::kDuplicateObjectId);
    assert(view.object_count == 0 && view.actual_capabilities == 0 &&
           view.objects == nullptr && view.referenced_asset_mask == 0);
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
    test_wave_config_ranges_and_types();
    test_required_type_properties();
    test_data_binding_format_tokens();
    test_text_style_semantics();
    test_style_semantics();
    test_render_hints_semantics();
    test_hand_config_semantics();
    test_clock_mode_and_format_semantics();
    test_text_content_limits();
    test_duplicate_keys_and_type_order();
    test_asset_dedup_and_unsupported_combinations();
    test_r1_normalized_scene_fields();
    test_r1_subset_marks_non_matching_objects();
    test_r1_capture_does_not_narrow_general_layout_acceptance();
    test_failure_clears_output();
    test_syntax_and_depth();
    std::cout << "WFS1 layout validator tests: PASS\n";
    return 0;
}
