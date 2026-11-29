#include "wfs1_json_validator.h"

namespace watch::wfs::v1 {
namespace {

class JsonParser {
public:
    JsonParser(const uint8_t* data, size_t length)
        : data_(data), length_(length) {}

    JsonValidationResult run() {
        skip_whitespace();
        if (position_ == length_) {
            return result(JsonError::kEmptyInput);
        }
        if (!parse_value(0)) {
            return result(error_);
        }
        skip_whitespace();
        if (position_ != length_) {
            return result(JsonError::kTrailingData);
        }
        return result(JsonError::kOk);
    }

private:
    JsonValidationResult result(JsonError error) const {
        return JsonValidationResult{error, error == JsonError::kOk ? 0 : error_offset_};
    }

    bool fail(JsonError error) {
        if (error_ == JsonError::kOk) {
            error_ = error;
            error_offset_ = position_;
        }
        return false;
    }

    void skip_whitespace() {
        while (position_ < length_) {
            const uint8_t value = data_[position_];
            if (value != 0x20 && value != 0x09 &&
                value != 0x0a && value != 0x0d) {
                break;
            }
            ++position_;
        }
    }

    bool consume(uint8_t expected) {
        if (position_ >= length_ || data_[position_] != expected) {
            return false;
        }
        ++position_;
        return true;
    }

    bool parse_value(size_t open_container_depth) {
        skip_whitespace();
        if (position_ >= length_) {
            return fail(JsonError::kUnexpectedEnd);
        }

        switch (data_[position_]) {
            case '{':
                return parse_object(open_container_depth + 1);
            case '[':
                return parse_array(open_container_depth + 1);
            case '"':
                return parse_string();
            case 't':
                return parse_literal("true");
            case 'f':
                return parse_literal("false");
            case 'n':
                return parse_literal("null");
            default:
                if (data_[position_] == '-' ||
                    (data_[position_] >= '0' && data_[position_] <= '9')) {
                    return parse_number();
                }
                return fail(JsonError::kUnexpectedToken);
        }
    }

    bool parse_object(size_t depth) {
        if (depth > kJsonMaximumNestingDepth) {
            return fail(JsonError::kNestingTooDeep);
        }
        ++position_;  // {
        skip_whitespace();
        if (consume('}')) {
            return true;
        }

        while (position_ < length_) {
            if (data_[position_] != '"') {
                return fail(JsonError::kUnexpectedToken);
            }
            if (!parse_string()) {
                return false;
            }
            skip_whitespace();
            if (!consume(':')) {
                return fail(position_ >= length_
                                ? JsonError::kUnexpectedEnd
                                : JsonError::kUnexpectedToken);
            }
            if (!parse_value(depth)) {
                return false;
            }
            skip_whitespace();
            if (consume('}')) {
                return true;
            }
            if (!consume(',')) {
                return fail(position_ >= length_
                                ? JsonError::kUnexpectedEnd
                                : JsonError::kUnexpectedToken);
            }
            skip_whitespace();
        }
        return fail(JsonError::kUnexpectedEnd);
    }

    bool parse_array(size_t depth) {
        if (depth > kJsonMaximumNestingDepth) {
            return fail(JsonError::kNestingTooDeep);
        }
        ++position_;  // [
        skip_whitespace();
        if (consume(']')) {
            return true;
        }

        while (position_ < length_) {
            if (!parse_value(depth)) {
                return false;
            }
            skip_whitespace();
            if (consume(']')) {
                return true;
            }
            if (!consume(',')) {
                return fail(position_ >= length_
                                ? JsonError::kUnexpectedEnd
                                : JsonError::kUnexpectedToken);
            }
            skip_whitespace();
        }
        return fail(JsonError::kUnexpectedEnd);
    }

    bool parse_hex_quad(uint16_t* output) {
        uint16_t value = 0;
        for (uint8_t i = 0; i < 4; ++i) {
            if (position_ >= length_) {
                return fail(JsonError::kUnexpectedEnd);
            }
            const uint8_t c = data_[position_++];
            uint8_t digit = 0;
            if (c >= '0' && c <= '9') {
                digit = static_cast<uint8_t>(c - '0');
            } else if (c >= 'a' && c <= 'f') {
                digit = static_cast<uint8_t>(c - 'a' + 10);
            } else if (c >= 'A' && c <= 'F') {
                digit = static_cast<uint8_t>(c - 'A' + 10);
            } else {
                return fail(JsonError::kInvalidUnicodeEscape);
            }
            value = static_cast<uint16_t>((value << 4U) | digit);
        }
        *output = value;
        return true;
    }

    bool parse_unicode_escape() {
        uint16_t first = 0;
        if (!parse_hex_quad(&first)) {
            return false;
        }
        if (first >= 0xdc00U && first <= 0xdfffU) {
            return fail(JsonError::kInvalidSurrogate);
        }
        if (first < 0xd800U || first > 0xdbffU) {
            return true;
        }

        if (length_ - position_ < 2 ||
            data_[position_] != '\\' ||
            data_[position_ + 1] != 'u') {
            return fail(JsonError::kInvalidSurrogate);
        }
        position_ += 2;
        uint16_t second = 0;
        if (!parse_hex_quad(&second)) {
            return false;
        }
        if (second < 0xdc00U || second > 0xdfffU) {
            return fail(JsonError::kInvalidSurrogate);
        }
        return true;
    }

    bool parse_utf8_sequence() {
        const size_t start = position_;
        const uint8_t first = data_[position_++];
        uint32_t codepoint = 0;
        uint8_t continuation_count = 0;

        if (first >= 0xc2 && first <= 0xdf) {
            codepoint = first & 0x1fU;
            continuation_count = 1;
        } else if (first >= 0xe0 && first <= 0xef) {
            codepoint = first & 0x0fU;
            continuation_count = 2;
        } else if (first >= 0xf0 && first <= 0xf4) {
            codepoint = first & 0x07U;
            continuation_count = 3;
        } else {
            position_ = start;
            return fail(JsonError::kInvalidUtf8);
        }

        if (length_ - position_ < continuation_count) {
            position_ = start;
            return fail(JsonError::kInvalidUtf8);
        }
        for (uint8_t i = 0; i < continuation_count; ++i) {
            const uint8_t next = data_[position_++];
            if ((next & 0xc0U) != 0x80U) {
                position_ = start;
                return fail(JsonError::kInvalidUtf8);
            }
            codepoint = (codepoint << 6U) | (next & 0x3fU);
        }

        if ((continuation_count == 1 && codepoint < 0x80U) ||
            (continuation_count == 2 && codepoint < 0x800U) ||
            (continuation_count == 3 && codepoint < 0x10000U) ||
            (codepoint >= 0xd800U && codepoint <= 0xdfffU) ||
            codepoint > 0x10ffffU) {
            position_ = start;
            return fail(JsonError::kInvalidUtf8);
        }
        return true;
    }

    bool parse_string() {
        if (!consume('"')) {
            return fail(JsonError::kUnexpectedToken);
        }
        while (position_ < length_) {
            const uint8_t value = data_[position_];
            if (value == '"') {
                ++position_;
                return true;
            }
            if (value == '\\') {
                ++position_;
                if (position_ >= length_) {
                    return fail(JsonError::kUnexpectedEnd);
                }
                const uint8_t escaped = data_[position_++];
                switch (escaped) {
                    case '"':
                    case '\\':
                    case '/':
                    case 'b':
                    case 'f':
                    case 'n':
                    case 'r':
                    case 't':
                        break;
                    case 'u':
                        if (!parse_unicode_escape()) {
                            return false;
                        }
                        break;
                    default:
                        return fail(JsonError::kInvalidEscape);
                }
                continue;
            }
            if (value < 0x20U) {
                return fail(JsonError::kUnescapedControlCharacter);
            }
            if (value < 0x80U) {
                ++position_;
                continue;
            }
            if (!parse_utf8_sequence()) {
                return false;
            }
        }
        return fail(JsonError::kUnexpectedEnd);
    }

    bool parse_number() {
        if (consume('-') && position_ >= length_) {
            return fail(JsonError::kInvalidNumber);
        }

        if (consume('0')) {
            if (position_ < length_ &&
                data_[position_] >= '0' && data_[position_] <= '9') {
                return fail(JsonError::kInvalidNumber);
            }
        } else {
            if (position_ >= length_ ||
                data_[position_] < '1' || data_[position_] > '9') {
                return fail(JsonError::kInvalidNumber);
            }
            while (position_ < length_ &&
                   data_[position_] >= '0' && data_[position_] <= '9') {
                ++position_;
            }
        }

        if (consume('.')) {
            const size_t fraction_start = position_;
            while (position_ < length_ &&
                   data_[position_] >= '0' && data_[position_] <= '9') {
                ++position_;
            }
            if (position_ == fraction_start) {
                return fail(JsonError::kInvalidNumber);
            }
        }

        if (position_ < length_ &&
            (data_[position_] == 'e' || data_[position_] == 'E')) {
            ++position_;
            if (position_ < length_ &&
                (data_[position_] == '+' || data_[position_] == '-')) {
                ++position_;
            }
            const size_t exponent_start = position_;
            while (position_ < length_ &&
                   data_[position_] >= '0' && data_[position_] <= '9') {
                ++position_;
            }
            if (position_ == exponent_start) {
                return fail(JsonError::kInvalidNumber);
            }
        }
        return true;
    }

    bool parse_literal(const char* literal) {
        size_t index = 0;
        while (literal[index] != '\0') {
            if (position_ >= length_ ||
                data_[position_] != static_cast<uint8_t>(literal[index])) {
                return fail(position_ >= length_
                                ? JsonError::kUnexpectedEnd
                                : JsonError::kUnexpectedToken);
            }
            ++position_;
            ++index;
        }
        return true;
    }

    const uint8_t* data_;
    size_t length_;
    size_t position_ = 0;
    JsonError error_ = JsonError::kOk;
    size_t error_offset_ = 0;
};

}  // namespace

JsonValidationResult validate_json_syntax(const uint8_t* data, size_t length) {
    if (data == nullptr) {
        return JsonValidationResult{JsonError::kNullInput, 0};
    }
    return JsonParser(data, length).run();
}

const char* json_error_name(JsonError error) {
    switch (error) {
        case JsonError::kOk: return "ok";
        case JsonError::kNullInput: return "null_input";
        case JsonError::kEmptyInput: return "empty_input";
        case JsonError::kUnexpectedEnd: return "unexpected_end";
        case JsonError::kUnexpectedToken: return "unexpected_token";
        case JsonError::kInvalidUtf8: return "invalid_utf8";
        case JsonError::kInvalidEscape: return "invalid_escape";
        case JsonError::kInvalidUnicodeEscape: return "invalid_unicode_escape";
        case JsonError::kInvalidSurrogate: return "invalid_surrogate";
        case JsonError::kUnescapedControlCharacter: return "unescaped_control_character";
        case JsonError::kInvalidNumber: return "invalid_number";
        case JsonError::kNestingTooDeep: return "nesting_too_deep";
        case JsonError::kTrailingData: return "trailing_data";
    }
    return "unknown";
}

}  // namespace watch::wfs::v1
