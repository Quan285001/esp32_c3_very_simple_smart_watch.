#include "wfs1_manifest_validator.h"

#include "wfs1_json_validator.h"

#include <cstring>
#include <limits>

namespace watch::wfs::v1 {
namespace {

struct StringToken {
    const uint8_t* content = nullptr;
    size_t length = 0;
    const uint8_t* quoted = nullptr;
    size_t quoted_length = 0;
};

bool is_hex(uint8_t c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
           (c >= 'A' && c <= 'F');
}

uint8_t hex_value(uint8_t c) {
    if (c >= '0' && c <= '9') return static_cast<uint8_t>(c - '0');
    if (c >= 'a' && c <= 'f') return static_cast<uint8_t>(c - 'a' + 10);
    return static_cast<uint8_t>(c - 'A' + 10);
}

class ManifestParser {
public:
    ManifestParser(const PackageView& package, const ManifestLimits& limits,
                   Sha256Function sha256,
                   PackageSha256RangeFunction sha256_range,
                   uint8_t* range_scratch, size_t range_scratch_capacity,
                   void* sha_context, ManifestWorkspace& workspace)
        : package_(package), limits_(limits), sha256_(sha256),
          sha256_range_(sha256_range), range_scratch_(range_scratch),
          range_scratch_capacity_(range_scratch_capacity),
          sha_context_(sha_context), workspace_(workspace),
          data_(package.manifest_json), length_(package.manifest_length) {}

    ManifestError run(ManifestView* output) {
        if (data_ == nullptr || length_ == 0) return ManifestError::kNullInput;
        if (length_ > limits_.max_manifest_bytes) return ManifestError::kManifestTooLarge;
        if (package_.layout_length > limits_.max_layout_bytes) return ManifestError::kLayoutTooLarge;
        if (limits_.expected_profile_id == nullptr || limits_.max_assets > kWfsV1MaximumAssets ||
            limits_.max_bitmap_width == 0 || limits_.max_bitmap_height == 0) {
            return ManifestError::kUnexpectedToken;
        }
        const JsonValidationResult syntax = validate_json_syntax(data_, length_);
        if (!syntax.ok()) return ManifestError::kJsonSyntax;

        skip_ws();
        if (!consume('{')) return ManifestError::kExpectedObject;
        uint16_t seen = 0;
        skip_ws();
        if (!consume('}')) {
            while (true) {
                StringToken key{};
                if (!parse_string(&key)) return ManifestError::kExpectedString;
                char key_text[32]{};
                if (!decode_ascii(key, key_text, sizeof(key_text))) {
                    return ManifestError::kUnknownField;
                }
                skip_ws();
                if (!consume(':')) return ManifestError::kUnexpectedToken;
                skip_ws();

                uint16_t bit = 0;
                if (equals(key_text, "packageFormatVersion")) {
                    bit = 1U << 0;
                    uint32_t value = 0;
                    if (!parse_u32(&value)) return ManifestError::kExpectedInteger;
                    if (value != 1) return ManifestError::kUnsupportedPackageVersion;
                } else if (equals(key_text, "designId")) {
                    bit = 1U << 1;
                    if (!parse_string(&design_id_)) return ManifestError::kExpectedString;
                    if (codepoint_count(design_id_) == 0 || codepoint_count(design_id_) > 64) {
                        return ManifestError::kInvalidDesignId;
                    }
                } else if (equals(key_text, "name")) {
                    bit = 1U << 2;
                    if (!parse_string(&name_)) return ManifestError::kExpectedString;
                    if (codepoint_count(name_) == 0 || codepoint_count(name_) > 80) {
                        return ManifestError::kInvalidName;
                    }
                } else if (equals(key_text, "schemaVersion")) {
                    bit = 1U << 3;
                    uint32_t value = 0;
                    if (!parse_u32(&value)) return ManifestError::kExpectedInteger;
                    if (value != 1) return ManifestError::kUnsupportedSchemaVersion;
                } else if (equals(key_text, "deviceProfileId")) {
                    bit = 1U << 4;
                    StringToken value{};
                    char profile[65]{};
                    if (!parse_string(&value)) return ManifestError::kExpectedString;
                    if (!decode_ascii(value, profile, sizeof(profile)) ||
                        std::strcmp(profile, limits_.expected_profile_id) != 0) {
                        return ManifestError::kProfileMismatch;
                    }
                } else if (equals(key_text, "requiredCapabilities")) {
                    bit = 1U << 5;
                    const ManifestError error = parse_capabilities();
                    if (error != ManifestError::kOk) return error;
                } else if (equals(key_text, "layoutSha256")) {
                    bit = 1U << 6;
                    if (!parse_string(&layout_hash_)) return ManifestError::kExpectedString;
                    if (!is_sha256_hex(layout_hash_)) return ManifestError::kInvalidHash;
                } else if (equals(key_text, "assets")) {
                    bit = 1U << 7;
                    const ManifestError error = parse_assets();
                    if (error != ManifestError::kOk) return error;
                } else {
                    return ManifestError::kUnknownField;
                }

                if ((seen & bit) != 0) return ManifestError::kDuplicateField;
                seen = static_cast<uint16_t>(seen | bit);
                skip_ws();
                if (consume('}')) break;
                if (!consume(',')) return ManifestError::kUnexpectedToken;
                skip_ws();
            }
        }
        if (seen != 0xffU) return ManifestError::kMissingField;
        if (asset_count_ != package_.asset_count) return ManifestError::kAssetCountMismatch;
        const uint16_t image_capability = kManifestCapabilityImageRgb565;
        if ((asset_count_ != 0) != ((capabilities_ & image_capability) != 0)) {
            return ManifestError::kInvalidCapability;
        }
        const bool streamed_source = package_.source.read_at != nullptr;
        if ((!streamed_source && sha256_ == nullptr) ||
            (streamed_source && sha256_range_ == nullptr)) {
            return ManifestError::kSha256Unavailable;
        }

        uint8_t digest[32]{};
        if (streamed_source) {
            if (sha256_range_(
                    package_.source, package_.layout_offset,
                    package_.layout_length, digest, range_scratch_,
                    range_scratch_capacity_, sha_context_) !=
                PackageRangeHashError::kOk) {
                return ManifestError::kSha256Failure;
            }
        } else if (!sha256_(
                       package_.layout_json, package_.layout_length,
                       digest, sha_context_)) {
            return ManifestError::kSha256Failure;
        }
        if (!digest_matches_hex(digest, layout_hash_)) return ManifestError::kHashMismatch;

        uint64_t expected_offset = 0;
        for (uint16_t i = 0; i < asset_count_; ++i) {
            ManifestAssetView& asset = workspace_.assets[i];
            if (asset.offset != expected_offset) return ManifestError::kInvalidOffset;
            const uint64_t end = static_cast<uint64_t>(asset.offset) + asset.byte_length;
            if (end > package_.asset_data_length) return ManifestError::kInvalidOffset;
            if (package_.asset_data != nullptr) {
                if (sha256_ == nullptr ||
                    !sha256_(package_.asset_data + asset.offset,
                             asset.byte_length, digest, sha_context_)) {
                    return ManifestError::kSha256Failure;
                }
            } else if (streamed_source) {
                if (sha256_range_(
                        package_.source,
                        package_.asset_data_offset + asset.offset,
                        asset.byte_length, digest, range_scratch_,
                        range_scratch_capacity_, sha_context_) !=
                    PackageRangeHashError::kOk) {
                    return ManifestError::kSha256Failure;
                }
            } else {
                return ManifestError::kNullInput;
            }
            StringToken hash_token{asset.sha256_hex, 64, nullptr, 0};
            if (!digest_matches_hex(digest, hash_token)) return ManifestError::kHashMismatch;
            expected_offset = end;
        }
        if (expected_offset != package_.asset_data_length) {
            return ManifestError::kAssetDataLengthMismatch;
        }

        output->design_id_json = design_id_.quoted;
        output->design_id_json_length = design_id_.quoted_length;
        output->name_json = name_.quoted;
        output->name_json_length = name_.quoted_length;
        output->required_capabilities = capabilities_;
        output->asset_count = asset_count_;
        output->assets = asset_count_ == 0 ? nullptr : workspace_.assets;
        return ManifestError::kOk;
    }

private:
    static bool equals(const char* left, const char* right) {
        return std::strcmp(left, right) == 0;
    }

    void skip_ws() {
        while (position_ < length_) {
            const uint8_t c = data_[position_];
            if (c != 0x20 && c != 0x09 && c != 0x0a && c != 0x0d) break;
            ++position_;
        }
    }

    bool consume(uint8_t expected) {
        if (position_ >= length_ || data_[position_] != expected) return false;
        ++position_;
        return true;
    }

    bool parse_string(StringToken* token) {
        if (token == nullptr || !consume('"')) return false;
        const size_t content_start = position_;
        const size_t quoted_start = content_start - 1;
        while (position_ < length_) {
            const uint8_t c = data_[position_++];
            if (c == '"') {
                token->content = data_ + content_start;
                token->length = position_ - content_start - 1;
                token->quoted = data_ + quoted_start;
                token->quoted_length = position_ - quoted_start;
                return true;
            }
            if (c == '\\') {
                if (position_ >= length_) return false;
                const uint8_t escaped = data_[position_++];
                if (escaped == 'u') {
                    if (length_ - position_ < 4) return false;
                    position_ += 4;
                }
            }
        }
        return false;
    }

    bool decode_ascii(const StringToken& token, char* output, size_t capacity) const {
        if (output == nullptr || capacity == 0) return false;
        size_t out = 0;
        for (size_t i = 0; i < token.length; ++i) {
            uint8_t c = token.content[i];
            if (c == '\\') {
                if (++i >= token.length) return false;
                const uint8_t escaped = token.content[i];
                switch (escaped) {
                    case '"': c = '"'; break;
                    case '\\': c = '\\'; break;
                    case '/': c = '/'; break;
                    case 'b': c = '\b'; break;
                    case 'f': c = '\f'; break;
                    case 'n': c = '\n'; break;
                    case 'r': c = '\r'; break;
                    case 't': c = '\t'; break;
                    case 'u': {
                        if (token.length - i - 1 < 4) return false;
                        uint16_t value = 0;
                        for (uint8_t n = 0; n < 4; ++n) {
                            const uint8_t h = token.content[++i];
                            if (!is_hex(h)) return false;
                            value = static_cast<uint16_t>((value << 4U) | hex_value(h));
                        }
                        if (value > 0x7fU) return false;
                        c = static_cast<uint8_t>(value);
                        break;
                    }
                    default: return false;
                }
            } else if (c >= 0x80U) {
                return false;
            }
            if (c == 0) return false;
            if (out + 1 >= capacity) return false;
            output[out++] = static_cast<char>(c);
        }
        output[out] = '\0';
        return true;
    }

    size_t codepoint_count(const StringToken& token) const {
        size_t count = 0;
        for (size_t i = 0; i < token.length; ++i) {
            const uint8_t c = token.content[i];
            if (c == '\\') {
                if (++i >= token.length) return 0;
                if (token.content[i] == 'u') {
                    if (token.length - i - 1 < 4) return 0;
                    uint16_t first = 0;
                    for (uint8_t n = 0; n < 4; ++n) {
                        const uint8_t h = token.content[++i];
                        if (!is_hex(h)) return 0;
                        first = static_cast<uint16_t>((first << 4U) | hex_value(h));
                    }
                    if (first >= 0xd800U && first <= 0xdbffU) {
                        if (token.length - i - 1 < 6 ||
                            token.content[i + 1] != '\\' ||
                            token.content[i + 2] != 'u') return 0;
                        i += 2;
                        for (uint8_t n = 0; n < 4; ++n) {
                            if (!is_hex(token.content[++i])) return 0;
                        }
                    }
                }
                ++count;
            } else if ((c & 0xc0U) != 0x80U) {
                ++count;
            }
        }
        return count;
    }

    bool parse_u32(uint32_t* output) {
        if (output == nullptr || position_ >= length_ ||
            data_[position_] < '0' || data_[position_] > '9') return false;
        uint64_t value = 0;
        while (position_ < length_ && data_[position_] >= '0' && data_[position_] <= '9') {
            const uint32_t digit = static_cast<uint32_t>(data_[position_] - '0');
            if (value > (std::numeric_limits<uint32_t>::max() - digit) / 10U) return false;
            value = value * 10U + digit;
            ++position_;
        }
        *output = static_cast<uint32_t>(value);
        return true;
    }

    bool is_sha256_hex(const StringToken& token) const {
        if (token.length != 64) return false;
        for (size_t i = 0; i < token.length; ++i) {
            if (!is_hex(token.content[i])) return false;
        }
        return true;
    }

    bool digest_matches_hex(const uint8_t digest[32], const StringToken& token) const {
        if (!is_sha256_hex(token)) return false;
        for (size_t i = 0; i < 32; ++i) {
            const uint8_t expected = static_cast<uint8_t>(
                (hex_value(token.content[i * 2]) << 4U) |
                hex_value(token.content[i * 2 + 1]));
            if (digest[i] != expected) return false;
        }
        return true;
    }

    ManifestError parse_capabilities() {
        if (!consume('[')) return ManifestError::kExpectedArray;
        skip_ws();
        if (consume(']')) return ManifestError::kOk;
        while (true) {
            StringToken value{};
            if (!parse_string(&value)) return ManifestError::kExpectedString;
            char capability[40]{};
            if (!decode_ascii(value, capability, sizeof(capability))) {
                return ManifestError::kInvalidCapability;
            }
            struct CapabilityName {
                const char* name;
                uint16_t bit;
            };
            const CapabilityName names[] = {
                {"text.basic", kManifestCapabilityTextBasic},
                {"clock.digital", kManifestCapabilityClockDigital},
                {"clock.analog", kManifestCapabilityClockAnalog},
                {"date.basic", kManifestCapabilityDateBasic},
                {"weather.temperature", kManifestCapabilityWeatherTemperature},
                {"shape.basic", kManifestCapabilityShapeBasic},
                {"image.rgb565", kManifestCapabilityImageRgb565},
                {"wave.parametric", kManifestCapabilityWaveParametric},
                {"weather.condition", kManifestCapabilityWeatherCondition}
            };
            uint16_t bit = 0;
            for (const CapabilityName& entry : names) {
                if (equals(capability, entry.name)) bit = entry.bit;
            }
            if (bit == 0) return ManifestError::kInvalidCapability;
            if ((capabilities_ & bit) != 0) return ManifestError::kDuplicateCapability;
            if (capability_count_ >= 9) return ManifestError::kTooManyCapabilities;
            capabilities_ = static_cast<uint16_t>(capabilities_ | bit);
            ++capability_count_;
            skip_ws();
            if (consume(']')) return ManifestError::kOk;
            if (!consume(',')) return ManifestError::kUnexpectedToken;
            skip_ws();
        }
    }

    ManifestError parse_assets() {
        if (!consume('[')) return ManifestError::kExpectedArray;
        skip_ws();
        if (consume(']')) return ManifestError::kOk;
        while (true) {
            if (asset_count_ >= limits_.max_assets ||
                asset_count_ >= kWfsV1MaximumAssets) return ManifestError::kTooManyAssets;
            if (workspace_.assets == nullptr ||
                asset_count_ >= workspace_.asset_capacity) return ManifestError::kScratchTooSmall;
            ManifestAssetView asset{};
            const ManifestError error = parse_asset(&asset);
            if (error != ManifestError::kOk) return error;
            for (uint16_t i = 0; i < asset_count_; ++i) {
                if (std::strcmp(workspace_.assets[i].asset_id, asset.asset_id) == 0) {
                    return ManifestError::kDuplicateAssetId;
                }
            }
            workspace_.assets[asset_count_++] = asset;
            skip_ws();
            if (consume(']')) return ManifestError::kOk;
            if (!consume(',')) return ManifestError::kUnexpectedToken;
            skip_ws();
        }
    }

    ManifestError parse_asset(ManifestAssetView* output) {
        if (!consume('{')) return ManifestError::kExpectedObject;
        uint16_t seen = 0;
        ManifestAssetView asset{};
        skip_ws();
        if (!consume('}')) {
            while (true) {
                StringToken key{};
                if (!parse_string(&key)) return ManifestError::kExpectedString;
                char key_text[24]{};
                if (!decode_ascii(key, key_text, sizeof(key_text))) return ManifestError::kUnknownField;
                skip_ws();
                if (!consume(':')) return ManifestError::kUnexpectedToken;
                skip_ws();
                uint16_t bit = 0;
                if (equals(key_text, "assetId")) {
                    bit = 1U << 0;
                    StringToken value{};
                    if (!parse_string(&value) ||
                        !decode_ascii(value, asset.asset_id, sizeof(asset.asset_id))) {
                        return ManifestError::kInvalidAssetId;
                    }
                    const size_t id_length = std::strlen(asset.asset_id);
                    if (id_length == 0 || id_length > 64) return ManifestError::kInvalidAssetId;
                    for (size_t i = 0; i < id_length; ++i) {
                        const char c = asset.asset_id[i];
                        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                              (c >= '0' && c <= '9') || c == '_' || c == '-')) {
                            return ManifestError::kInvalidAssetId;
                        }
                    }
                } else if (equals(key_text, "mediaType")) {
                    bit = 1U << 1;
                    StringToken value{};
                    char text[24]{};
                    if (!parse_string(&value) || !decode_ascii(value, text, sizeof(text))) {
                        return ManifestError::kExpectedString;
                    }
                    if (!equals(text, "image/rgb565")) return ManifestError::kInvalidMediaType;
                } else if (equals(key_text, "encoding")) {
                    bit = 1U << 2;
                    StringToken value{};
                    char text[16]{};
                    if (!parse_string(&value) || !decode_ascii(value, text, sizeof(text))) {
                        return ManifestError::kExpectedString;
                    }
                    if (!equals(text, "rgb565le")) return ManifestError::kInvalidEncoding;
                } else if (equals(key_text, "width")) {
                    bit = 1U << 3;
                    uint32_t value = 0;
                    if (!parse_u32(&value)) return ManifestError::kExpectedInteger;
                    if (value == 0 || value > limits_.max_bitmap_width ||
                        value > std::numeric_limits<uint16_t>::max()) return ManifestError::kInvalidDimensions;
                    asset.width = static_cast<uint16_t>(value);
                } else if (equals(key_text, "height")) {
                    bit = 1U << 4;
                    uint32_t value = 0;
                    if (!parse_u32(&value)) return ManifestError::kExpectedInteger;
                    if (value == 0 || value > limits_.max_bitmap_height ||
                        value > std::numeric_limits<uint16_t>::max()) return ManifestError::kInvalidDimensions;
                    asset.height = static_cast<uint16_t>(value);
                } else if (equals(key_text, "byteLength")) {
                    bit = 1U << 5;
                    if (!parse_u32(&asset.byte_length)) return ManifestError::kExpectedInteger;
                } else if (equals(key_text, "offset")) {
                    bit = 1U << 6;
                    if (!parse_u32(&asset.offset)) return ManifestError::kExpectedInteger;
                } else if (equals(key_text, "sha256")) {
                    bit = 1U << 7;
                    StringToken value{};
                    if (!parse_string(&value)) return ManifestError::kExpectedString;
                    if (!is_sha256_hex(value)) return ManifestError::kInvalidHash;
                    asset.sha256_hex = value.content;
                } else {
                    return ManifestError::kUnknownField;
                }
                if ((seen & bit) != 0) return ManifestError::kDuplicateField;
                seen = static_cast<uint16_t>(seen | bit);
                skip_ws();
                if (consume('}')) break;
                if (!consume(',')) return ManifestError::kUnexpectedToken;
                skip_ws();
            }
        }
        if (seen != 0xffU) return ManifestError::kMissingField;
        const uint64_t expected_bytes =
            static_cast<uint64_t>(asset.width) * asset.height * 2U;
        if (expected_bytes == 0 || expected_bytes > std::numeric_limits<uint32_t>::max() ||
            asset.byte_length != expected_bytes) return ManifestError::kInvalidByteLength;
        *output = asset;
        return ManifestError::kOk;
    }

    const PackageView& package_;
    const ManifestLimits& limits_;
    Sha256Function sha256_;
    PackageSha256RangeFunction sha256_range_;
    uint8_t* range_scratch_;
    size_t range_scratch_capacity_;
    void* sha_context_;
    ManifestWorkspace& workspace_;
    const uint8_t* data_;
    size_t length_;
    size_t position_ = 0;
    StringToken design_id_{};
    StringToken name_{};
    StringToken layout_hash_{};
    uint16_t capabilities_ = 0;
    uint8_t capability_count_ = 0;
    uint16_t asset_count_ = 0;
};

}  // namespace

namespace {

ManifestError validate_manifest_impl(
    const PackageView& package,
    const ManifestLimits& limits,
    Sha256Function sha256,
    PackageSha256RangeFunction sha256_range,
    uint8_t* range_scratch,
    size_t range_scratch_capacity,
    void* sha256_context,
    ManifestWorkspace* workspace,
    ManifestView* output) {
    if (output == nullptr) return ManifestError::kNullOutput;
    *output = ManifestView{};
    if (workspace == nullptr) return ManifestError::kNullWorkspace;
    const bool streamed_source = package.source.read_at != nullptr;
    if (package.manifest_json == nullptr || package.layout_json == nullptr ||
        (package.asset_data == nullptr && package.asset_data_length != 0 &&
         !streamed_source)) {
        return ManifestError::kNullInput;
    }
    if ((!streamed_source && sha256 == nullptr) ||
        (streamed_source && sha256_range == nullptr)) {
        return ManifestError::kSha256Unavailable;
    }

    ManifestParser parser(
        package, limits, sha256, sha256_range, range_scratch,
        range_scratch_capacity, sha256_context, *workspace);
    const ManifestError result = parser.run(output);
    if (result != ManifestError::kOk) {
        *output = ManifestView{};
        if (workspace->assets != nullptr) {
            for (size_t i = 0; i < workspace->asset_capacity &&
                                i < kWfsV1MaximumAssets; ++i) {
                workspace->assets[i] = ManifestAssetView{};
            }
        }
    }
    return result;
}

}  // namespace

ManifestError validate_manifest(
    const PackageView& package,
    const ManifestLimits& limits,
    Sha256Function sha256,
    void* sha256_context,
    ManifestWorkspace* workspace,
    ManifestView* output) {
    return validate_manifest_impl(
        package, limits, sha256, nullptr, nullptr, 0, sha256_context,
        workspace, output);
}

ManifestError validate_manifest_stream(
    const PackageView& package,
    const ManifestLimits& limits,
    PackageSha256RangeFunction sha256_range,
    void* sha256_context,
    uint8_t* range_scratch,
    size_t range_scratch_capacity,
    ManifestWorkspace* workspace,
    ManifestView* output) {
    return validate_manifest_impl(
        package, limits, nullptr, sha256_range, range_scratch,
        range_scratch_capacity, sha256_context, workspace, output);
}

const char* manifest_error_name(ManifestError error) {
    switch (error) {
        case ManifestError::kOk: return "ok";
        case ManifestError::kNullInput: return "null_input";
        case ManifestError::kNullOutput: return "null_output";
        case ManifestError::kNullWorkspace: return "null_workspace";
        case ManifestError::kSha256Unavailable: return "sha256_unavailable";
        case ManifestError::kSha256Failure: return "sha256_failure";
        case ManifestError::kManifestTooLarge: return "manifest_too_large";
        case ManifestError::kLayoutTooLarge: return "layout_too_large";
        case ManifestError::kJsonSyntax: return "json_syntax";
        case ManifestError::kExpectedObject: return "expected_object";
        case ManifestError::kExpectedArray: return "expected_array";
        case ManifestError::kExpectedString: return "expected_string";
        case ManifestError::kExpectedInteger: return "expected_integer";
        case ManifestError::kUnexpectedToken: return "unexpected_token";
        case ManifestError::kUnknownField: return "unknown_field";
        case ManifestError::kDuplicateField: return "duplicate_field";
        case ManifestError::kMissingField: return "missing_field";
        case ManifestError::kUnsupportedPackageVersion: return "unsupported_package_version";
        case ManifestError::kUnsupportedSchemaVersion: return "unsupported_schema_version";
        case ManifestError::kInvalidDesignId: return "invalid_design_id";
        case ManifestError::kInvalidName: return "invalid_name";
        case ManifestError::kProfileMismatch: return "profile_mismatch";
        case ManifestError::kInvalidCapability: return "invalid_capability";
        case ManifestError::kDuplicateCapability: return "duplicate_capability";
        case ManifestError::kTooManyCapabilities: return "too_many_capabilities";
        case ManifestError::kTooManyAssets: return "too_many_assets";
        case ManifestError::kScratchTooSmall: return "scratch_too_small";
        case ManifestError::kAssetCountMismatch: return "asset_count_mismatch";
        case ManifestError::kInvalidAssetId: return "invalid_asset_id";
        case ManifestError::kDuplicateAssetId: return "duplicate_asset_id";
        case ManifestError::kInvalidMediaType: return "invalid_media_type";
        case ManifestError::kInvalidEncoding: return "invalid_encoding";
        case ManifestError::kInvalidDimensions: return "invalid_dimensions";
        case ManifestError::kInvalidByteLength: return "invalid_byte_length";
        case ManifestError::kInvalidHash: return "invalid_hash";
        case ManifestError::kHashMismatch: return "hash_mismatch";
        case ManifestError::kInvalidOffset: return "invalid_offset";
        case ManifestError::kAssetDataLengthMismatch: return "asset_data_length_mismatch";
    }
    return "unknown";
}

}  // namespace watch::wfs::v1
