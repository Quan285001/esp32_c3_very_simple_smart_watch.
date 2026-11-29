#include "wfs1_layout_validator.h"
#include "../rendering/rendering_feature_matrix.h"

#include "wfs1_json_validator.h"

#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace watch::wfs::v1 {
namespace {

struct Span {
    const uint8_t* data = nullptr;
    size_t length = 0;
    size_t offset = 0;
};

bool parse_rgb565_color(const char* color, uint16_t* output) {
    if (color == nullptr || output == nullptr || std::strlen(color) != 7U ||
        color[0] != '#') return false;
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    uint8_t rgb[3]{};
    for (size_t i = 0; i < 3U; ++i) {
        const int high = nibble(color[1U + i * 2U]);
        const int low = nibble(color[2U + i * 2U]);
        if (high < 0 || low < 0) return false;
        rgb[i] = static_cast<uint8_t>((high << 4) | low);
    }
    *output = static_cast<uint16_t>(
        (static_cast<uint16_t>(rgb[0] >> 3U) << 11U) |
        (static_cast<uint16_t>(rgb[1] >> 2U) << 5U) |
        static_cast<uint16_t>(rgb[2] >> 3U));
    return true;
}

bool parse_rgb565_span(const Span& value, uint16_t* output) {
    if (value.data == nullptr || value.length != 9U ||
        value.data[0] != '"' || value.data[8] != '"') return false;
    char color[8]{};
    std::memcpy(color, value.data + 1U, 7U);
    return parse_rgb565_color(color, output);
}

bool rounded_int16(double value, int16_t* output) {
    if (output == nullptr || !std::isfinite(value)) return false;
    const double rounded = std::round(value);
    if (rounded < static_cast<double>(std::numeric_limits<int16_t>::min()) ||
        rounded > static_cast<double>(std::numeric_limits<int16_t>::max())) {
        return false;
    }
    *output = static_cast<int16_t>(rounded);
    return true;
}

struct TransformCapture {
    int16_t x = 0;
    int16_t y = 0;
    int16_t width = 0;
    int16_t height = 0;
    int16_t z_index = 0;
    bool valid = false;
};

struct StyleCapture {
    bool has_fill = false;
    bool has_stroke = false;
    bool has_corner_radius = false;
    uint16_t corner_radius = 0U;
    uint16_t fill_rgb565 = 0U;
};

struct TextStyleCapture {
    bool has_fill = false;
    bool wfs_mono_font = false;
    bool supported_font_size = false;
    bool supported_font_weight = true;
    bool identity_scale = true;
    uint16_t fill_rgb565 = 0U;
    uint8_t scale = 1U;
    uint8_t alignment = 0U;
};

class Parser {
public:
    Parser(const uint8_t* data, size_t length) : data_(data), length_(length) {}

    size_t position() const { return pos_; }
    bool next_is(uint8_t c) const { return pos_ < length_ && data_[pos_] == c; }
    void skip_ws() {
        while (pos_ < length_ && (data_[pos_] == ' ' || data_[pos_] == '\t' ||
               data_[pos_] == '\r' || data_[pos_] == '\n')) ++pos_;
    }
    bool consume(uint8_t c) {
        if (pos_ >= length_ || data_[pos_] != c) return false;
        ++pos_;
        return true;
    }
    bool string(Span* out) {
        if (out == nullptr || !consume('"')) return false;
        const size_t start = pos_ - 1;
        while (pos_ < length_) {
            const uint8_t c = data_[pos_++];
            if (c == '"') {
                out->data = data_ + start;
                out->length = pos_ - start;
                out->offset = start;
                return true;
            }
            if (c == '\\' && pos_ < length_) ++pos_;
        }
        return false;
    }
    bool key(char* out, size_t capacity) {
        Span value{};
        if (!string(&value) || capacity == 0 || value.length < 2) return false;
        const size_t n = value.length - 2;
        if (n + 1 > capacity) return false;
        for (size_t i = 0; i < n; ++i) {
            const uint8_t c = value.data[i + 1];
            // Contract property names are emitted as plain ASCII by JSON.stringify.
            if (c < 0x21 || c > 0x7e || c == '\\') return false;
            out[i] = static_cast<char>(c);
        }
        out[n] = '\0';
        return true;
    }
    bool ascii_string(Span* out, char* decoded, size_t capacity) {
        if (!string(out) || capacity == 0 || out->length < 2) return false;
        const size_t n = out->length - 2;
        if (n + 1 > capacity) return false;
        for (size_t i = 0; i < n; ++i) {
            const uint8_t c = out->data[i + 1];
            // IDs/profile/asset IDs in the current exporter are canonical ASCII.
            if (c < 0x20 || c > 0x7e || c == '\\') return false;
            decoded[i] = static_cast<char>(c);
        }
        decoded[n] = '\0';
        return true;
    }
    bool number(double* value, bool* integer = nullptr) {
        if (value == nullptr || pos_ >= length_) return false;
        const size_t start = pos_;
        while (pos_ < length_) {
            const uint8_t c = data_[pos_];
            if ((c >= '0' && c <= '9') || c == '-' || c == '+' ||
                c == '.' || c == 'e' || c == 'E') ++pos_;
            else break;
        }
        const size_t n = pos_ - start;
        if (n == 0 || n >= 48) return false;
        char buffer[48]{};
        std::memcpy(buffer, data_ + start, n);
        errno = 0;
        char* end = nullptr;
        const double parsed = std::strtod(buffer, &end);
        if (errno == ERANGE || end != buffer + n || !std::isfinite(parsed)) return false;
        *value = parsed;
        if (integer != nullptr) *integer = std::strchr(buffer, '.') == nullptr &&
                                           std::strchr(buffer, 'e') == nullptr &&
                                           std::strchr(buffer, 'E') == nullptr;
        return true;
    }
    bool boolean(bool* value) {
        if (value == nullptr) return false;
        if (literal("true")) { *value = true; return true; }
        if (literal("false")) { *value = false; return true; }
        return false;
    }
    bool literal(const char* text) {
        const size_t n = std::strlen(text);
        if (length_ - pos_ < n || std::memcmp(data_ + pos_, text, n) != 0) return false;
        pos_ += n;
        return true;
    }
    bool skip_value(uint8_t depth = 0) {
        skip_ws();
        if (pos_ >= length_ || depth > kJsonMaximumNestingDepth) return false;
        const uint8_t c = data_[pos_];
        if (c == '"') { Span ignored{}; return string(&ignored); }
        if (c == '{' || c == '[') {
            const uint8_t close = c == '{' ? '}' : ']';
            ++pos_;
            skip_ws();
            if (consume(close)) return true;
            while (true) {
                if (c == '{') {
                    Span key_span{};
                    if (!string(&key_span)) return false;
                    skip_ws();
                    if (!consume(':')) return false;
                }
                if (!skip_value(static_cast<uint8_t>(depth + 1))) return false;
                skip_ws();
                if (consume(close)) return true;
                if (!consume(',')) return false;
                skip_ws();
            }
        }
        if (literal("true") || literal("false") || literal("null")) return true;
        double ignored = 0;
        return number(&ignored);
    }
    bool raw_equals(const Span& span, const Span& other) const {
        return span.length == other.length &&
               std::memcmp(span.data, other.data, span.length) == 0;
    }
    const uint8_t* data() const { return data_; }
    size_t length() const { return length_; }

private:
    const uint8_t* data_;
    size_t length_;
    size_t pos_ = 0;
};

bool in_range(double value, double low, double high) {
    return std::isfinite(value) && value >= low && value <= high;
}
bool hex_color(const Span& span) {
    if (span.length != 9 || span.data[1] != '#') return false;
    for (size_t i = 2; i < 8; ++i) {
        const uint8_t c = span.data[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
              (c >= 'A' && c <= 'F'))) return false;
    }
    return true;
}
bool valid_printable_ascii_json_string(const Span& span, size_t max_characters) {
    if (span.data == nullptr || span.length < 2 ||
        span.data[0] != '"' || span.data[span.length - 1] != '"') return false;
    size_t decoded_characters = 0;
    for (size_t i = 1; i + 1 < span.length;) {
        uint32_t codepoint = span.data[i++];
        if (codepoint == '\\') {
            if (i + 1 > span.length) return false;
            const uint8_t escaped = span.data[i++];
            if (escaped == '"' || escaped == '\\' || escaped == '/') {
                codepoint = escaped;
            } else if (escaped == 'u') {
                if (i + 4 > span.length - 1) return false;
                codepoint = 0;
                for (size_t digit = 0; digit < 4; ++digit) {
                    const uint8_t c = span.data[i++];
                    uint8_t value = 0;
                    if (c >= '0' && c <= '9') value = static_cast<uint8_t>(c - '0');
                    else if (c >= 'a' && c <= 'f') value = static_cast<uint8_t>(c - 'a' + 10);
                    else if (c >= 'A' && c <= 'F') value = static_cast<uint8_t>(c - 'A' + 10);
                    else return false;
                    codepoint = (codepoint << 4) | value;
                }
            } else {
                // JSON control escapes decode below printable ASCII.
                return false;
            }
        }
        if (codepoint < 0x20 || codepoint > 0x7e) return false;
        if (++decoded_characters > max_characters) return false;
    }
    return true;
}

bool valid_id(const char* id) {
    const size_t n = std::strlen(id);
    if (n == 0 || n > 64) return false;
    for (size_t i = 0; i < n; ++i) {
        const char c = id[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
    }
    return true;
}
uint32_t key_mask(const char* key, const char* const* keys, size_t count) {
    for (size_t i = 0; i < count; ++i) if (std::strcmp(key, keys[i]) == 0) return 1UL << i;
    return 0;
}
bool allowed_root_key(const char* key) {
    static const char* const keys[] = {
        "schemaVersion", "designId", "name", "description", "deviceProfileId",
        "createdAt", "updatedAt", "canvas", "metadata", "objects"
    };
    for (const char* item : keys) if (std::strcmp(key, item) == 0) return true;
    return false;
}
bool allowed_object_key(const char* key) {
    static const char* const keys[] = {
        "id", "type", "name", "visible", "locked", "transform", "style",
        "assetId", "shape", "waveConfig", "dataBinding", "clockMode",
        "timeFormat", "showSeconds", "showAmPm", "handConfig", "text",
        "textStyle", "glyphOverrides", "glyphAtlasAssetId", "glyphFallback",
        "weatherFields", "children", "renderHints"
    };
    for (const char* item : keys) if (std::strcmp(key, item) == 0) return true;
    return false;
}

class LayoutParser {
public:
    LayoutParser(const PackageView& package, const ManifestView& manifest,
                 const LayoutLimits& limits, LayoutWorkspace& workspace)
        : package_(package), manifest_(manifest), limits_(limits),
          workspace_(workspace), parser_(package.layout_json, package.layout_length),
          manifest_design_id_{manifest.design_id_json, manifest.design_id_json_length, 0},
          manifest_name_{manifest.name_json, manifest.name_json_length, 0} {}

    LayoutError run(LayoutView* output) {
        if (package_.layout_json == nullptr || package_.layout_length == 0)
            return LayoutError::kNullInput;
        if (package_.layout_length > limits_.max_layout_bytes)
            return LayoutError::kLayoutTooLarge;
        const auto syntax = validate_json_syntax(package_.layout_json, package_.layout_length);
        if (!syntax.ok()) return LayoutError::kJsonSyntax;
        if (limits_.expected_profile_id == nullptr || limits_.canvas_shape == nullptr ||
            limits_.max_objects > kWfsV1MaximumLayoutObjects ||
            limits_.canvas_width == 0 || limits_.canvas_height == 0)
            return LayoutError::kUnexpectedToken;
        parser_.skip_ws();
        if (!parser_.consume('{')) return LayoutError::kExpectedObject;
        uint16_t seen = 0;
        uint32_t all_seen = 0;
        static const char* const root_keys[] = {"schemaVersion","designId","name","description","deviceProfileId","createdAt","updatedAt","canvas","metadata","objects"};
        parser_.skip_ws();
        if (!parser_.consume('}')) {
            while (true) {
                char key[32]{};
                if (!parser_.key(key, sizeof(key))) return LayoutError::kExpectedString;
                const uint32_t mask = key_mask(key, root_keys, 10);
                if (mask == 0) return LayoutError::kUnknownField;
                if ((all_seen & mask) != 0) return LayoutError::kDuplicateField;
                all_seen |= mask;
                parser_.skip_ws();
                if (!parser_.consume(':')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
                if (!allowed_root_key(key)) return LayoutError::kUnknownField;
                uint16_t bit = 0;
                if (std::strcmp(key, "schemaVersion") == 0) {
                    bit = 1U << 0;
                    double n = 0; bool integer = false;
                    if (!parser_.number(&n, &integer)) return LayoutError::kExpectedNumber;
                    if (!integer || n != 1) return LayoutError::kUnsupportedVersion;
                } else if (std::strcmp(key, "designId") == 0) {
                    bit = 1U << 1;
                    if (!parser_.string(&design_id_)) return LayoutError::kExpectedString;
                } else if (std::strcmp(key, "name") == 0) {
                    bit = 1U << 2;
                    if (!parser_.string(&name_)) return LayoutError::kExpectedString;
                } else if (std::strcmp(key, "deviceProfileId") == 0) {
                    bit = 1U << 3;
                    if (!parser_.string(&profile_)) return LayoutError::kExpectedString;
                    char profile[65]{};
                    if (!raw_ascii(profile_, profile, sizeof(profile)) ||
                        std::strcmp(profile, limits_.expected_profile_id) != 0)
                        return LayoutError::kProfileMismatch;
                } else if (std::strcmp(key, "canvas") == 0) {
                    bit = 1U << 4;
                    const LayoutError e = parse_canvas();
                    if (e != LayoutError::kOk) return e;
                } else if (std::strcmp(key, "objects") == 0) {
                    bit = 1U << 5;
                    const LayoutError e = parse_objects();
                    if (e != LayoutError::kOk) return e;
                } else {
                    // Description, timestamps and metadata are project data. They
                    // are syntax/depth checked, but do not affect firmware rendering.
                    if ((std::strcmp(key,"metadata")==0 && !parser_.next_is('{')) ||
                        ((std::strcmp(key,"description")==0 || std::strcmp(key,"createdAt")==0 || std::strcmp(key,"updatedAt")==0) && !parser_.next_is('"')))
                        return LayoutError::kUnexpectedToken;
                    if (!parser_.skip_value()) return LayoutError::kUnexpectedToken;
                }
                if (bit != 0) {
                    if ((seen & bit) != 0) return LayoutError::kDuplicateField;
                    seen = static_cast<uint16_t>(seen | bit);
                }
                parser_.skip_ws();
                if (parser_.consume('}')) break;
                if (!parser_.consume(',')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
            }
        }
        if (seen != 0x3fU) return LayoutError::kMissingField;
        parser_.skip_ws();
        if (parser_.position() != parser_.length()) return LayoutError::kUnexpectedToken;
        if (!parser_.raw_equals(design_id_, manifest_design_id_) ||
            !parser_.raw_equals(name_, manifest_name_)) return LayoutError::kManifestMismatch;
        if (manifest_.asset_count > kWfsV1MaximumAssets ||
            (manifest_.asset_count != 0 && manifest_.assets == nullptr))
            return LayoutError::kInvalidAssetReference;
        const uint16_t all_assets = manifest_.asset_count == 16
            ? 0xffffU : static_cast<uint16_t>((1U << manifest_.asset_count) - 1U);
        if (referenced_assets_ != all_assets) return LayoutError::kUnusedAsset;
        if (actual_capabilities_ != manifest_.required_capabilities)
            return LayoutError::kCapabilityMismatch;
        output->object_count = object_count_;
        output->actual_capabilities = actual_capabilities_;
        output->referenced_asset_mask = referenced_assets_;
        output->background_rgb565 = background_rgb565_;
        output->objects = object_count_ == 0 ? nullptr : workspace_.objects;
        output->r1_objects = workspace_.r1_objects;
        return LayoutError::kOk;
    }

private:
    bool raw_ascii(const Span& span, char* out, size_t capacity) const {
        if (span.length < 2 || capacity == 0 || span.length - 1 > capacity) return false;
        const size_t n = span.length - 2;
        if (n + 1 > capacity) return false;
        for (size_t i = 0; i < n; ++i) {
            const uint8_t c = span.data[i + 1];
            if (c < 0x20 || c > 0x7e || c == '\\') return false;
            out[i] = static_cast<char>(c);
        }
        out[n] = '\0';
        return true;
    }

    LayoutError parse_canvas() {
        if (!parser_.consume('{')) return LayoutError::kExpectedObject;
        uint8_t seen = 0;
        uint32_t all_seen = 0;
        static const char* const canvas_keys[] = {"width","height","shape","backgroundColor","clipToShape","safeArea"};
        parser_.skip_ws();
        if (!parser_.consume('}')) {
            while (true) {
                char key[24]{};
                if (!parser_.key(key, sizeof(key))) return LayoutError::kExpectedString;
                const uint32_t mask = key_mask(key, canvas_keys, 6);
                if (mask == 0) return LayoutError::kUnknownField;
                if ((all_seen & mask) != 0) return LayoutError::kDuplicateField;
                all_seen |= mask;
                parser_.skip_ws();
                if (!parser_.consume(':')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
                uint8_t bit = 0;
                if (std::strcmp(key, "width") == 0 || std::strcmp(key, "height") == 0) {
                    const bool width = std::strcmp(key, "width") == 0;
                    bit = width ? 1U : 2U;
                    double n = 0; bool integer = false;
                    if (!parser_.number(&n, &integer)) return LayoutError::kExpectedNumber;
                    if (!integer || n != (width ? limits_.canvas_width : limits_.canvas_height))
                        return LayoutError::kInvalidCanvas;
                } else if (std::strcmp(key, "shape") == 0) {
                    bit = 1U << 2;
                    Span value{}; char text[24]{};
                    if (!parser_.ascii_string(&value, text, sizeof(text))) return LayoutError::kExpectedString;
                    if (std::strcmp(text, limits_.canvas_shape) != 0) return LayoutError::kInvalidCanvas;
                } else if (std::strcmp(key, "backgroundColor") == 0) {
                    bit = 1U << 3;
                    Span value{};
                    if (!parser_.string(&value)) return LayoutError::kExpectedString;
                    if (!hex_color(value) ||
                        !parse_rgb565_span(value, &background_rgb565_))
                        return LayoutError::kInvalidCanvas;
                } else if (std::strcmp(key, "clipToShape") == 0) {
                    bool ignored = false;
                    if (!parser_.boolean(&ignored)) return LayoutError::kUnexpectedToken;
                } else if (std::strcmp(key, "safeArea") == 0) {
                    if (!parser_.next_is('{') || !parser_.skip_value()) return LayoutError::kUnexpectedToken;
                } else return LayoutError::kUnknownField;
                if (bit != 0) {
                    if ((seen & bit) != 0) return LayoutError::kDuplicateField;
                    seen = static_cast<uint8_t>(seen | bit);
                }
                parser_.skip_ws();
                if (parser_.consume('}')) break;
                if (!parser_.consume(',')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
            }
        }
        return seen == 0x0fU ? LayoutError::kOk : LayoutError::kMissingField;
    }

    LayoutError parse_transform() {
        if (!parser_.consume('{')) return LayoutError::kExpectedObject;
        uint8_t seen = 0;
        uint32_t all_seen = 0;
        static const char* const transform_keys[] = {"x","y","width","height","rotation","opacity","anchor","zIndex"};
        double x = 0, y = 0, width = 0, height = 0, z_index = 0;
        parser_.skip_ws();
        if (!parser_.consume('}')) {
            while (true) {
                char key[24]{};
                if (!parser_.key(key, sizeof(key))) return LayoutError::kExpectedString;
                const uint32_t mask = key_mask(key, transform_keys, 8);
                if (mask == 0) return LayoutError::kUnknownField;
                if ((all_seen & mask) != 0) return LayoutError::kDuplicateField;
                all_seen |= mask;
                parser_.skip_ws();
                if (!parser_.consume(':')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
                uint8_t bit = 0;
                if (std::strcmp(key, "x") == 0 || std::strcmp(key, "y") == 0 ||
                    std::strcmp(key, "width") == 0 || std::strcmp(key, "height") == 0 ||
                    std::strcmp(key, "rotation") == 0 || std::strcmp(key, "opacity") == 0) {
                    double n = 0;
                    if (!parser_.number(&n)) return LayoutError::kExpectedNumber;
                    if (std::strcmp(key, "x") == 0) { bit=1U; x=n; if (!in_range(n,-1024,2048)) return LayoutError::kInvalidTransform; }
                    else if (std::strcmp(key, "y") == 0) { bit=2U; y=n; if (!in_range(n,-1024,2048)) return LayoutError::kInvalidTransform; }
                    else if (std::strcmp(key, "width") == 0) { bit=4U; width=n; if (!in_range(n,0.000001,2048)) return LayoutError::kInvalidTransform; }
                    else if (std::strcmp(key, "height") == 0) { bit=8U; height=n; if (!in_range(n,0.000001,2048)) return LayoutError::kInvalidTransform; }
                    else if (std::strcmp(key, "rotation") == 0 && n != 0) return LayoutError::kInvalidTransform;
                    else if (std::strcmp(key, "opacity") == 0 && n != 1) return LayoutError::kInvalidTransform;
                } else if (std::strcmp(key, "anchor") == 0) {
                    Span value{}; char text[24]{};
                    if (!parser_.ascii_string(&value,text,sizeof(text))) return LayoutError::kExpectedString;
                    if (std::strcmp(text,"top-left") != 0) return LayoutError::kInvalidTransform;
                } else if (std::strcmp(key, "zIndex") == 0) {
                    double n=0; bool integer=false;
                    if (!parser_.number(&n,&integer)) return LayoutError::kExpectedNumber;
                    if (!integer || !in_range(n,-32768,32767)) return LayoutError::kInvalidTransform;
                    z_index = n;
                } else return LayoutError::kUnknownField;
                if (bit != 0) {
                    if ((seen & bit) != 0) return LayoutError::kDuplicateField;
                    seen = static_cast<uint8_t>(seen | bit);
                }
                parser_.skip_ws();
                if (parser_.consume('}')) break;
                if (!parser_.consume(',')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
            }
        }
        if ((seen & 0x0fU) != 0x0fU) return LayoutError::kMissingField;
        current_transform_ = TransformCapture{};
        current_transform_.valid =
            rounded_int16(x, &current_transform_.x) &&
            rounded_int16(y, &current_transform_.y) &&
            rounded_int16(width, &current_transform_.width) &&
            rounded_int16(height, &current_transform_.height) &&
            rounded_int16(z_index, &current_transform_.z_index) &&
            current_transform_.width > 0 && current_transform_.height > 0;
        return LayoutError::kOk;
    }


    bool valid_data_format(const char* format, uint8_t type_code) const {
        if (format == nullptr) return false;
        const char* const* tokens = nullptr;
        size_t token_count = 0;
        static const char* const digital_tokens[] = {"HH","mm","ss"};
        static const char* const date_tokens[] = {"YYYY","ddd","MMM","MM","DD"};
        if (type_code == 2) {
            tokens = digital_tokens;
            token_count = sizeof(digital_tokens) / sizeof(digital_tokens[0]);
        } else if (type_code == 4) {
            tokens = date_tokens;
            token_count = sizeof(date_tokens) / sizeof(date_tokens[0]);
        } else {
            // The browser compatibility checker defines token allowlists only
            // for digital-clock and date. Other binding types have no token
            // grammar here, so preserve the browser's permissive behavior.
            return true;
        }
        for (size_t i = 0; format[i] != '\0';) {
            bool matched = false;
            for (size_t t = 0; t < token_count; ++t) {
                const size_t n = std::strlen(tokens[t]);
                if (std::strncmp(format + i, tokens[t], n) == 0) {
                    i += n;
                    matched = true;
                    break;
                }
            }
            if (matched) continue;
            const unsigned char ch = static_cast<unsigned char>(format[i++]);
            if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                ch < 0x20 || ch > 0x7e) return false;
        }
        return true;
    }

    LayoutError parse_data_binding(char* source, size_t source_capacity,
                                   char* format, size_t format_capacity) {
        if (source == nullptr || source_capacity == 0 || format == nullptr ||
            format_capacity == 0 || !parser_.consume('{'))
            return LayoutError::kExpectedObject;
        bool source_seen = false;
        uint8_t seen = 0;
        parser_.skip_ws();
        if (!parser_.consume('}')) {
            while (true) {
                char key[32]{};
                if (!parser_.key(key,sizeof(key))) return LayoutError::kExpectedString;
                uint8_t bit = 0;
                if (std::strcmp(key,"source")==0) bit=1U;
                else if (std::strcmp(key,"format")==0) bit=2U;
                else if (std::strcmp(key,"timezone")==0) bit=4U;
                else if (std::strcmp(key,"fallbackText")==0) bit=8U;
                else if (std::strcmp(key,"visibleWhenMissing")==0) bit=16U;
                else return LayoutError::kUnknownField;
                if ((seen & bit)!=0) return LayoutError::kDuplicateField;
                seen=static_cast<uint8_t>(seen|bit);
                parser_.skip_ws();
                if (!parser_.consume(':')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
                if (bit==1U) {
                    Span value{};
                    if (!parser_.ascii_string(&value,source,source_capacity)) return LayoutError::kExpectedString;
                    source_seen=true;
                } else if (bit==2U) {
                    Span value{};
                    if (!parser_.ascii_string(&value,format,format_capacity))
                        return LayoutError::kExpectedString;
                } else if (bit==4U || bit==8U) {
                    Span value{}; char ignored[65]{};
                    if (!parser_.ascii_string(&value,ignored,sizeof(ignored))) return LayoutError::kExpectedString;
                    if (ignored[0]!='\0') return LayoutError::kUnsupportedProperty;
                } else {
                    bool enabled=false;
                    if (!parser_.boolean(&enabled)) return LayoutError::kUnexpectedToken;
                    if (enabled) return LayoutError::kUnsupportedProperty;
                }
                parser_.skip_ws();
                if (parser_.consume('}')) break;
                if (!parser_.consume(',')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
            }
        }
        return source_seen ? LayoutError::kOk : LayoutError::kMissingField;
    }


    bool valid_hex_color(const char* value) const {
        if (value == nullptr || std::strlen(value) != 7 || value[0] != '#') return false;
        for (size_t i = 1; i < 7; ++i) {
            const char ch = value[i];
            if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') ||
                  (ch >= 'A' && ch <= 'F'))) return false;
        }
        return true;
    }

    LayoutError parse_hand(const char* hand_name) {
        (void)hand_name;
        if (!parser_.consume('{')) return LayoutError::kExpectedObject;
        uint8_t seen = 0;
        parser_.skip_ws();
        if (!parser_.consume('}')) {
            while (true) {
                char key[24]{};
                if (!parser_.key(key, sizeof(key))) return LayoutError::kExpectedString;
                uint8_t bit = 0;
                if (std::strcmp(key, "length") == 0) bit = 1U << 0;
                else if (std::strcmp(key, "width") == 0) bit = 1U << 1;
                else if (std::strcmp(key, "tail") == 0) bit = 1U << 2;
                else if (std::strcmp(key, "color") == 0) bit = 1U << 3;
                else if (std::strcmp(key, "visible") == 0) bit = 1U << 4;
                else return LayoutError::kUnknownField;
                if ((seen & bit) != 0) return LayoutError::kDuplicateField;
                seen = static_cast<uint8_t>(seen | bit);
                parser_.skip_ws();
                if (!parser_.consume(':')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
                if (bit == (1U << 3)) {
                    Span value{}; char color[16]{};
                    if (!parser_.ascii_string(&value, color, sizeof(color)))
                        return LayoutError::kExpectedString;
                    if (!valid_hex_color(color)) return LayoutError::kUnsupportedProperty;
                } else if (bit == (1U << 4)) {
                    bool visible = false;
                    if (!parser_.boolean(&visible)) return LayoutError::kUnexpectedToken;
                } else {
                    double value = 0;
                    if (!parser_.number(&value)) return LayoutError::kExpectedNumber;
                    if ((bit == (1U << 0) && !in_range(value, 0, 100)) ||
                        (bit == (1U << 1) && !in_range(value, 0.25, 16)) ||
                        (bit == (1U << 2) && !in_range(value, 0, 50)))
                        return LayoutError::kUnsupportedProperty;
                }
                parser_.skip_ws();
                if (parser_.consume('}')) break;
                if (!parser_.consume(',')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
            }
        }
        return LayoutError::kOk;
    }

    LayoutError parse_hand_config(bool* nonempty) {
        if (nonempty == nullptr || !parser_.consume('{'))
            return LayoutError::kExpectedObject;
        *nonempty = false;
        uint8_t seen = 0;
        parser_.skip_ws();
        if (!parser_.consume('}')) {
            while (true) {
                char key[24]{};
                if (!parser_.key(key, sizeof(key))) return LayoutError::kExpectedString;
                uint8_t bit = 0;
                if (std::strcmp(key, "hour") == 0) bit = 1U << 0;
                else if (std::strcmp(key, "minute") == 0) bit = 1U << 1;
                else if (std::strcmp(key, "second") == 0) bit = 1U << 2;
                else if (std::strcmp(key, "centerRadius") == 0) bit = 1U << 3;
                else if (std::strcmp(key, "centerColor") == 0) bit = 1U << 4;
                else if (std::strcmp(key, "showOuterRing") == 0) bit = 1U << 5;
                else if (std::strcmp(key, "showHourTicks") == 0) bit = 1U << 6;
                else return LayoutError::kUnknownField;
                if ((seen & bit) != 0) return LayoutError::kDuplicateField;
                seen = static_cast<uint8_t>(seen | bit);
                *nonempty = true;
                parser_.skip_ws();
                if (!parser_.consume(':')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
                if (bit == (1U << 0) || bit == (1U << 1) || bit == (1U << 2)) {
                    const LayoutError hand_error = parse_hand(key);
                    if (hand_error != LayoutError::kOk) return hand_error;
                } else if (bit == (1U << 3)) {
                    double value = 0;
                    if (!parser_.number(&value)) return LayoutError::kExpectedNumber;
                    if (!in_range(value, 0.5, 12)) return LayoutError::kUnsupportedProperty;
                } else if (bit == (1U << 4)) {
                    Span value{}; char color[16]{};
                    if (!parser_.ascii_string(&value, color, sizeof(color)))
                        return LayoutError::kExpectedString;
                    if (!valid_hex_color(color)) return LayoutError::kUnsupportedProperty;
                } else {
                    bool enabled = false;
                    if (!parser_.boolean(&enabled)) return LayoutError::kUnexpectedToken;
                }
                parser_.skip_ws();
                if (parser_.consume('}')) break;
                if (!parser_.consume(',')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
            }
        }
        return LayoutError::kOk;
    }

    LayoutError parse_render_hints() {
        if (!parser_.consume('{')) return LayoutError::kExpectedObject;
        uint8_t seen = 0;
        parser_.skip_ws();
        if (!parser_.consume('}')) {
            while (true) {
                char key[32]{};
                if (!parser_.key(key, sizeof(key))) return LayoutError::kExpectedString;
                uint8_t bit = 0;
                if (std::strcmp(key, "preferredUpdateMs") == 0) bit = 1U << 0;
                else if (std::strcmp(key, "staticLayer") == 0) bit = 1U << 1;
                else if (std::strcmp(key, "requiresAntialias") == 0) bit = 1U << 2;
                else if (std::strcmp(key, "requiresBitmap") == 0) bit = 1U << 3;
                else return LayoutError::kUnknownField;
                if ((seen & bit) != 0) return LayoutError::kDuplicateField;
                seen = static_cast<uint8_t>(seen | bit);
                parser_.skip_ws();
                if (!parser_.consume(':')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
                if (bit == (1U << 0)) {
                    double value = 0; bool integer = false;
                    if (!parser_.number(&value, &integer)) return LayoutError::kExpectedNumber;
                    if (!integer || !in_range(value, 100, 86400000))
                        return LayoutError::kUnsupportedProperty;
                } else {
                    bool value = false;
                    if (!parser_.boolean(&value)) return LayoutError::kUnexpectedToken;
                    if ((bit == (1U << 2) || bit == (1U << 3)) && value)
                        return LayoutError::kUnsupportedProperty;
                }
                parser_.skip_ws();
                if (parser_.consume('}')) break;
                if (!parser_.consume(',')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
            }
        }
        return LayoutError::kOk;
    }

    LayoutError parse_style(bool* has_fill, bool* has_stroke,
                            bool* has_corner_radius, uint16_t* corner_radius) {
        if (has_fill == nullptr || has_stroke == nullptr ||
            has_corner_radius == nullptr || corner_radius == nullptr ||
            !parser_.consume('{')) return LayoutError::kExpectedObject;
        uint8_t seen = 0;
        *has_fill = false;
        *has_stroke = false;
        *has_corner_radius = false;
        *corner_radius = 0;
        current_style_ = StyleCapture{};
        parser_.skip_ws();
        if (!parser_.consume('}')) {
            while (true) {
                char key[24]{};
                if (!parser_.key(key, sizeof(key))) return LayoutError::kExpectedString;
                uint8_t bit = 0;
                if (std::strcmp(key, "fill") == 0) bit = 1U << 0;
                else if (std::strcmp(key, "stroke") == 0) bit = 1U << 1;
                else if (std::strcmp(key, "strokeWidth") == 0) bit = 1U << 2;
                else if (std::strcmp(key, "backgroundColor") == 0) bit = 1U << 3;
                else if (std::strcmp(key, "cornerRadius") == 0) bit = 1U << 4;
                else return LayoutError::kUnknownField;
                if ((seen & bit) != 0) return LayoutError::kDuplicateField;
                seen = static_cast<uint8_t>(seen | bit);
                parser_.skip_ws();
                if (!parser_.consume(':')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
                if (bit == (1U << 0) || bit == (1U << 1) || bit == (1U << 3)) {
                    Span value{}; char color[16]{};
                    if (!parser_.ascii_string(&value, color, sizeof(color)))
                        return LayoutError::kExpectedString;
                    if (bit == (1U << 3)) {
                        if (color[0] != '\0') return LayoutError::kUnsupportedProperty;
                    } else if (!valid_hex_color(color)) {
                        return LayoutError::kUnsupportedProperty;
                    } else if (bit == (1U << 0)) {
                        *has_fill = true;
                        current_style_.has_fill = true;
                        if (!parse_rgb565_color(color, &current_style_.fill_rgb565))
                            return LayoutError::kUnsupportedProperty;
                    } else {
                        *has_stroke = true;
                        current_style_.has_stroke = true;
                    }
                } else {
                    double value = 0; bool integer = false;
                    if (!parser_.number(&value, &integer)) return LayoutError::kExpectedNumber;
                    if (!integer) return LayoutError::kUnsupportedProperty;
                    if (bit == (1U << 2)) {
                        if (!in_range(value, 0, 32)) return LayoutError::kUnsupportedProperty;
                    } else {
                        if (!in_range(value, 0, 255)) return LayoutError::kUnsupportedProperty;
                        *has_corner_radius = true;
                        *corner_radius = static_cast<uint16_t>(value);
                        current_style_.has_corner_radius = true;
                        current_style_.corner_radius = static_cast<uint16_t>(value);
                    }
                }
                parser_.skip_ws();
                if (parser_.consume('}')) break;
                if (!parser_.consume(',')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
            }
        }
        return LayoutError::kOk;
    }

    LayoutError parse_text_style(bool* has_fill) {
        if (has_fill == nullptr || !parser_.consume('{'))
            return LayoutError::kExpectedObject;
        *has_fill = false;
        current_text_style_ = TextStyleCapture{};
        uint32_t seen = 0;
        parser_.skip_ws();
        if (!parser_.consume('}')) {
            while (true) {
                char key[32]{};
                if (!parser_.key(key, sizeof(key))) return LayoutError::kExpectedString;
                uint32_t bit = 0;
                if (std::strcmp(key, "fontId") == 0) bit = 1U << 0;
                else if (std::strcmp(key, "fontFamily") == 0) bit = 1U << 1;
                else if (std::strcmp(key, "textAlign") == 0) bit = 1U << 2;
                else if (std::strcmp(key, "fontWeight") == 0) bit = 1U << 3;
                else if (std::strcmp(key, "fontSize") == 0) bit = 1U << 4;
                else if (std::strcmp(key, "width") == 0) bit = 1U << 5;
                else if (std::strcmp(key, "height") == 0) bit = 1U << 6;
                else if (std::strcmp(key, "scaleX") == 0) bit = 1U << 7;
                else if (std::strcmp(key, "scaleY") == 0) bit = 1U << 8;
                else if (std::strcmp(key, "fill") == 0) bit = 1U << 9;
                else if (std::strcmp(key, "stroke") == 0) bit = 1U << 10;
                else if (std::strcmp(key, "strokeWidth") == 0) bit = 1U << 11;
                else if (std::strcmp(key, "backgroundColor") == 0) bit = 1U << 12;
                else if (std::strcmp(key, "backgroundShape") == 0) bit = 1U << 13;
                else if (std::strcmp(key, "backgroundRadius") == 0) bit = 1U << 14;
                else if (std::strcmp(key, "opacity") == 0) bit = 1U << 15;
                else if (std::strcmp(key, "rotation") == 0) bit = 1U << 16;
                else if (std::strcmp(key, "letterSpacing") == 0) bit = 1U << 17;
                else if (std::strcmp(key, "visible") == 0) bit = 1U << 18;
                else if (std::strcmp(key, "zIndex") == 0) bit = 1U << 19;
                else return LayoutError::kUnknownField;
                if ((seen & bit) != 0) return LayoutError::kDuplicateField;
                seen |= bit;
                parser_.skip_ws();
                if (!parser_.consume(':')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
                if (bit == (1U << 0) || bit == (1U << 5) || bit == (1U << 6)) {
                    // These schema fields are explicitly unsupported by the
                    // current device compatibility contract.
                    return LayoutError::kUnsupportedProperty;
                } else if (bit == (1U << 1)) {
                    Span value{}; char font[65]{};
                    if (!parser_.ascii_string(&value, font, sizeof(font)))
                        return LayoutError::kExpectedString;
                    if (std::strcmp(font, "WFS Mono 5x7 v1") == 0) {
                        current_text_style_.wfs_mono_font = true;
                    } else if (font[0] != '\0' && std::strcmp(font, "system-ui") != 0 &&
                               std::strcmp(font, "sans-serif") != 0 &&
                               std::strcmp(font, "inherit") != 0) {
                        return LayoutError::kUnsupportedProperty;
                    }
                } else if (bit == (1U << 2)) {
                    Span value{}; char align[16]{};
                    if (!parser_.ascii_string(&value, align, sizeof(align)))
                        return LayoutError::kExpectedString;
                    if (std::strcmp(align, "left") == 0) current_text_style_.alignment = 0U;
                    else if (std::strcmp(align, "center") == 0) current_text_style_.alignment = 1U;
                    else if (std::strcmp(align, "right") == 0) current_text_style_.alignment = 2U;
                    else return LayoutError::kUnsupportedProperty;
                } else if (bit == (1U << 3)) {
                    double value = 0; bool integer = false;
                    if (!parser_.number(&value, &integer)) return LayoutError::kExpectedNumber;
                    if (!integer || (value != 400 && value != 600))
                        return LayoutError::kUnsupportedProperty;
                    current_text_style_.supported_font_weight = value == 400;
                } else if (bit == (1U << 4)) {
                    double value = 0;
                    if (!parser_.number(&value) || !in_range(value, 0.000001, 256))
                        return LayoutError::kUnsupportedProperty;
                    if (value == 8.0 || value == 16.0 ||
                        value == 24.0 || value == 32.0) {
                        current_text_style_.supported_font_size = true;
                        current_text_style_.scale =
                            static_cast<uint8_t>(value / 8.0);
                    }
                } else if (bit == (1U << 7) || bit == (1U << 8)) {
                    double value = 0;
                    if (!parser_.number(&value) || !in_range(value, 0.1, 8))
                        return LayoutError::kUnsupportedProperty;
                    if (value != 1.0) current_text_style_.identity_scale = false;
                } else if (bit == (1U << 9)) {
                    Span value{}; char color[16]{};
                    if (!parser_.ascii_string(&value, color, sizeof(color)))
                        return LayoutError::kExpectedString;
                    if (!valid_hex_color(color) ||
                        !parse_rgb565_color(color, &current_text_style_.fill_rgb565))
                        return LayoutError::kUnsupportedProperty;
                    *has_fill = true;
                    current_text_style_.has_fill = true;
                } else if (bit == (1U << 10)) {
                    Span value{}; char stroke[16]{};
                    if (!parser_.ascii_string(&value, stroke, sizeof(stroke)))
                        return LayoutError::kExpectedString;
                    if (stroke[0] != '\0' && std::strcmp(stroke, "none") != 0)
                        return LayoutError::kUnsupportedProperty;
                } else if (bit == (1U << 11) || bit == (1U << 14) ||
                           bit == (1U << 16) || bit == (1U << 17) ||
                           bit == (1U << 19)) {
                    double value = 0; bool integer = false;
                    if (!parser_.number(&value, &integer)) return LayoutError::kExpectedNumber;
                    const double expected = bit == (1U << 11) || bit == (1U << 14) ||
                                            bit == (1U << 19) ? 0.0 :
                                            bit == (1U << 16) ? 0.0 : 0.0;
                    if (!in_range(value, expected, expected) ||
                        (bit != (1U << 16) && bit != (1U << 17) && bit != (1U << 19) && !integer))
                        return LayoutError::kUnsupportedProperty;
                } else if (bit == (1U << 12)) {
                    Span value{}; char color[16]{};
                    if (!parser_.ascii_string(&value, color, sizeof(color)))
                        return LayoutError::kExpectedString;
                    if (color[0] != '\0') return LayoutError::kUnsupportedProperty;
                } else if (bit == (1U << 13)) {
                    Span value{}; char shape[24]{};
                    if (!parser_.ascii_string(&value, shape, sizeof(shape)))
                        return LayoutError::kExpectedString;
                    if (shape[0] != '\0' && std::strcmp(shape, "none") != 0)
                        return LayoutError::kUnsupportedProperty;
                } else if (bit == (1U << 15)) {
                    double value = 0;
                    if (!parser_.number(&value) || value != 1.0)
                        return LayoutError::kUnsupportedProperty;
                } else if (bit == (1U << 18)) {
                    bool value = false;
                    if (!parser_.boolean(&value)) return LayoutError::kUnexpectedToken;
                    if (!value) return LayoutError::kUnsupportedProperty;
                }
                parser_.skip_ws();
                if (parser_.consume('}')) break;
                if (!parser_.consume(',')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
            }
        }
        return LayoutError::kOk;
    }

    LayoutError parse_wave_config() {
        if (!parser_.consume('{')) return LayoutError::kExpectedObject;
        uint16_t seen = 0;
        parser_.skip_ws();
        if (!parser_.consume('}')) {
            while (true) {
                char key[24]{};
                if (!parser_.key(key, sizeof(key))) return LayoutError::kExpectedString;
                uint16_t bit = 0;
                if (std::strcmp(key, "lineCount") == 0) bit = 1U << 0;
                else if (std::strcmp(key, "segments") == 0) bit = 1U << 1;
                else if (std::strcmp(key, "updateMs") == 0) bit = 1U << 2;
                else if (std::strcmp(key, "speed") == 0) bit = 1U << 3;
                else if (std::strcmp(key, "amplitude") == 0) bit = 1U << 4;
                else if (std::strcmp(key, "phase") == 0) bit = 1U << 5;
                else if (std::strcmp(key, "color") == 0) bit = 1U << 6;
                else if (std::strcmp(key, "highlightColor") == 0) bit = 1U << 7;
                else if (std::strcmp(key, "animate") == 0) bit = 1U << 8;
                else return LayoutError::kUnknownField;
                if ((seen & bit) != 0) return LayoutError::kDuplicateField;
                seen = static_cast<uint16_t>(seen | bit);
                parser_.skip_ws();
                if (!parser_.consume(':')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
                if (bit == (1U << 6) || bit == (1U << 7)) {
                    Span value{};
                    char color[16]{};
                    if (!parser_.ascii_string(&value, color, sizeof(color)))
                        return LayoutError::kExpectedString;
                    if (!valid_hex_color(color)) return LayoutError::kUnsupportedProperty;
                } else if (bit == (1U << 8)) {
                    bool animate = false;
                    if (!parser_.boolean(&animate)) return LayoutError::kUnexpectedToken;
                } else {
                    double value = 0;
                    bool integer = false;
                    if (!parser_.number(&value, &integer)) return LayoutError::kExpectedNumber;
                    if (bit == (1U << 0) &&
                        (!integer || !in_range(value, 2, 12))) return LayoutError::kUnsupportedProperty;
                    if (bit == (1U << 1) &&
                        (!integer || !in_range(value, 4, 24))) return LayoutError::kUnsupportedProperty;
                    if (bit == (1U << 2) &&
                        (!integer || !in_range(value, 100, 1000))) return LayoutError::kUnsupportedProperty;
                    if (bit == (1U << 3) && !in_range(value, 0, 4))
                        return LayoutError::kUnsupportedProperty;
                    if (bit == (1U << 4) && !in_range(value, 0, 2))
                        return LayoutError::kUnsupportedProperty;
                    if (bit == (1U << 5) && !in_range(value, -6.2832, 6.2832))
                        return LayoutError::kUnsupportedProperty;
                }
                parser_.skip_ws();
                if (parser_.consume('}')) break;
                if (!parser_.consume(',')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
            }
        }
        return LayoutError::kOk;
    }

    LayoutError parse_weather_fields(bool* has_condition) {
        if (has_condition == nullptr || !parser_.consume('[')) return LayoutError::kExpectedArray;
        *has_condition = false;
        bool temperature = false, condition = false;
        parser_.skip_ws();
        if (parser_.consume(']')) return LayoutError::kOk;
        while (true) {
            Span value{}; char field[24]{};
            if (!parser_.ascii_string(&value,field,sizeof(field))) return LayoutError::kExpectedString;
            if (std::strcmp(field,"temperature") == 0) {
                if (temperature) return LayoutError::kDuplicateField;
                temperature = true;
            } else if (std::strcmp(field,"condition") == 0) {
                if (condition) return LayoutError::kDuplicateField;
                condition = true; *has_condition = true;
            } else return LayoutError::kInvalidWeatherFields;
            parser_.skip_ws();
            if (parser_.consume(']')) return LayoutError::kOk;
            if (!parser_.consume(',')) return LayoutError::kUnexpectedToken;
            parser_.skip_ws();
        }
    }

    LayoutError parse_children() {
        if (!parser_.consume('[')) return LayoutError::kExpectedArray;
        parser_.skip_ws();
        if (parser_.consume(']')) return LayoutError::kOk;
        return LayoutError::kUnsupportedProperty;
    }

    LayoutError parse_objects() {
        if (!parser_.consume('[')) return LayoutError::kExpectedArray;
        parser_.skip_ws();
        if (parser_.consume(']')) return LayoutError::kOk;
        while (true) {
            const LayoutError e = parse_object();
            if (e != LayoutError::kOk) return e;
            parser_.skip_ws();
            if (parser_.consume(']')) return LayoutError::kOk;
            if (!parser_.consume(',')) return LayoutError::kUnexpectedToken;
            parser_.skip_ws();
        }
    }

    LayoutError parse_object() {
        if (object_count_ >= limits_.max_objects ||
            object_count_ >= kWfsV1MaximumLayoutObjects) return LayoutError::kTooManyObjects;
        if (workspace_.objects == nullptr || workspace_.object_capacity <= object_count_)
            return LayoutError::kScratchTooSmall;
        if (workspace_.r1_objects != nullptr &&
            workspace_.r1_object_capacity <= object_count_)
            return LayoutError::kScratchTooSmall;
        if (!parser_.consume('{')) return LayoutError::kExpectedObject;
        const size_t object_start = parser_.position() - 1;
        uint16_t seen = 0;
        uint32_t all_seen = 0;
        static const char* const object_keys[] = {"id","type","name","visible","locked","transform","style","assetId","shape","waveConfig","dataBinding","clockMode","timeFormat","showSeconds","showAmPm","handConfig","text","textStyle","glyphOverrides","glyphAtlasAssetId","glyphFallback","weatherFields","children","renderHints"};
        Span id_span{}, asset_span{};
        char id[65]{}, type[24]{}, asset_id[65]{};
        uint8_t type_code = 0;
        bool has_condition = false;
        bool has_asset = false;
        bool has_shape = false;
        bool has_show_seconds = false;
        bool has_show_am_pm = false;
        bool has_wave_config = false;
        bool has_data_binding = false;
        bool has_text = false;
        bool style_has_fill = false;
        bool style_has_stroke = false;
        bool style_has_corner_radius = false;
        uint16_t style_corner_radius = 0;
        current_transform_ = TransformCapture{};
        current_style_ = StyleCapture{};
        current_text_style_ = TextStyleCapture{};
        Span text_span{};
        bool object_visible = true;
        uint8_t shape_code = 0U;
        bool text_style_has_fill = false;
        bool hand_config_nonempty = false;
        bool has_clock_mode = false;
        bool has_time_format = false;
        bool show_am_pm = false;
        char clock_mode[16]{};
        char time_format[8]{};
        char shape_name[24]{};
        char binding_source[32]{};
        char binding_format[65]{};
        parser_.skip_ws();
        if (!parser_.consume('}')) {
            while (true) {
                char key[32]{};
                if (!parser_.key(key,sizeof(key))) return LayoutError::kExpectedString;
                const uint32_t mask = key_mask(key, object_keys, 24);
                if (mask == 0 || !allowed_object_key(key)) return LayoutError::kUnknownField;
                if ((all_seen & mask) != 0) return LayoutError::kDuplicateField;
                all_seen |= mask;
                parser_.skip_ws();
                if (!parser_.consume(':')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
                uint16_t bit = 0;
                if (std::strcmp(key,"id") == 0) {
                    bit=1U<<0;
                    if (!parser_.ascii_string(&id_span,id,sizeof(id)) || !valid_id(id))
                        return LayoutError::kInvalidObjectId;
                } else if (std::strcmp(key,"type") == 0) {
                    bit=1U<<1;
                    Span value{};
                    if (!parser_.ascii_string(&value,type,sizeof(type))) return LayoutError::kExpectedString;
                    if (std::strcmp(type,"text")==0) {type_code=1;actual_capabilities_|=kManifestCapabilityTextBasic;}
                    else if (std::strcmp(type,"digital-clock")==0) {type_code=2;actual_capabilities_|=kManifestCapabilityClockDigital;}
                    else if (std::strcmp(type,"analog-clock")==0) {type_code=3;actual_capabilities_|=kManifestCapabilityClockAnalog;}
                    else if (std::strcmp(type,"date")==0) {type_code=4;actual_capabilities_|=kManifestCapabilityDateBasic;}
                    else if (std::strcmp(type,"weather")==0) {type_code=5;actual_capabilities_|=kManifestCapabilityWeatherTemperature;}
                    else if (std::strcmp(type,"shape")==0) {type_code=6;actual_capabilities_|=kManifestCapabilityShapeBasic;}
                    else if (std::strcmp(type,"image")==0) {type_code=7;actual_capabilities_|=kManifestCapabilityImageRgb565;}
                    else if (std::strcmp(type,"wave")==0) {type_code=8;actual_capabilities_|=kManifestCapabilityWaveParametric;}
                    else return LayoutError::kInvalidObjectType;
                } else if (std::strcmp(key,"name") == 0) {
                    bit=1U<<2;
                    Span value{};
                    if (!parser_.string(&value) || value.length <= 2 || value.length > 482)
                        return LayoutError::kExpectedString;
                } else if (std::strcmp(key,"transform") == 0) {
                    bit=1U<<3;
                    const LayoutError e=parse_transform(); if(e!=LayoutError::kOk)return e;
                } else if (std::strcmp(key,"assetId") == 0) {
                    bit=1U<<4;
                    if (!parser_.ascii_string(&asset_span,asset_id,sizeof(asset_id)) || !valid_id(asset_id))
                        return LayoutError::kInvalidAssetReference;
                    has_asset=true;
                } else if (std::strcmp(key,"dataBinding") == 0) {
                    bit=0; has_data_binding=true;
                    const LayoutError e=parse_data_binding(binding_source,sizeof(binding_source),
                                                           binding_format,sizeof(binding_format));
                    if(e!=LayoutError::kOk)return e;
                } else if (std::strcmp(key,"weatherFields") == 0) {
                    bit=1U<<5;
                    const LayoutError e=parse_weather_fields(&has_condition); if(e!=LayoutError::kOk)return e;
                } else if (std::strcmp(key,"children") == 0) {
                    bit=1U<<6;
                    const LayoutError e=parse_children(); if(e!=LayoutError::kOk)return e;
                } else if (std::strcmp(key,"shape") == 0) {
                    bit=1U<<7; has_shape=true;
                    Span value{};
                    if (!parser_.ascii_string(&value,shape_name,sizeof(shape_name))) return LayoutError::kExpectedString;
                    if (std::strcmp(shape_name, "rect") == 0) shape_code = 1U;
                    else if (std::strcmp(shape_name, "circle") == 0) shape_code = 2U;
                    if (std::strcmp(shape_name,"rect")!=0 && std::strcmp(shape_name,"circle")!=0 &&
                        std::strcmp(shape_name,"rounded-rect")!=0 && std::strcmp(shape_name,"line")!=0)
                        return LayoutError::kUnsupportedProperty;
                } else if (std::strcmp(key,"clockMode") == 0) {
                    bit=0;  // all_seen already rejects duplicate keys beyond the compact mask.
                    Span value{};
                    if (!parser_.ascii_string(&value,clock_mode,sizeof(clock_mode)))
                        return LayoutError::kExpectedString;
                    if (std::strcmp(clock_mode,"analog")!=0 &&
                        std::strcmp(clock_mode,"digital")!=0 &&
                        std::strcmp(clock_mode,"hybrid")!=0)
                        return LayoutError::kUnsupportedProperty;
                    has_clock_mode=true;
                } else if (std::strcmp(key,"timeFormat") == 0) {
                    bit=0;
                    Span value{};
                    if (!parser_.ascii_string(&value,time_format,sizeof(time_format)))
                        return LayoutError::kExpectedString;
                    if (std::strcmp(time_format,"12h")!=0 &&
                        std::strcmp(time_format,"24h")!=0)
                        return LayoutError::kUnsupportedProperty;
                    has_time_format=true;
                } else if (std::strcmp(key,"showSeconds") == 0 || std::strcmp(key,"showAmPm") == 0) {
                    bit=std::strcmp(key,"showSeconds")==0 ? 1U<<10 : 1U<<15;
                    bool enabled=false;
                    if(!parser_.boolean(&enabled))return LayoutError::kUnexpectedToken;
                    if (std::strcmp(key,"showSeconds")==0) has_show_seconds=true;
                    else { has_show_am_pm=true; show_am_pm=enabled; }
                } else if (std::strcmp(key,"waveConfig") == 0) {
                    bit=1U<<11; has_wave_config=true;
                    const LayoutError wave_error = parse_wave_config();
                    if (wave_error != LayoutError::kOk) return wave_error;
                } else if (std::strcmp(key,"visible")==0 || std::strcmp(key,"locked")==0) {
                    bit=std::strcmp(key,"visible")==0 ? 1U<<8 : 1U<<9;
                    if(!parser_.boolean(&object_visible))return LayoutError::kUnexpectedToken;
                } else if (std::strcmp(key,"glyphOverrides")==0) {
                    bit=1U<<12;
                    if (!parser_.consume('[')) return LayoutError::kExpectedArray;
                    parser_.skip_ws();
                    if (!parser_.consume(']')) return LayoutError::kUnsupportedProperty;
                } else if (std::strcmp(key,"glyphAtlasAssetId")==0) {
                    bit=1U<<13;
                    Span value{}; char atlas[65]{};
                    if (!parser_.ascii_string(&value,atlas,sizeof(atlas))) return LayoutError::kExpectedString;
                    if (atlas[0] != '\0') return LayoutError::kUnsupportedProperty;
                } else if (std::strcmp(key,"glyphFallback")==0) {
                    bit=1U<<14;
                    Span value{}; char fallback[40]{};
                    if (!parser_.ascii_string(&value,fallback,sizeof(fallback))) return LayoutError::kExpectedString;
                    if (fallback[0] != '\0' && std::strcmp(fallback,"compatibility-error")!=0)
                        return LayoutError::kUnsupportedProperty;
                } else if (std::strcmp(key,"text")==0) {
                    if (!parser_.next_is('"')) return LayoutError::kExpectedString;
                    if (!parser_.string(&text_span)) return LayoutError::kExpectedString;
                    if (!valid_printable_ascii_json_string(text_span,watch::rendering::kR1FontMaxCharacters))
                        return LayoutError::kUnsupportedProperty;
                    has_text=true;
                } else if (std::strcmp(key,"textStyle")==0) {
                    // all_seen tracks this key; the compact uint16_t renderer
                    // property mask has no remaining bit for nested objects.
                    const LayoutError style_error=parse_text_style(&text_style_has_fill);
                    if (style_error!=LayoutError::kOk) return style_error;
                } else if (std::strcmp(key,"style")==0) {
                    bit=0;
                    const LayoutError style_error=parse_style(&style_has_fill,&style_has_stroke,
                                                              &style_has_corner_radius,&style_corner_radius);
                    if (style_error!=LayoutError::kOk) return style_error;
                } else if (std::strcmp(key,"renderHints")==0) {
                    bit=0;
                    const LayoutError hints_error=parse_render_hints();
                    if (hints_error!=LayoutError::kOk) return hints_error;
                } else if (std::strcmp(key,"handConfig")==0) {
                    bit=0;
                    const LayoutError hand_error=parse_hand_config(&hand_config_nonempty);
                    if (hand_error!=LayoutError::kOk) return hand_error;
                } else {
                    // Remaining schema-shaped nested properties are syntax checked
                    // here; their renderer-specific ranges are a follow-up gate.
                    if (!parser_.skip_value()) return LayoutError::kUnexpectedToken;
                }
                if (bit != 0) {
                    if ((seen & bit) != 0) return LayoutError::kDuplicateField;
                    seen=static_cast<uint16_t>(seen|bit);
                }
                parser_.skip_ws();
                if (parser_.consume('}')) break;
                if (!parser_.consume(',')) return LayoutError::kUnexpectedToken;
                parser_.skip_ws();
            }
        }
        if ((seen & 0x0fU) != 0x0fU) return LayoutError::kMissingField;
        if (hand_config_nonempty && type_code != 3)
            return LayoutError::kUnsupportedProperty;
        if (has_clock_mode &&
            ((type_code == 3 && std::strcmp(clock_mode,"analog")!=0) ||
             (type_code == 2 && std::strcmp(clock_mode,"digital")!=0) ||
             (type_code != 2 && type_code != 3)))
            return LayoutError::kUnsupportedProperty;
        if ((has_show_seconds || has_show_am_pm) && type_code != 2)
            return LayoutError::kUnsupportedProperty;
        if (has_show_am_pm &&
            ((show_am_pm && (!has_time_format || std::strcmp(time_format,"12h")!=0)) ||
             (!show_am_pm && has_time_format && std::strcmp(time_format,"12h")==0)))
            return LayoutError::kUnsupportedProperty;
        if (style_has_stroke && type_code != 6)
            return LayoutError::kUnsupportedProperty;
        if (style_has_fill && type_code != 6 && !text_style_has_fill)
            return LayoutError::kUnsupportedProperty;
        if (style_has_corner_radius && style_corner_radius > 0 &&
            (type_code != 6 || std::strcmp(shape_name,"rounded-rect") != 0))
            return LayoutError::kUnsupportedProperty;
        if ((type_code == 1 && (!has_text || has_data_binding)) ||
            (type_code == 2 && (!has_data_binding || std::strcmp(binding_source,"time")!=0)) ||
            (type_code == 4 && (!has_data_binding || std::strcmp(binding_source,"date")!=0)) ||
            (type_code == 5 && (!has_data_binding || std::strcmp(binding_source,"temperature")!=0)) ||
            (type_code != 1 && type_code != 2 && type_code != 4 && type_code != 5 && has_data_binding) ||
            (type_code == 8 && !has_wave_config)) return LayoutError::kUnsupportedProperty;
        if (has_data_binding && !valid_data_format(binding_format,type_code))
            return LayoutError::kUnsupportedProperty;
        if ((has_shape && type_code != 6) ||
            ((has_show_seconds || has_show_am_pm) && type_code != 2) ||
            (has_wave_config && type_code != 8) ||
            (has_condition && type_code != 5)) return LayoutError::kUnsupportedProperty;
        if (type_code == 7) {
            if (!has_asset) return LayoutError::kInvalidAssetReference;
            int asset_index = -1;
            for (uint16_t i=0;i<manifest_.asset_count;++i) {
                if (std::strcmp(asset_id,manifest_.assets[i].asset_id)==0) {
                    asset_index=static_cast<int>(i); break;
                }
            }
            if (asset_index < 0 || asset_index >= 16) return LayoutError::kInvalidAssetReference;
            referenced_assets_=static_cast<uint16_t>(referenced_assets_|(1U<<asset_index));
            if (asset_span.offset > std::numeric_limits<uint32_t>::max()) return LayoutError::kInvalidAssetReference;
        } else if (has_asset) return LayoutError::kUnsupportedProperty;
        if (type_code == 5 && has_condition)
            actual_capabilities_|=kManifestCapabilityWeatherCondition;
        for (uint16_t i=0;i<object_count_;++i) {
            const LayoutObjectView& prior=workspace_.objects[i];
            if (prior.id_length == id_span.length-2 &&
                std::memcmp(package_.layout_json+prior.id_offset,
                            id_span.data+1,id_span.length-2)==0)
                return LayoutError::kDuplicateObjectId;
        }
        const size_t object_end=parser_.position();
        LayoutObjectView& record=workspace_.objects[object_count_++];
        record.object_offset=static_cast<uint32_t>(object_start);
        record.object_length=static_cast<uint32_t>(object_end-object_start);
        record.id_offset=static_cast<uint32_t>(id_span.offset+1);
        record.id_length=static_cast<uint8_t>(id_span.length-2);
        record.type_code=type_code;
        record.asset_index=0xff;

        if (workspace_.r1_objects != nullptr) {
            R1LayoutObjectView& r1_record =
                workspace_.r1_objects[object_count_ - 1U];
            r1_record = R1LayoutObjectView{};
            r1_record.type_code = type_code;
            r1_record.x = current_transform_.x;
            r1_record.y = current_transform_.y;
            r1_record.width = current_transform_.width;
            r1_record.height = current_transform_.height;
            r1_record.z_index = current_transform_.z_index;
            r1_record.visible = object_visible;
            r1_record.shape_code = shape_code;
            r1_record.text_scale = current_text_style_.scale;
            r1_record.text_alignment = current_text_style_.alignment;
            r1_record.color_rgb565 = type_code == 1
                ? current_text_style_.fill_rgb565
                : current_style_.fill_rgb565;
            if (has_text && text_span.length >= 2U) {
                r1_record.text_offset =
                    static_cast<uint32_t>(text_span.offset + 1U);
                r1_record.text_length =
                    static_cast<uint16_t>(text_span.length - 2U);
            }
            bool text_is_raw_ascii = has_text && text_span.length >= 2U;
            if (text_is_raw_ascii) {
                for (size_t i = 1U; i + 1U < text_span.length; ++i) {
                    const uint8_t c = text_span.data[i];
                    if (c < 0x20U || c > 0x7eU || c == '\\') {
                        text_is_raw_ascii = false;
                        break;
                    }
                }
            }
            const uint32_t r1_text_mask = (1U << 0) | (1U << 1) | (1U << 2) |
                (1U << 3) | (1U << 4) | (1U << 5) | (1U << 16) | (1U << 17);
            const uint32_t r1_shape_mask = (1U << 0) | (1U << 1) | (1U << 2) |
                (1U << 3) | (1U << 4) | (1U << 5) | (1U << 6) | (1U << 8);
            const bool r1_fields_only = type_code == 1
                ? (all_seen & ~r1_text_mask) == 0U
                : (all_seen & ~r1_shape_mask) == 0U;
            const bool text_r1 = type_code == 1 && r1_fields_only &&
                !has_data_binding && text_is_raw_ascii &&
                text_style_has_fill && current_text_style_.has_fill &&
                current_text_style_.wfs_mono_font &&
                current_text_style_.supported_font_size &&
                current_text_style_.supported_font_weight &&
                current_text_style_.identity_scale;
            const bool shape_r1 = type_code == 6 && r1_fields_only && !has_data_binding &&
                (shape_code == 1U || shape_code == 2U) &&
                style_has_fill && current_style_.has_fill &&
                !style_has_stroke && !current_style_.has_stroke &&
                (!style_has_corner_radius || style_corner_radius == 0U);
            r1_record.r1_renderable = current_transform_.valid &&
                (text_r1 || shape_r1);
        }
        if (type_code==7) {
            for (uint16_t i=0;i<manifest_.asset_count;++i)
                if (std::strcmp(asset_id,manifest_.assets[i].asset_id)==0)
                    record.asset_index=static_cast<uint8_t>(i);
        }
        return LayoutError::kOk;
    }

    const PackageView& package_;
    const ManifestView& manifest_;
    const LayoutLimits& limits_;
    LayoutWorkspace& workspace_;
    Parser parser_;
    Span design_id_{}, name_{}, profile_{}, manifest_design_id_{}, manifest_name_{};
    uint16_t object_count_=0, actual_capabilities_=0, referenced_assets_=0;
    uint16_t background_rgb565_ = 0U;
    TransformCapture current_transform_{};
    StyleCapture current_style_{};
    TextStyleCapture current_text_style_{};
};

}  // namespace

LayoutError validate_layout(const PackageView& package, const ManifestView& manifest,
                            const LayoutLimits& limits, LayoutWorkspace* workspace,
                            LayoutView* output) {
    if (output == nullptr) return LayoutError::kNullOutput;
    *output = LayoutView{};
    if (workspace == nullptr) return LayoutError::kNullWorkspace;
    if (package.layout_json == nullptr) return LayoutError::kNullInput;
    if (manifest.design_id_json == nullptr || manifest.name_json == nullptr)
        return LayoutError::kManifestMismatch;
    // Manifest strings are already validated quoted JSON spans. The layout must
    // preserve the same exact JSON serialization for these exporter-owned fields.
    LayoutParser parser(package,manifest,limits,*workspace);
    const LayoutError result = parser.run(output);
    if (result != LayoutError::kOk) {
        for (size_t i = 0; i < workspace->object_capacity; ++i) {
            workspace->objects[i] = LayoutObjectView{};
        }
        *output = LayoutView{};
    }
    return result;
}

const char* layout_error_name(LayoutError error) {
    switch (error) {
        case LayoutError::kOk: return "ok";
        case LayoutError::kNullInput: return "null_input";
        case LayoutError::kNullOutput: return "null_output";
        case LayoutError::kNullWorkspace: return "null_workspace";
        case LayoutError::kLayoutTooLarge: return "layout_too_large";
        case LayoutError::kJsonSyntax: return "json_syntax";
        case LayoutError::kExpectedObject: return "expected_object";
        case LayoutError::kExpectedArray: return "expected_array";
        case LayoutError::kExpectedString: return "expected_string";
        case LayoutError::kExpectedNumber: return "expected_number";
        case LayoutError::kUnexpectedToken: return "unexpected_token";
        case LayoutError::kUnknownField: return "unknown_field";
        case LayoutError::kDuplicateField: return "duplicate_field";
        case LayoutError::kMissingField: return "missing_field";
        case LayoutError::kUnsupportedVersion: return "unsupported_version";
        case LayoutError::kProfileMismatch: return "profile_mismatch";
        case LayoutError::kManifestMismatch: return "manifest_mismatch";
        case LayoutError::kInvalidCanvas: return "invalid_canvas";
        case LayoutError::kTooManyObjects: return "too_many_objects";
        case LayoutError::kScratchTooSmall: return "scratch_too_small";
        case LayoutError::kInvalidObjectId: return "invalid_object_id";
        case LayoutError::kDuplicateObjectId: return "duplicate_object_id";
        case LayoutError::kInvalidObjectType: return "invalid_object_type";
        case LayoutError::kInvalidTransform: return "invalid_transform";
        case LayoutError::kUnsupportedProperty: return "unsupported_property";
        case LayoutError::kInvalidAssetReference: return "invalid_asset_reference";
        case LayoutError::kUnusedAsset: return "unused_asset";
        case LayoutError::kInvalidWeatherFields: return "invalid_weather_fields";
        case LayoutError::kCapabilityMismatch: return "capability_mismatch";
    }
    return "unknown";
}

}  // namespace watch::wfs::v1
