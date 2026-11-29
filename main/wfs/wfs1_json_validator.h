#pragma once

#include <cstddef>
#include <cstdint>

namespace watch::wfs::v1 {

constexpr size_t kJsonMaximumNestingDepth = 8;

enum class JsonError : uint8_t {
    kOk = 0,
    kNullInput,
    kEmptyInput,
    kUnexpectedEnd,
    kUnexpectedToken,
    kInvalidUtf8,
    kInvalidEscape,
    kInvalidUnicodeEscape,
    kInvalidSurrogate,
    kUnescapedControlCharacter,
    kInvalidNumber,
    kNestingTooDeep,
    kTrailingData,
};

struct JsonValidationResult {
    JsonError error = JsonError::kOk;
    size_t error_offset = 0;

    constexpr bool ok() const { return error == JsonError::kOk; }
};

// Validates one complete UTF-8 JSON value without allocating or copying input.
// The input is a byte span and does not need to be NUL-terminated.
// Duplicate object keys are syntactically legal JSON; the WFS manifest
// semantic validator is responsible for rejecting duplicate contract keys.
JsonValidationResult validate_json_syntax(
    const uint8_t* data,
    size_t length);

const char* json_error_name(JsonError error);

}  // namespace watch::wfs::v1
