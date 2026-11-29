#include "active_face_metadata.h"

#include <cstring>

namespace watch::storage {
namespace {

constexpr uint8_t kMagic[4] = {'W', 'F', 'M', '1'};
constexpr size_t kGenerationOffset = 8;
constexpr size_t kSlotOffset = 12;
constexpr size_t kReservedOffset = 13;
constexpr size_t kDesignIdLengthOffset = 14;
constexpr size_t kDesignIdOffset = 16;
constexpr size_t kDigestOffset = kDesignIdOffset + kMetadataDesignIdCapacity;
constexpr size_t kCrcOffset = kMetadataRecordEncodedSize - 4;

uint16_t read_u16(const uint8_t* data) {
    return static_cast<uint16_t>(data[0]) |
           static_cast<uint16_t>(static_cast<uint16_t>(data[1]) << 8U);
}

uint32_t read_u32(const uint8_t* data) {
    return static_cast<uint32_t>(data[0]) |
           (static_cast<uint32_t>(data[1]) << 8U) |
           (static_cast<uint32_t>(data[2]) << 16U) |
           (static_cast<uint32_t>(data[3]) << 24U);
}

void write_u16(uint8_t* data, uint16_t value) {
    data[0] = static_cast<uint8_t>(value);
    data[1] = static_cast<uint8_t>(value >> 8U);
}

void write_u32(uint8_t* data, uint32_t value) {
    data[0] = static_cast<uint8_t>(value);
    data[1] = static_cast<uint8_t>(value >> 8U);
    data[2] = static_cast<uint8_t>(value >> 16U);
    data[3] = static_cast<uint8_t>(value >> 24U);
}

uint32_t crc32_ieee(const uint8_t* data, size_t length) {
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

// Reject malformed, overlong, surrogate and out-of-range UTF-8 sequences.
// Design IDs are stored as decoded UTF-8 bytes, not as escaped JSON text.
bool valid_utf8_design_id(const char* text, size_t length) {
    if (text == nullptr || length == 0 ||
        length > kMetadataDesignIdCapacity) {
        return false;
    }

    const auto* bytes = reinterpret_cast<const uint8_t*>(text);
    size_t i = 0;
    while (i < length) {
        const uint8_t first = bytes[i];
        if (first == 0) return false;
        if (first <= 0x7fU) {
            ++i;
            continue;
        }

        size_t count = 0;
        uint32_t codepoint = 0;
        if (first >= 0xc2U && first <= 0xdfU) {
            count = 2;
            codepoint = first & 0x1fU;
        } else if (first >= 0xe0U && first <= 0xefU) {
            count = 3;
            codepoint = first & 0x0fU;
        } else if (first >= 0xf0U && first <= 0xf4U) {
            count = 4;
            codepoint = first & 0x07U;
        } else {
            return false;
        }
        if (count > length - i) return false;
        for (size_t j = 1; j < count; ++j) {
            const uint8_t continuation = bytes[i + j];
            if ((continuation & 0xc0U) != 0x80U) return false;
            codepoint = (codepoint << 6U) | (continuation & 0x3fU);
        }
        if ((count == 2 && codepoint < 0x80U) ||
            (count == 3 && codepoint < 0x800U) ||
            (count == 4 && codepoint < 0x10000U) ||
            (codepoint >= 0xd800U && codepoint <= 0xdfffU) ||
            codepoint > 0x10ffffU) {
            return false;
        }
        i += count;
    }
    return true;
}

bool records_equal(const ActiveFaceMetadata& a,
                   const ActiveFaceMetadata& b) {
    return a.generation == b.generation &&
           a.active_slot == b.active_slot &&
           a.design_id_length == b.design_id_length &&
           std::memcmp(a.design_id, b.design_id, a.design_id_length) == 0 &&
           std::memcmp(a.package_sha256, b.package_sha256,
                       kMetadataDigestSize) == 0;
}

}  // namespace

MetadataCodecError encode_active_face_metadata(
    const ActiveFaceMetadata* metadata,
    uint8_t* output,
    size_t output_capacity) {
    if (metadata == nullptr) return MetadataCodecError::kNullInput;
    if (output == nullptr) return MetadataCodecError::kNullOutput;
    if (output_capacity < kMetadataRecordEncodedSize) {
        return MetadataCodecError::kBufferTooSmall;
    }
    if (metadata->active_slot > 1U) return MetadataCodecError::kInvalidSlot;
    if (metadata->design_id_length == 0 ||
        metadata->design_id_length > kMetadataDesignIdCapacity ||
        metadata->design_id[metadata->design_id_length] != '\0' ||
        !valid_utf8_design_id(metadata->design_id,
                              metadata->design_id_length)) {
        return MetadataCodecError::kInvalidDesignId;
    }

    uint8_t record[kMetadataRecordEncodedSize] = {};
    std::memcpy(record, kMagic, sizeof(kMagic));
    write_u16(record + 4, kMetadataRecordFormatVersion);
    write_u16(record + 6,
              static_cast<uint16_t>(kMetadataRecordEncodedSize));
    write_u32(record + kGenerationOffset, metadata->generation);
    record[kSlotOffset] = metadata->active_slot;
    write_u16(record + kDesignIdLengthOffset, metadata->design_id_length);
    std::memcpy(record + kDesignIdOffset, metadata->design_id,
                metadata->design_id_length);
    std::memcpy(record + kDigestOffset, metadata->package_sha256,
                kMetadataDigestSize);
    write_u32(record + kCrcOffset, crc32_ieee(record, kCrcOffset));
    std::memcpy(output, record, sizeof(record));
    return MetadataCodecError::kOk;
}

MetadataCodecError decode_active_face_metadata(
    const uint8_t* encoded,
    size_t encoded_length,
    ActiveFaceMetadata* output) {
    if (output == nullptr) return MetadataCodecError::kNullOutput;
    *output = {};
    if (encoded == nullptr) return MetadataCodecError::kNullInput;
    if (encoded_length != kMetadataRecordEncodedSize) {
        return MetadataCodecError::kInvalidRecordSize;
    }
    if (std::memcmp(encoded, kMagic, sizeof(kMagic)) != 0) {
        return MetadataCodecError::kInvalidMagic;
    }
    if (read_u16(encoded + 4) != kMetadataRecordFormatVersion) {
        return MetadataCodecError::kUnsupportedVersion;
    }
    if (read_u16(encoded + 6) != kMetadataRecordEncodedSize) {
        return MetadataCodecError::kInvalidRecordSize;
    }
    if (encoded[kReservedOffset] != 0) {
        return MetadataCodecError::kInvalidReserved;
    }

    const uint16_t id_length = read_u16(encoded + kDesignIdLengthOffset);
    if (id_length == 0 || id_length > kMetadataDesignIdCapacity) {
        return MetadataCodecError::kInvalidLength;
    }
    for (size_t i = id_length; i < kMetadataDesignIdCapacity; ++i) {
        if (encoded[kDesignIdOffset + i] != 0) {
            return MetadataCodecError::kInvalidPadding;
        }
    }
    if (!valid_utf8_design_id(
            reinterpret_cast<const char*>(encoded + kDesignIdOffset),
            id_length)) {
        return MetadataCodecError::kInvalidLength;
    }
    if (read_u32(encoded + kCrcOffset) != crc32_ieee(encoded, kCrcOffset)) {
        return MetadataCodecError::kCrcMismatch;
    }
    if (encoded[kSlotOffset] > 1U) return MetadataCodecError::kInvalidSlot;

    output->generation = read_u32(encoded + kGenerationOffset);
    output->active_slot = encoded[kSlotOffset];
    output->design_id_length = id_length;
    std::memcpy(output->design_id, encoded + kDesignIdOffset, id_length);
    output->design_id[id_length] = '\0';
    std::memcpy(output->package_sha256, encoded + kDigestOffset,
                kMetadataDigestSize);
    return MetadataCodecError::kOk;
}

GenerationOrder compare_metadata_generations(uint32_t first,
                                             uint32_t second) {
    const uint32_t difference = first - second;
    if (difference == 0U) return GenerationOrder::kEqual;
    if (difference == 0x80000000U) return GenerationOrder::kAmbiguous;
    return difference < 0x80000000U
               ? GenerationOrder::kFirstNewer
               : GenerationOrder::kSecondNewer;
}

MetadataSelectionError select_newest_active_face_metadata(
    const ActiveFaceMetadata* first,
    const ActiveFaceMetadata* second,
    ActiveFaceMetadata* output) {
    if (first == nullptr || second == nullptr) {
        return MetadataSelectionError::kNullInput;
    }
    if (output == nullptr) return MetadataSelectionError::kNullOutput;
    *output = {};

    switch (compare_metadata_generations(first->generation,
                                         second->generation)) {
        case GenerationOrder::kFirstNewer:
            *output = *first;
            return MetadataSelectionError::kOk;
        case GenerationOrder::kSecondNewer:
            *output = *second;
            return MetadataSelectionError::kOk;
        case GenerationOrder::kEqual:
            if (!records_equal(*first, *second)) {
                return MetadataSelectionError::kEqualGenerationConflict;
            }
            *output = *first;
            return MetadataSelectionError::kOk;
        case GenerationOrder::kAmbiguous:
            return MetadataSelectionError::kGenerationAmbiguous;
    }
    return MetadataSelectionError::kGenerationAmbiguous;
}

const char* metadata_codec_error_name(MetadataCodecError error) {
    switch (error) {
        case MetadataCodecError::kOk: return "ok";
        case MetadataCodecError::kNullInput: return "null_input";
        case MetadataCodecError::kNullOutput: return "null_output";
        case MetadataCodecError::kBufferTooSmall: return "buffer_too_small";
        case MetadataCodecError::kInvalidSlot: return "invalid_slot";
        case MetadataCodecError::kInvalidDesignId: return "invalid_design_id";
        case MetadataCodecError::kInvalidMagic: return "invalid_magic";
        case MetadataCodecError::kUnsupportedVersion: return "unsupported_version";
        case MetadataCodecError::kInvalidRecordSize: return "invalid_record_size";
        case MetadataCodecError::kInvalidReserved: return "invalid_reserved";
        case MetadataCodecError::kInvalidLength: return "invalid_length";
        case MetadataCodecError::kInvalidPadding: return "invalid_padding";
        case MetadataCodecError::kCrcMismatch: return "crc_mismatch";
    }
    return "unknown";
}

}  // namespace watch::storage
