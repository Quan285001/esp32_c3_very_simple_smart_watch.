#include "wfs1_manifest_validator.h"
#include "wfs1_package_reader.h"

#include <openssl/evp.h>

#include <cassert>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

using namespace watch::wfs::v1;

namespace {

bool fail_sha256(const uint8_t*, size_t, uint8_t[32], void*) {
    return false;
}

bool sha256(const uint8_t* data, size_t length, uint8_t output[32], void*) {
    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    if (ctx == nullptr) return false;
    unsigned int size = 0;
    const bool ok = EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr) == 1 &&
                    EVP_DigestUpdate(ctx, data, length) == 1 &&
                    EVP_DigestFinal_ex(ctx, output, &size) == 1 && size == 32;
    EVP_MD_CTX_free(ctx);
    return ok;
}

std::string hex(const uint8_t* data, size_t length) {
    static const char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(length * 2);
    for (size_t i = 0; i < length; ++i) {
        out.push_back(digits[data[i] >> 4]);
        out.push_back(digits[data[i] & 0x0f]);
    }
    return out;
}

std::string digest_hex(const std::vector<uint8_t>& data) {
    uint8_t digest[32]{};
    assert(sha256(data.data(), data.size(), digest, nullptr));
    return hex(digest, sizeof(digest));
}

void write_u16(std::vector<uint8_t>& out, size_t offset, uint16_t value) {
    out[offset] = static_cast<uint8_t>(value);
    out[offset + 1] = static_cast<uint8_t>(value >> 8);
}

void write_u32(std::vector<uint8_t>& out, size_t offset, uint32_t value) {
    out[offset] = static_cast<uint8_t>(value);
    out[offset + 1] = static_cast<uint8_t>(value >> 8);
    out[offset + 2] = static_cast<uint8_t>(value >> 16);
    out[offset + 3] = static_cast<uint8_t>(value >> 24);
}

std::vector<uint8_t> make_package(const std::string& manifest,
                                  const std::string& layout,
                                  const std::vector<uint8_t>& assets,
                                  uint16_t asset_count) {
    const size_t payload_size = manifest.size() + layout.size() + assets.size();
    std::vector<uint8_t> package(kPackageHeaderSize + payload_size, 0);
    package[0] = 'W'; package[1] = 'F'; package[2] = 'S'; package[3] = '1';
    write_u16(package, 4, 1);
    write_u16(package, 6, static_cast<uint16_t>(kPackageHeaderSize));
    write_u32(package, 8, static_cast<uint32_t>(manifest.size()));
    write_u32(package, 12, static_cast<uint32_t>(layout.size()));
    write_u16(package, 16, asset_count);
    write_u32(package, 20, static_cast<uint32_t>(payload_size));
    size_t cursor = kPackageHeaderSize;
    for (char c : manifest) package[cursor++] = static_cast<uint8_t>(c);
    for (char c : layout) package[cursor++] = static_cast<uint8_t>(c);
    for (uint8_t c : assets) package[cursor++] = c;
    uint8_t digest[32]{};
    assert(sha256(package.data() + kPackageHeaderSize, payload_size, digest, nullptr));
    for (size_t i = 0; i < sizeof(digest); ++i) package[24 + i] = digest[i];
    write_u32(package, 56, crc32_ieee(package.data(), 56));
    return package;
}

const std::vector<uint8_t> kPixels = {
    0x00, 0xf8, 0xe0, 0x07, 0x1f, 0x00, 0xff, 0xff
};

std::string make_one_asset_manifest(const std::string& layout,
                                    const std::string& asset_id = "asset_one",
                                    uint32_t offset = 0,
                                    const std::vector<uint8_t>& pixels = kPixels) {
    return "{\"packageFormatVersion\":1,\"designId\":\"design-one\","
           "\"name\":\"Test Face\",\"schemaVersion\":1,"
           "\"deviceProfileId\":\"esp32-c3-gc9a01-240\","
           "\"requiredCapabilities\":[\"image.rgb565\"],"
           "\"layoutSha256\":\"" + digest_hex(std::vector<uint8_t>(layout.begin(), layout.end())) + "\","
           "\"assets\":[{\"assetId\":\"" + asset_id + "\","
           "\"mediaType\":\"image/rgb565\",\"encoding\":\"rgb565le\","
           "\"width\":2,\"height\":2,\"byteLength\":" +
           std::to_string(pixels.size()) + ",\"offset\":" + std::to_string(offset) +
           ",\"sha256\":\"" + digest_hex(pixels) + "\"}]}";
}

std::string make_empty_manifest(const std::string& layout) {
    return "{\"packageFormatVersion\":1,\"designId\":\"design-empty\","
           "\"name\":\"Empty Face\",\"schemaVersion\":1,"
           "\"deviceProfileId\":\"esp32-c3-gc9a01-240\","
           "\"requiredCapabilities\":[\"text.basic\"],"
           "\"layoutSha256\":\"" + digest_hex(std::vector<uint8_t>(layout.begin(), layout.end())) +
           "\",\"assets\":[]}";
}

std::string make_empty_manifest_named(const std::string& layout,
                                        const std::string& design_id,
                                        const std::string& name) {
    return "{\"packageFormatVersion\":1,\"designId\":\"" + design_id +
           "\",\"name\":\"" + name + "\",\"schemaVersion\":1,"
           "\"deviceProfileId\":\"esp32-c3-gc9a01-240\","
           "\"requiredCapabilities\":[\"text.basic\"],"
           "\"layoutSha256\":\"" +
           digest_hex(std::vector<uint8_t>(layout.begin(), layout.end())) +
           "\",\"assets\":[]}";
}

std::string make_many_asset_manifest(const std::string& layout, size_t count,
                                     std::vector<uint8_t>* asset_data) {
    std::string manifest =
        "{\"packageFormatVersion\":1,\"designId\":\"design-many\","
        "\"name\":\"Many Assets\",\"schemaVersion\":1,"
        "\"deviceProfileId\":\"esp32-c3-gc9a01-240\","
        "\"requiredCapabilities\":[\"image.rgb565\"],"
        "\"layoutSha256\":\"" +
        digest_hex(std::vector<uint8_t>(layout.begin(), layout.end())) +
        "\",\"assets\":[";
    asset_data->clear();
    for (size_t i = 0; i < count; ++i) {
        if (i != 0) manifest += ",";
        const std::string id = "asset_" + std::to_string(i);
        const uint32_t offset = static_cast<uint32_t>(asset_data->size());
        manifest += "{\"assetId\":\"" + id +
            "\",\"mediaType\":\"image/rgb565\",\"encoding\":\"rgb565le\","
            "\"width\":2,\"height\":2,\"byteLength\":8,\"offset\":" +
            std::to_string(offset) + ",\"sha256\":\"" + digest_hex(kPixels) + "\"}";
        asset_data->insert(asset_data->end(), kPixels.begin(), kPixels.end());
    }
    manifest += "]}";
    return manifest;
}

ManifestError validate_bytes(const std::vector<uint8_t>& bytes,
                             ManifestView* output = nullptr,
                             size_t scratch_capacity = kWfsV1MaximumAssets,
                             uint8_t max_assets = static_cast<uint8_t>(kWfsV1MaximumAssets),
                             uint32_t max_manifest = 8192,
                             uint32_t max_layout = 16384) {
    PackageView package{};
    const PackageError envelope = parse_package(bytes.data(), bytes.size(), sha256, nullptr, &package);
    if (envelope != PackageError::kOk) {
        std::cerr << "Unexpected envelope error: " << package_error_name(envelope) << "\n";
        return ManifestError::kUnexpectedToken;
    }
    std::vector<ManifestAssetView> records(scratch_capacity);
    ManifestWorkspace workspace{
        records.empty() ? nullptr : records.data(), records.size()
    };
    ManifestView local{};
    ManifestLimits limits{};
    limits.max_assets = max_assets;
    limits.max_manifest_bytes = max_manifest;
    limits.max_layout_bytes = max_layout;
    const ManifestError result = validate_manifest(
        package, limits, sha256, nullptr, &workspace, &local);
    if (output != nullptr && result == ManifestError::kOk) *output = local;
    return result;
}

void expect(const std::string& label, const std::string& manifest,
            const std::string& layout, const std::vector<uint8_t>& assets,
            uint16_t header_count, ManifestError wanted,
            size_t scratch = kWfsV1MaximumAssets,
            uint8_t max_assets = static_cast<uint8_t>(kWfsV1MaximumAssets),
            uint32_t max_manifest = 8192,
            uint32_t max_layout = 16384) {
    const auto package = make_package(manifest, layout, assets, header_count);
    const auto actual = validate_bytes(package, nullptr, scratch, max_assets, max_manifest, max_layout);
    if (actual != wanted) {
        std::cerr << label << ": expected " << manifest_error_name(wanted)
                  << ", got " << manifest_error_name(actual) << "\n";
        std::abort();
    }
}

std::vector<uint8_t> read_file(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    assert(input.good());
    return std::vector<uint8_t>(
        std::istreambuf_iterator<char>(input),
        std::istreambuf_iterator<char>());
}

void test_three_golden_packages() {
    const char* paths[] = {
        "tests/fixtures/wfs-v1-golden.wfs",
        "tests/fixtures/wfs-v1-golden-image.wfs",
        "tests/fixtures/wfs-v1-golden-multi-image.wfs"
    };
    const uint16_t counts[] = {0, 1, 2};
    for (size_t i = 0; i < 3; ++i) {
        const auto bytes = read_file(paths[i]);
        PackageView package{};
        assert(parse_package(bytes.data(), bytes.size(), sha256, nullptr, &package) == PackageError::kOk);
        std::vector<ManifestAssetView> records(kWfsV1MaximumAssets);
        ManifestWorkspace workspace{records.data(), records.size()};
        ManifestView view{};
        assert(validate_manifest(package, ManifestLimits{}, sha256, nullptr, &workspace, &view) == ManifestError::kOk);
        assert(view.asset_count == counts[i]);
        assert(view.assets == (counts[i] == 0 ? nullptr : records.data()));
        if (counts[i] == 0) {
            assert((view.required_capabilities & kManifestCapabilityImageRgb565) == 0);
        } else {
            assert((view.required_capabilities & kManifestCapabilityImageRgb565) != 0);
        }
    }
}

void test_valid_empty_and_deduplicated_references() {
    const std::string empty_layout = "{\"objects\":[]}";
    expect("empty assets", make_empty_manifest(empty_layout), empty_layout, {}, 0, ManifestError::kOk);

    const std::string layout =
        "{\"objects\":[{\"assetId\":\"asset_one\"},{\"assetId\":\"asset_one\"}]}";
    expect("deduplicated references", make_one_asset_manifest(layout), layout,
           kPixels, 1, ManifestError::kOk);
}

void test_root_contract_rejections() {
    const std::string layout = "{\"objects\":[]}";
    const std::string valid = make_empty_manifest(layout);
    expect("duplicate escaped root key",
           valid.substr(0, valid.find("\"name\"")) +
           "\"design\\u0049d\":\"duplicate\"," +
           valid.substr(valid.find("\"name\"")),
           layout, {}, 0, ManifestError::kDuplicateField);
    std::string missing = valid;
    const size_t name = missing.find("\"name\":\"Empty Face\",");
    missing.erase(name, std::string("\"name\":\"Empty Face\",").size());
    expect("missing name", missing, layout, {}, 0, ManifestError::kMissingField);
    std::string unknown = valid;
    unknown.insert(1, "\"future\":0,");
    expect("malformed manifest JSON", "{\"packageFormatVersion\":1,}", layout, {},
           0, ManifestError::kJsonSyntax);
    std::string wrong_version = valid;
    wrong_version.replace(wrong_version.find("\"packageFormatVersion\":1") ,
                          std::string("\"packageFormatVersion\":1").size(),
                          "\"packageFormatVersion\":2");
    expect("unsupported package version", wrong_version, layout, {}, 0,
           ManifestError::kUnsupportedPackageVersion);
    std::string overflowing_number = valid;
    overflowing_number.replace(overflowing_number.find("\"packageFormatVersion\":1"),
                               std::string("\"packageFormatVersion\":1").size(),
                               "\"packageFormatVersion\":184467440737095516160000");
    expect("integer overflow", overflowing_number, layout, {}, 0, ManifestError::kExpectedInteger);
    std::string wrong_profile = valid;
    wrong_profile.replace(wrong_profile.find("esp32-c3-gc9a01-240"),
                          std::string("esp32-c3-gc9a01-240").size(), "other-profile");
    expect("profile mismatch", wrong_profile, layout, {}, 0, ManifestError::kProfileMismatch);
    std::string bad_cap = valid;
    bad_cap.replace(bad_cap.find("text.basic"), 10, "unknown.cap");
    expect("unknown capability", bad_cap, layout, {}, 0, ManifestError::kInvalidCapability);
    std::string duplicate_cap = valid;
    duplicate_cap.replace(duplicate_cap.find("[\"text.basic\"]"),
                          std::string("[\"text.basic\"]").size(),
                          "[\"text.basic\",\"text.basic\"]");
    expect("duplicate capability", duplicate_cap, layout, {}, 0, ManifestError::kDuplicateCapability);
}

void test_asset_field_and_integrity_rejections() {
    const std::string layout = "{\"objects\":[]}";
    const std::string valid = make_one_asset_manifest(layout);
    auto mutate = [&](const std::string& label, const std::string& from,
                      const std::string& to, ManifestError error) {
        std::string changed = valid;
        const size_t at = changed.find(from);
        assert(at != std::string::npos);
        changed.replace(at, from.size(), to);
        expect(label, changed, layout, kPixels, 1, error);
    };
    mutate("invalid media type", "image/rgb565", "image/rgba8888", ManifestError::kInvalidMediaType);
    mutate("invalid encoding", "rgb565le", "rgb888le", ManifestError::kInvalidEncoding);
    mutate("zero width", "\"width\":2", "\"width\":0", ManifestError::kInvalidDimensions);
    mutate("oversized width", "\"width\":2", "\"width\":241", ManifestError::kInvalidDimensions);
    mutate("wrong byte length", "\"byteLength\":8", "\"byteLength\":7", ManifestError::kInvalidByteLength);
    mutate("bad offset", "\"offset\":0", "\"offset\":1", ManifestError::kInvalidOffset);
    mutate("bad asset hash", "c1aa0c589ca63fe0", "d1aa0c589ca63fe0", ManifestError::kHashMismatch);
    mutate("malformed asset hash", "c1aa0c589ca63fe0", "z1aa0c589ca63fe0", ManifestError::kInvalidHash);
    mutate("integer overflow in offset", "\"offset\":0", "\"offset\":4294967296", ManifestError::kExpectedInteger);
    mutate("missing image capability", "image.rgb565", "text.basic", ManifestError::kInvalidCapability);
    std::string unknown_asset_field = valid;
    const size_t asset_object = unknown_asset_field.find("{\"assetId\":");
    assert(asset_object != std::string::npos);
    unknown_asset_field.insert(asset_object + 1, "\"future\":0,");
    expect("unknown asset field", unknown_asset_field, layout, kPixels, 1,
           ManifestError::kUnknownField);
    std::string duplicate_asset_key = valid;
    const size_t width_field = duplicate_asset_key.find("\"width\":2");
    duplicate_asset_key.insert(width_field + std::string("\"width\":2").size(),
                               ",\"wi\\u0064th\":2");
    expect("duplicate escaped asset key", duplicate_asset_key, layout, kPixels, 1,
           ManifestError::kDuplicateField);
    const std::string layout_hash = digest_hex(std::vector<uint8_t>(layout.begin(), layout.end()));
    std::string wrong_layout_hash = layout_hash;
    wrong_layout_hash[0] = wrong_layout_hash[0] == '0' ? '1' : '0';
    mutate("bad layout hash", layout_hash, wrong_layout_hash, ManifestError::kHashMismatch);
}

void test_asset_count_scratch_and_range_rejections() {
    const std::string layout = "{\"objects\":[]}";
    const std::string one = make_one_asset_manifest(layout);
    expect("header count mismatch", one, layout, kPixels, 0, ManifestError::kAssetCountMismatch);
    expect("scratch too small", one, layout, kPixels, 1, ManifestError::kScratchTooSmall, 0);
    expect("device asset limit", one, layout, kPixels, 1, ManifestError::kTooManyAssets, 16, 0);
    expect("manifest size limit", one, layout, kPixels, 1, ManifestError::kManifestTooLarge, 16, 16, 1);
    expect("layout size limit", one, layout, kPixels, 1, ManifestError::kLayoutTooLarge, 16, 16, 8192, 1);

    std::vector<uint8_t> two_pixels = kPixels;
    two_pixels.insert(two_pixels.end(), kPixels.begin(), kPixels.end());
    std::string two = one;
    const std::string second = ",{\"assetId\":\"asset_two\",\"mediaType\":\"image/rgb565\","
        "\"encoding\":\"rgb565le\",\"width\":2,\"height\":2,\"byteLength\":8,"
        "\"offset\":8,\"sha256\":\"" + digest_hex(kPixels) + "\"}";
    const size_t end = two.find("}]}", two.find("\"assets\""));
    assert(end != std::string::npos);
    two.insert(end + 1, second);
    std::string duplicate = two;
    const size_t duplicate_id = duplicate.find("asset_two");
    assert(duplicate_id != std::string::npos);
    duplicate.replace(duplicate_id, 9, "asset_one");
    expect("duplicate asset id", duplicate, layout, two_pixels, 2, ManifestError::kDuplicateAssetId);
    std::string escaped_duplicate = two;
    const size_t escaped_id = escaped_duplicate.find("asset_two");
    escaped_duplicate.replace(escaped_id, 9, "asset\\u005fone");
    expect("escaped duplicate asset id", escaped_duplicate, layout, two_pixels, 2,
           ManifestError::kDuplicateAssetId);

    std::string overlap = two;
    const size_t offset = overlap.find("\"offset\":8");
    overlap.replace(offset, std::string("\"offset\":8").size(), "\"offset\":0");
    expect("overlapping ranges", overlap, layout, two_pixels, 2, ManifestError::kInvalidOffset);

    std::string gap = two;
    const size_t gap_offset = gap.find("\"offset\":8");
    gap.replace(gap_offset, std::string("\"offset\":8").size(), "\"offset\":9");
    expect("gap in asset region", gap, layout, two_pixels, 2, ManifestError::kInvalidOffset);
    std::vector<uint8_t> trailing = kPixels;
    trailing.push_back(0xaa);
    expect("trailing asset bytes", one, layout, trailing, 1,
           ManifestError::kAssetDataLengthMismatch);
}

void test_manifest_size_exact_boundary() {
    const std::string layout = "{\"objects\":[]}";
    const std::string base = make_empty_manifest(layout);
    assert(base.size() < 8192);
    std::string exact = base;
    exact.append(8192 - exact.size(), ' ');
    expect("manifest exactly at configured limit", exact, layout, {}, 0,
           ManifestError::kOk, kWfsV1MaximumAssets, 16, 8192, 16384);
    exact.push_back(' ');
    expect("manifest one byte over configured limit", exact, layout, {}, 0,
           ManifestError::kManifestTooLarge, kWfsV1MaximumAssets, 16, 8192, 16384);
}

void test_asset_capacity_boundaries() {
    const std::string layout = "{\"objects\":[]}";
    std::vector<uint8_t> assets;
    const std::string sixteen = make_many_asset_manifest(layout, 16, &assets);
    expect("16 assets with exact scratch", sixteen, layout, assets, 16,
           ManifestError::kOk, 16, 16);
    expect("16 assets with one-short scratch", sixteen, layout, assets, 16,
           ManifestError::kScratchTooSmall, 15, 16);

    const std::string seventeen = make_many_asset_manifest(layout, 17, &assets);
    expect("17 assets exceeds protocol maximum", seventeen, layout, assets, 17,
           ManifestError::kTooManyAssets, 16, 16);
}

void test_string_length_boundaries() {
    const std::string layout = "{\"objects\":[]}";
    const std::string id64(64, 'd');
    const std::string id65(65, 'd');
    expect("design id 64 characters", make_empty_manifest_named(layout, id64, "Face"),
           layout, {}, 0, ManifestError::kOk);
    expect("design id 65 characters", make_empty_manifest_named(layout, id65, "Face"),
           layout, {}, 0, ManifestError::kInvalidDesignId);

    const std::string asset_id64(64, 'a');
    const std::string asset_id65(65, 'a');
    expect("asset id 64 characters",
           make_one_asset_manifest(layout, asset_id64), layout, kPixels, 1,
           ManifestError::kOk);
    expect("asset id 65 characters",
           make_one_asset_manifest(layout, asset_id65), layout, kPixels, 1,
           ManifestError::kInvalidAssetId);

    const std::string name80(80, 'N');
    const std::string name81(81, 'N');
    expect("name 80 codepoints", make_empty_manifest_named(layout, "design", name80),
           layout, {}, 0, ManifestError::kOk);
    expect("name 81 codepoints", make_empty_manifest_named(layout, "design", name81),
           layout, {}, 0, ManifestError::kInvalidName);

    const std::string emoji = "\\uD83D\\uDE00";
    const std::string unicode80 = std::string(79, 'A') + emoji;
    const std::string unicode81 = std::string(80, 'A') + emoji;
    expect("name 80 codepoints including surrogate pair",
           make_empty_manifest_named(layout, "design", unicode80), layout, {}, 0,
           ManifestError::kOk);
    expect("name 81 codepoints including surrogate pair",
           make_empty_manifest_named(layout, "design", unicode81), layout, {}, 0,
           ManifestError::kInvalidName);
}

void test_repeated_validation_after_failures() {
    const std::string layout = "{\"objects\":[]}";
    const std::string valid_manifest = make_one_asset_manifest(layout);
    std::string invalid_manifest = valid_manifest;
    const std::string asset_hash = digest_hex(kPixels);
    const size_t hash_at = invalid_manifest.rfind(asset_hash);
    assert(hash_at != std::string::npos);
    invalid_manifest[hash_at] = invalid_manifest[hash_at] == '0' ? '1' : '0';

    std::vector<ManifestAssetView> records(kWfsV1MaximumAssets);
    ManifestWorkspace workspace{records.data(), records.size()};
    ManifestLimits limits{};
    for (size_t i = 0; i < 100; ++i) {
        const auto invalid_bytes = make_package(invalid_manifest, layout, kPixels, 1);
        PackageView package{};
        assert(parse_package(invalid_bytes.data(), invalid_bytes.size(),
                             sha256, nullptr, &package) == PackageError::kOk);
        ManifestView output{};
        assert(validate_manifest(package, limits, sha256, nullptr,
                                 &workspace, &output) == ManifestError::kHashMismatch);
        assert(output.asset_count == 0 && output.assets == nullptr &&
               output.design_id_json == nullptr);
        assert(records[0].asset_id[0] == '\0');

        const auto valid_bytes = make_package(valid_manifest, layout, kPixels, 1);
        assert(parse_package(valid_bytes.data(), valid_bytes.size(),
                             sha256, nullptr, &package) == PackageError::kOk);
        assert(validate_manifest(package, limits, sha256, nullptr,
                                 &workspace, &output) == ManifestError::kOk);
        assert(output.asset_count == 1 && output.assets == records.data());
    }
}

void test_manifest_truncated_at_every_byte_boundary() {
    const std::string layout = "{\"objects\":[]}";
    const std::string valid = make_empty_manifest(layout);
    for (size_t cut = 1; cut < valid.size(); ++cut) {
        const std::string truncated = valid.substr(0, cut);
        expect("manifest truncated at byte boundary", truncated, layout, {}, 0,
               ManifestError::kJsonSyntax);
    }
}

void test_hash_callback_failure() {
    const std::string layout = "{\"objects\":[]}";
    const auto bytes = make_package(make_empty_manifest(layout), layout, {}, 0);
    PackageView package{};
    assert(parse_package(bytes.data(), bytes.size(), sha256, nullptr, &package) == PackageError::kOk);
    ManifestWorkspace workspace{};
    ManifestView output{};
    assert(validate_manifest(package, ManifestLimits{}, fail_sha256, nullptr,
                             &workspace, &output) == ManifestError::kSha256Failure);
    assert(output.design_id_json == nullptr && output.asset_count == 0);
}

void test_output_is_empty_on_failure() {
    const std::string layout = "{\"objects\":[]}";
    const auto bytes = make_package(make_empty_manifest(layout), layout, {}, 1);
    PackageView package{};
    assert(parse_package(bytes.data(), bytes.size(), sha256, nullptr, &package) == PackageError::kOk);
    std::vector<ManifestAssetView> records(2);
    ManifestWorkspace workspace{records.data(), records.size()};
    ManifestView output{};
    output.asset_count = 99;
    assert(validate_manifest(package, ManifestLimits{}, sha256, nullptr, &workspace, &output) ==
           ManifestError::kAssetCountMismatch);
    assert(output.asset_count == 0 && output.assets == nullptr && output.design_id_json == nullptr);
}

}  // namespace

int main() {
    test_three_golden_packages();
    test_valid_empty_and_deduplicated_references();
    test_root_contract_rejections();
    test_asset_field_and_integrity_rejections();
    test_asset_count_scratch_and_range_rejections();
    test_manifest_size_exact_boundary();
    test_asset_capacity_boundaries();
    test_string_length_boundaries();
    test_repeated_validation_after_failures();
    test_manifest_truncated_at_every_byte_boundary();
    test_hash_callback_failure();
    test_output_is_empty_on_failure();
    std::cout << "WFS1 manifest validator tests: PASS\n";
    return 0;
}
