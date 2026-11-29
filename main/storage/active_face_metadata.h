#pragma once

#include <cstddef>
#include <cstdint>

namespace watch::storage {

// Stable, endian-independent NVS record format. The encoded form is exactly
// kMetadataRecordEncodedSize bytes; never persist the in-memory struct.
constexpr size_t kMetadataDesignIdCapacity = 256;
constexpr size_t kMetadataDigestSize = 32;
constexpr size_t kMetadataRecordEncodedSize = 308;
constexpr uint16_t kMetadataRecordFormatVersion = 1;

enum class MetadataCodecError : uint8_t {
    kOk = 0,
    kNullInput,
    kNullOutput,
    kBufferTooSmall,
    kInvalidSlot,
    kInvalidDesignId,
    kInvalidMagic,
    kUnsupportedVersion,
    kInvalidRecordSize,
    kInvalidReserved,
    kInvalidLength,
    kInvalidPadding,
    kCrcMismatch,
};

struct ActiveFaceMetadata {
    uint32_t generation = 0;
    uint8_t active_slot = 0;  // 0 = A, 1 = B.
    uint16_t design_id_length = 0;
    char design_id[kMetadataDesignIdCapacity + 1] = {};
    uint8_t package_sha256[kMetadataDigestSize] = {};
};

enum class GenerationOrder : uint8_t {
    kFirstNewer,
    kSecondNewer,
    kEqual,
    kAmbiguous,
};

enum class MetadataSelectionError : uint8_t {
    kOk = 0,
    kNullInput,
    kNullOutput,
    kGenerationAmbiguous,
    kEqualGenerationConflict,
};

// Encodes a canonical 308-byte record with explicit little-endian integers,
// zero-filled unused bytes and CRC-32/IEEE over bytes [0, 304).
MetadataCodecError encode_active_face_metadata(
    const ActiveFaceMetadata* metadata,
    uint8_t* output,
    size_t output_capacity);

// Decodes and validates the complete fixed-size record. The output is cleared
// before validation and remains empty on failure.
MetadataCodecError decode_active_face_metadata(
    const uint8_t* encoded,
    size_t encoded_length,
    ActiveFaceMetadata* output);

// Compares generations using serial-number arithmetic. Exactly half-range
// separation is intentionally ambiguous and must not be guessed.
GenerationOrder compare_metadata_generations(uint32_t first, uint32_t second);

// Selects between two already-decoded, independently validated records.
// Equal generations are accepted only when both records are identical.
MetadataSelectionError select_newest_active_face_metadata(
    const ActiveFaceMetadata* first,
    const ActiveFaceMetadata* second,
    ActiveFaceMetadata* output);

const char* metadata_codec_error_name(MetadataCodecError error);

}  // namespace watch::storage
