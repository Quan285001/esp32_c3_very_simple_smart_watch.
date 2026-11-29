#include "wfs1_json_validator.h"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>

using watch::wfs::v1::JsonError;
using watch::wfs::v1::JsonValidationResult;
using watch::wfs::v1::kJsonMaximumNestingDepth;
using watch::wfs::v1::validate_json_syntax;

namespace {

JsonValidationResult validate(const std::string& value) {
    return validate_json_syntax(
        reinterpret_cast<const uint8_t*>(value.data()), value.size());
}

void expect_valid(const std::string& value) {
    const auto result = validate(value);
    assert(result.error == JsonError::kOk);
}

void expect_invalid(const std::string& value) {
    const auto result = validate(value);
    assert(result.error != JsonError::kOk);
}

void test_valid_json_values() {
    expect_valid(R"({"a":1,"b":true,"c":null,"d":[-1,0,2.5,3e+4]})");
    expect_valid(" \t\r\n { \"text\" : \"escaped \\\" quote \\n \\u0041\", \"empty\": [] } ");
    expect_valid(R"({"unicode":"Tiếng Việt — 時計 — 😀"})");
    expect_valid(R"({"surrogate":"\uD83D\uDE00"})");
    expect_valid(R"({"slash":"\/","backslash":"\\","control":"\b\f\n\r\t"})");
}

void test_invalid_json_grammar() {
    expect_invalid("");
    expect_invalid("   \n ");
    expect_invalid("{");
    expect_invalid("[1,");
    expect_invalid(R"({"a":})");
    expect_invalid(R"({"a" 1})");
    expect_invalid(R"({"a":1,})");
    expect_invalid("[1 2]");
    expect_invalid("true false");
    expect_invalid(R"({"a":1} trailing)");
    expect_invalid(R"("unterminated)");
}

void test_invalid_escapes_and_controls() {
    expect_invalid(R"({"x":"\q"})");
    expect_invalid(R"({"x":"\u12G4"})");
    expect_invalid(R"({"x":"\uD800"})");
    expect_invalid(R"({"x":"\uDC00"})");
    expect_invalid(R"({"x":"\uD800\u0041"})");

    std::string raw_control = "{\"x\":\"";
    raw_control.push_back('\n');
    raw_control += "\"}";
    expect_invalid(raw_control);
}

void test_invalid_utf8() {
    const uint8_t invalid_sequences[][4] = {
        {0xc0, 0xaf, 0, 0},       // overlong encoding
        {0x80, 0, 0, 0},          // stray continuation
        {0xe2, 0x82, 0, 0},       // truncated sequence
        {0xed, 0xa0, 0x80, 0},    // UTF-8 encoded surrogate
        {0xf4, 0x90, 0x80, 0x80}, // above U+10FFFF
    };
    const size_t lengths[] = {2, 1, 2, 3, 4};

    for (size_t i = 0; i < sizeof(lengths) / sizeof(lengths[0]); ++i) {
        std::string value = "{\"x\":\"";
        for (size_t j = 0; j < lengths[i]; ++j) {
            value.push_back(static_cast<char>(invalid_sequences[i][j]));
        }
        value += "\"}";
        expect_invalid(value);
    }
}

void test_number_grammar() {
    expect_valid(R"([0,-0,10,-10,0.0,-0.25,1e2,1E-2,1.2e+3])");
    expect_invalid("[01]");
    expect_invalid("[+1]");
    expect_invalid("[.5]");
    expect_invalid("[1.]");
    expect_invalid("[1e]");
    expect_invalid("[1e+]");
    expect_invalid("[--1]");
}

void test_nesting_limit() {
    std::string at_limit;
    for (size_t i = 0; i < kJsonMaximumNestingDepth; ++i) at_limit.push_back('[');
    at_limit += "0";
    for (size_t i = 0; i < kJsonMaximumNestingDepth; ++i) at_limit.push_back(']');
    expect_valid(at_limit);

    std::string beyond_limit;
    for (size_t i = 0; i <= kJsonMaximumNestingDepth; ++i) beyond_limit.push_back('[');
    beyond_limit += "0";
    for (size_t i = 0; i <= kJsonMaximumNestingDepth; ++i) beyond_limit.push_back(']');
    const auto result = validate(beyond_limit);
    assert(result.error == JsonError::kNestingTooDeep);
}

void test_duplicate_keys_are_valid_json_syntax() {
    // Duplicate object keys are a semantic ambiguity, not a JSON grammar error.
    // The WFS1 manifest validator must reject duplicates in its contract fields.
    expect_valid(R"({"required":1,"required":2})");
}

void test_null_input() {
    const auto result = validate_json_syntax(nullptr, 0);
    assert(result.error == JsonError::kNullInput);
}

}  // namespace

int main() {
    test_valid_json_values();
    test_invalid_json_grammar();
    test_invalid_escapes_and_controls();
    test_invalid_utf8();
    test_number_grammar();
    test_nesting_limit();
    test_duplicate_keys_are_valid_json_syntax();
    test_null_input();
    std::cout << "WFS1 JSON syntax tests: PASS (grammar, UTF-8, escapes, numbers and depth)\n";
    return 0;
}
