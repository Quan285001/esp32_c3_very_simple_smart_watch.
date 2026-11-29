#include "wfs1_package_reader.h"

#include <array>
#include <cstring>

namespace watch::wfs::v1 {
namespace {

constexpr std::array<uint32_t, 256> make_crc32_table() {
    std::array<uint32_t, 256> table{};
    for (uint32_t i = 0; i < table.size(); ++i) {
        uint32_t value = i;
        for (uint8_t bit = 0; bit < 8; ++bit) {
            value = (value & 1U) != 0
                        ? ((value >> 1U) ^ 0xedb88320U)
                        : (value >> 1U);
        }
        table[i] = value;
    }
    return table;
}

// Compile-time table: 1 KiB of read-only data, no runtime allocation.
constexpr auto kCrc32Table = make_crc32_table();

uint16_t read_u16_le(const uint8_t* data) {
    return static_cast<uint16_t>(data[0]) |
           (static_cast<uint16_t>(data[1]) << 8);
}

uint32_t read_u32_le(const uint8_t* data) {
    return static_cast<uint32_t>(data[0]) |
           (static_cast<uint32_t>(data[1]) << 8) |
           (static_cast<uint32_t>(data[2]) << 16) |
           (static_cast<uint32_t>(data[3]) << 24);
}

bool has_magic(const uint8_t* data) {
    return data[0] == 0x57 && data[1] == 0x46 &&
           data[2] == 0x53 && data[3] == 0x31;
}

bool reserved_bytes_are_zero(const uint8_t* data) {
    if (read_u16_le(data + 18) != 0) {
        return false;
    }
    return data[60] == 0 && data[61] == 0 &&
           data[62] == 0 && data[63] == 0;
}

}  // namespace

uint32_t crc32_ieee(const uint8_t* data, size_t length) {
    if (data == nullptr && length != 0) {
        return 0;
    }

    uint32_t crc = 0xffffffffU;
    for (size_t i = 0; i < length; ++i) {
        const uint8_t table_index =
            static_cast<uint8_t>((crc ^ data[i]) & 0xffU);
        crc = kCrc32Table[table_index] ^ (crc >> 8U);
    }
    return crc ^ 0xffffffffU;
}

PackageError parse_package(
    const uint8_t* data,
    size_t length,
    Sha256Function sha256,
    void* sha256_context,
    PackageView* output) {
    if (output == nullptr) {
        return PackageError::kNullOutput;
    }
    *output = PackageView{};

    if (data == nullptr) {
        return PackageError::kNullInput;
    }
    if (length < kPackageHeaderSize) {
        return PackageError::kTruncatedHeader;
    }
    if (!has_magic(data)) {
        return PackageError::kBadMagic;
    }
    if (read_u16_le(data + 4) != kPackageFormatVersion) {
        return PackageError::kUnsupportedVersion;
    }
    if (read_u16_le(data + 6) != kPackageHeaderSize) {
        return PackageError::kBadHeaderSize;
    }
    if (!reserved_bytes_are_zero(data)) {
        return PackageError::kReservedFieldNonZero;
    }

    const uint32_t stored_header_crc = read_u32_le(data + 56);
    if (stored_header_crc != crc32_ieee(data, 56)) {
        return PackageError::kHeaderCrcMismatch;
    }

    const uint32_t manifest_length = read_u32_le(data + 8);
    const uint32_t layout_length = read_u32_le(data + 12);
    const uint16_t asset_count = read_u16_le(data + 16);
    const uint32_t payload_length = read_u32_le(data + 20);

    const uint64_t actual_payload_length =
        static_cast<uint64_t>(length - kPackageHeaderSize);
    if (static_cast<uint64_t>(payload_length) != actual_payload_length) {
        return PackageError::kPayloadLengthMismatch;
    }

    const uint64_t json_sections =
        static_cast<uint64_t>(manifest_length) +
        static_cast<uint64_t>(layout_length);
    if (manifest_length == 0 || layout_length == 0 ||
        json_sections > payload_length) {
        return PackageError::kInvalidSectionLengths;
    }

    if (sha256 == nullptr) {
        return PackageError::kSha256Unavailable;
    }

    uint8_t calculated_digest[32]{};
    const uint8_t* payload = data + kPackageHeaderSize;
    if (!sha256(payload, payload_length, calculated_digest, sha256_context)) {
        return PackageError::kSha256Failure;
    }
    if (std::memcmp(calculated_digest, data + 24, sizeof(calculated_digest)) != 0) {
        return PackageError::kPayloadSha256Mismatch;
    }

    const size_t manifest_size = manifest_length;
    const size_t layout_size = layout_length;
    const size_t assets_offset = manifest_size + layout_size;

    output->manifest_json = payload;
    output->manifest_length = manifest_size;
    output->layout_json = payload + manifest_size;
    output->layout_length = layout_size;
    output->asset_data = payload + assets_offset;
    output->asset_data_length = static_cast<size_t>(payload_length) - assets_offset;
    output->asset_count = asset_count;
    output->payload_sha256 = data + 24;
    return PackageError::kOk;
}

const char* package_error_name(PackageError error) {
    switch (error) {
        case PackageError::kOk: return "ok";
        case PackageError::kNullInput: return "null_input";
        case PackageError::kNullOutput: return "null_output";
        case PackageError::kTruncatedHeader: return "truncated_header";
        case PackageError::kBadMagic: return "bad_magic";
        case PackageError::kUnsupportedVersion: return "unsupported_version";
        case PackageError::kBadHeaderSize: return "bad_header_size";
        case PackageError::kReservedFieldNonZero: return "reserved_field_nonzero";
        case PackageError::kHeaderCrcMismatch: return "header_crc_mismatch";
        case PackageError::kPayloadLengthMismatch: return "payload_length_mismatch";
        case PackageError::kInvalidSectionLengths: return "invalid_section_lengths";
        case PackageError::kSha256Unavailable: return "sha256_unavailable";
        case PackageError::kSha256Failure: return "sha256_failure";
        case PackageError::kPayloadSha256Mismatch: return "payload_sha256_mismatch";
    }
    return "unknown";
}

}  // namespace watch::wfs::v1
