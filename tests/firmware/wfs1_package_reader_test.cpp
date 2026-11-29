#include "wfs1_package_reader.h"
#include "wfs1_json_validator.h"

#include <openssl/evp.h>

#include <cassert>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

using watch::wfs::v1::PackageError;
using watch::wfs::v1::PackageView;
using watch::wfs::v1::Sha256Function;
using watch::wfs::v1::crc32_ieee;
using watch::wfs::v1::parse_package;
using watch::wfs::v1::validate_json_syntax;

namespace {

struct HashOptions { bool fail = false; };

bool openssl_sha256(const uint8_t* data, size_t length, uint8_t output[32], void* context) {
    const auto* options = static_cast<const HashOptions*>(context);
    if (options != nullptr && options->fail) return false;
    EVP_MD_CTX* md = EVP_MD_CTX_new();
    if (md == nullptr) return false;
    unsigned int output_length = 0;
    const bool ok =
        EVP_DigestInit_ex(md, EVP_sha256(), nullptr) == 1 &&
        EVP_DigestUpdate(md, data, length) == 1 &&
        EVP_DigestFinal_ex(md, output, &output_length) == 1 &&
        output_length == 32;
    EVP_MD_CTX_free(md);
    return ok;
}

std::vector<uint8_t> read_file(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    assert(input.good());
    return std::vector<uint8_t>(
        std::istreambuf_iterator<char>(input),
        std::istreambuf_iterator<char>());
}

uint32_t read_u32(const std::vector<uint8_t>& data, size_t offset) {
    return static_cast<uint32_t>(data[offset]) |
           (static_cast<uint32_t>(data[offset + 1]) << 8) |
           (static_cast<uint32_t>(data[offset + 2]) << 16) |
           (static_cast<uint32_t>(data[offset + 3]) << 24);
}

void write_u32(std::vector<uint8_t>& data, size_t offset, uint32_t value) {
    data[offset] = static_cast<uint8_t>(value);
    data[offset + 1] = static_cast<uint8_t>(value >> 8);
    data[offset + 2] = static_cast<uint8_t>(value >> 16);
    data[offset + 3] = static_cast<uint8_t>(value >> 24);
}

void refresh_header_crc(std::vector<uint8_t>& data) {
    write_u32(data, 56, crc32_ieee(data.data(), 56));
}

PackageError parse_error(
    const std::vector<uint8_t>& bytes,
    Sha256Function hash = openssl_sha256,
    void* context = nullptr) {
    PackageView view{};
    return parse_package(bytes.data(), bytes.size(), hash, context, &view);
}

void test_golden_fixture(
    const std::string& path,
    size_t expected_length,
    uint16_t expected_assets,
    size_t expected_manifest,
    size_t expected_layout,
    size_t expected_asset_bytes) {
    const auto bytes = read_file(path);
    assert(bytes.size() == expected_length);
    PackageView view{};
    const auto result = parse_package(bytes.data(), bytes.size(), openssl_sha256, nullptr, &view);
    assert(result == PackageError::kOk);
    assert(view.manifest_json == bytes.data() + 64);
    assert(view.manifest_length == expected_manifest);
    assert(view.layout_json == view.manifest_json + expected_manifest);
    assert(view.layout_length == expected_layout);
    assert(view.asset_data == view.layout_json + expected_layout);
    assert(view.asset_data_length == expected_asset_bytes);
    assert(view.asset_count == expected_assets);
    assert(std::memcmp(view.payload_sha256, bytes.data() + 24, 32) == 0);
    assert(validate_json_syntax(view.manifest_json, view.manifest_length).ok());
}

uint32_t reference_crc32_bitwise(const uint8_t* data, size_t length) {
    uint32_t crc = 0xffffffffU;
    for (size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8; ++bit) {
            crc = (crc & 1U) != 0
                      ? ((crc >> 1U) ^ 0xedb88320U)
                      : (crc >> 1U);
        }
    }
    return crc ^ 0xffffffffU;
}

void test_crc32_reference_vectors() {
    constexpr char input[] = "123456789";
    assert(crc32_ieee(
        reinterpret_cast<const uint8_t*>(input), sizeof(input) - 1) == 0xcbf43926U);
    assert(crc32_ieee(nullptr, 0) == 0U);

    std::vector<uint8_t> sample(4097);
    for (size_t i = 0; i < sample.size(); ++i) {
        sample[i] = static_cast<uint8_t>((i * 37U + (i >> 3U)) & 0xffU);
    }
    assert(crc32_ieee(sample.data(), sample.size()) ==
           reference_crc32_bitwise(sample.data(), sample.size()));
    assert(crc32_ieee(nullptr, 1) == 0U);
}

void test_invalid_inputs() {
    PackageView view{};
    assert(parse_package(nullptr, 64, openssl_sha256, nullptr, &view) == PackageError::kNullInput);
    const uint8_t byte = 0;
    assert(parse_package(&byte, 1, openssl_sha256, nullptr, &view) == PackageError::kTruncatedHeader);
    const auto valid = read_file("tests/fixtures/wfs-v1-golden.wfs");
    assert(parse_package(valid.data(), valid.size(), openssl_sha256, nullptr, nullptr) == PackageError::kNullOutput);
}

void test_header_rejections() {
    const auto valid = read_file("tests/fixtures/wfs-v1-golden.wfs");
    auto mutated = valid;
    mutated[0] = 0;
    assert(parse_error(mutated) == PackageError::kBadMagic);
    mutated = valid;
    mutated[4] = 2;
    assert(parse_error(mutated) == PackageError::kUnsupportedVersion);
    mutated = valid;
    mutated[6] = 63;
    assert(parse_error(mutated) == PackageError::kBadHeaderSize);
    mutated = valid;
    mutated[18] = 1;
    assert(parse_error(mutated) == PackageError::kReservedFieldNonZero);
    mutated = valid;
    mutated[60] = 1;
    assert(parse_error(mutated) == PackageError::kReservedFieldNonZero);
    mutated = valid;
    mutated[56] ^= 0x01;
    assert(parse_error(mutated) == PackageError::kHeaderCrcMismatch);
}

void test_length_rejections() {
    const auto valid = read_file("tests/fixtures/wfs-v1-golden.wfs");
    auto mutated = valid;
    write_u32(mutated, 20, read_u32(mutated, 20) + 1);
    refresh_header_crc(mutated);
    assert(parse_error(mutated) == PackageError::kPayloadLengthMismatch);
    mutated = valid;
    write_u32(mutated, 8, 0xffffffffU);
    refresh_header_crc(mutated);
    assert(parse_error(mutated) == PackageError::kInvalidSectionLengths);
    mutated = valid;
    write_u32(mutated, 8, 0);
    refresh_header_crc(mutated);
    assert(parse_error(mutated) == PackageError::kInvalidSectionLengths);
    mutated = valid;
    write_u32(mutated, 12, 0);
    refresh_header_crc(mutated);
    assert(parse_error(mutated) == PackageError::kInvalidSectionLengths);
}

void test_digest_rejections() {
    const auto valid = read_file("tests/fixtures/wfs-v1-golden.wfs");
    auto mutated = valid;
    mutated.back() ^= 0x01;
    assert(parse_error(mutated) == PackageError::kPayloadSha256Mismatch);
    assert(parse_error(valid, nullptr) == PackageError::kSha256Unavailable);
    HashOptions options{true};
    assert(parse_error(valid, openssl_sha256, &options) == PackageError::kSha256Failure);
}

}  // namespace

int main() {
    test_crc32_reference_vectors();
    test_golden_fixture("tests/fixtures/wfs-v1-golden.wfs", 943, 0, 277, 602, 0);
    test_golden_fixture("tests/fixtures/wfs-v1-golden-image.wfs", 1070, 1, 478, 520, 8);
    test_golden_fixture("tests/fixtures/wfs-v1-golden-multi-image.wfs", 1778, 2, 705, 993, 16);
    test_invalid_inputs();
    test_header_rejections();
    test_length_rejections();
    test_digest_rejections();
    std::cout << "WFS1 C++ package-reader tests: PASS (3 golden packages, malformed headers and CRC32 reference cases)\n";
    return 0;
}
