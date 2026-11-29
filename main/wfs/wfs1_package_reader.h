#pragma once

#include <cstddef>
#include <cstdint>

namespace watch::wfs::v1 {

constexpr size_t kPackageHeaderSize = 64;
constexpr uint16_t kPackageFormatVersion = 1;

enum class PackageError : uint8_t {
    kOk = 0,
    kNullInput,
    kNullOutput,
    kTruncatedHeader,
    kBadMagic,
    kUnsupportedVersion,
    kBadHeaderSize,
    kReservedFieldNonZero,
    kHeaderCrcMismatch,
    kPayloadLengthMismatch,
    kInvalidSectionLengths,
    kSha256Unavailable,
    kSha256Failure,
    kPayloadSha256Mismatch,
};

// Non-owning view: every pointer below refers into the caller-owned input
// buffer passed to parse_package(). Do not free, mutate, or reuse that buffer
// while this view is in use; never retain the view beyond the buffer lifetime.
struct PackageView {
    const uint8_t* manifest_json = nullptr;
    size_t manifest_length = 0;
    const uint8_t* layout_json = nullptr;
    size_t layout_length = 0;
    const uint8_t* asset_data = nullptr;
    size_t asset_data_length = 0;
    // Untrusted value copied from the package header. Do not use for allocation
    // or iteration until the manifest parser validates it against the asset table.
    uint16_t asset_count = 0;
    const uint8_t* payload_sha256 = nullptr;
};

using Sha256Function = bool (*)(
    const uint8_t* data,
    size_t length,
    uint8_t output[32],
    void* context);

// Parses and integrity-checks the WFS1 envelope without allocating memory.
// The input buffer must remain alive while the returned PackageView is used.
// JSON semantics and manifest asset-table validation are deliberately separate.
PackageError parse_package(
    const uint8_t* data,
    size_t length,
    Sha256Function sha256,
    void* sha256_context,
    PackageView* output);

uint32_t crc32_ieee(const uint8_t* data, size_t length);
const char* package_error_name(PackageError error);

}  // namespace watch::wfs::v1
