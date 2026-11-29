#include "active_face_metadata.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>

using namespace watch::storage;

namespace {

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

uint32_t reference_crc32(const uint8_t* data, size_t length) {
    uint32_t crc = 0xffffffffU;
    for (size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8; ++bit) {
            crc = (crc & 1U) ? ((crc >> 1U) ^ 0xedb88320U) : (crc >> 1U);
        }
    }
    return crc ^ 0xffffffffU;
}

void refresh_crc(uint8_t* bytes) {
    write_u32(bytes + 304, reference_crc32(bytes, 304));
}

ActiveFaceMetadata make_record(uint32_t generation, uint8_t slot,
                               const char* id) {
    ActiveFaceMetadata record{};
    record.generation = generation;
    record.active_slot = slot;
    record.design_id_length = static_cast<uint16_t>(std::strlen(id));
    std::memcpy(record.design_id, id, record.design_id_length + 1U);
    for (size_t i = 0; i < kMetadataDigestSize; ++i) {
        record.package_sha256[i] = static_cast<uint8_t>(i * 7U + generation);
    }
    return record;
}

void test_round_trip_and_canonical_bytes() {
    auto input = make_record(0x78563412U, 1, "face.custom-01");
    uint8_t bytes[kMetadataRecordEncodedSize]{};
    assert(encode_active_face_metadata(&input, bytes, sizeof(bytes)) ==
           MetadataCodecError::kOk);
    assert(std::memcmp(bytes, "WFM1", 4) == 0);
    assert(bytes[4] == 1 && bytes[5] == 0);
    assert(bytes[6] == 0x34 && bytes[7] == 0x01);
    assert(bytes[8] == 0x12 && bytes[9] == 0x34 &&
           bytes[10] == 0x56 && bytes[11] == 0x78);
    assert(bytes[12] == 1 && bytes[13] == 0);
    assert(bytes[14] == input.design_id_length && bytes[15] == 0);

    ActiveFaceMetadata decoded{};
    assert(decode_active_face_metadata(bytes, sizeof(bytes), &decoded) ==
           MetadataCodecError::kOk);
    assert(decoded.generation == input.generation);
    assert(decoded.active_slot == input.active_slot);
    assert(decoded.design_id_length == input.design_id_length);
    assert(std::strcmp(decoded.design_id, input.design_id) == 0);
    assert(std::memcmp(decoded.package_sha256, input.package_sha256,
                       kMetadataDigestSize) == 0);

    uint8_t larger[kMetadataRecordEncodedSize + 8]{};
    assert(encode_active_face_metadata(&input, larger, sizeof(larger)) ==
           MetadataCodecError::kOk);
    assert(std::memcmp(bytes, larger, sizeof(bytes)) == 0);
}

void test_utf8_design_id_round_trip() {
    const char id[] = "watch-â";
    auto input = make_record(7, 0, id);
    uint8_t bytes[kMetadataRecordEncodedSize]{};
    ActiveFaceMetadata decoded{};
    assert(encode_active_face_metadata(&input, bytes, sizeof(bytes)) ==
           MetadataCodecError::kOk);
    assert(decode_active_face_metadata(bytes, sizeof(bytes), &decoded) ==
           MetadataCodecError::kOk);
    assert(decoded.design_id_length == sizeof(id) - 1U);
    assert(std::memcmp(decoded.design_id, id, sizeof(id)) == 0);
}

void test_encode_rejects_invalid_inputs_without_touching_output() {
    auto input = make_record(1, 0, "valid");
    uint8_t bytes[kMetadataRecordEncodedSize];
    std::memset(bytes, 0xa5, sizeof(bytes));

    assert(encode_active_face_metadata(nullptr, bytes, sizeof(bytes)) ==
           MetadataCodecError::kNullInput);
    assert(encode_active_face_metadata(&input, nullptr, sizeof(bytes)) ==
           MetadataCodecError::kNullOutput);
    assert(encode_active_face_metadata(&input, bytes, sizeof(bytes) - 1U) ==
           MetadataCodecError::kBufferTooSmall);
    assert(bytes[0] == 0xa5);

    input.active_slot = 2;
    assert(encode_active_face_metadata(&input, bytes, sizeof(bytes)) ==
           MetadataCodecError::kInvalidSlot);
    input.active_slot = 0;
    input.design_id_length = 0;
    assert(encode_active_face_metadata(&input, bytes, sizeof(bytes)) ==
           MetadataCodecError::kInvalidDesignId);
    input = make_record(1, 0, "bad");
    input.design_id[1] = static_cast<char>(0xc0);  // Invalid UTF-8 lead byte.
    input.design_id[2] = static_cast<char>(0xaf);
    assert(encode_active_face_metadata(&input, bytes, sizeof(bytes)) ==
           MetadataCodecError::kInvalidDesignId);
}

void test_decode_rejects_malformed_records_and_clears_output() {
    auto input = make_record(3, 1, "round-trip");
    uint8_t valid[kMetadataRecordEncodedSize]{};
    assert(encode_active_face_metadata(&input, valid, sizeof(valid)) ==
           MetadataCodecError::kOk);

    ActiveFaceMetadata output = make_record(99, 1, "stale");
    assert(decode_active_face_metadata(nullptr, sizeof(valid), &output) ==
           MetadataCodecError::kNullInput);
    assert(output.design_id_length == 0 && output.design_id[0] == '\0');

    output = make_record(99, 1, "stale");
    assert(decode_active_face_metadata(valid, sizeof(valid) - 1U, &output) ==
           MetadataCodecError::kInvalidRecordSize);
    assert(output.generation == 0 && output.design_id[0] == '\0');

    auto mutated = input;
    uint8_t bytes[kMetadataRecordEncodedSize]{};
    assert(encode_active_face_metadata(&mutated, bytes, sizeof(bytes)) ==
           MetadataCodecError::kOk);

    bytes[0] ^= 1;
    assert(decode_active_face_metadata(bytes, sizeof(bytes), &output) ==
           MetadataCodecError::kInvalidMagic);

    assert(encode_active_face_metadata(&input, bytes, sizeof(bytes)) ==
           MetadataCodecError::kOk);
    write_u16(bytes + 4, 2);
    refresh_crc(bytes);
    assert(decode_active_face_metadata(bytes, sizeof(bytes), &output) ==
           MetadataCodecError::kUnsupportedVersion);

    assert(encode_active_face_metadata(&input, bytes, sizeof(bytes)) ==
           MetadataCodecError::kOk);
    bytes[13] = 1;
    refresh_crc(bytes);
    assert(decode_active_face_metadata(bytes, sizeof(bytes), &output) ==
           MetadataCodecError::kInvalidReserved);

    assert(encode_active_face_metadata(&input, bytes, sizeof(bytes)) ==
           MetadataCodecError::kOk);
    write_u16(bytes + 14, 257);
    refresh_crc(bytes);
    assert(decode_active_face_metadata(bytes, sizeof(bytes), &output) ==
           MetadataCodecError::kInvalidLength);

    assert(encode_active_face_metadata(&input, bytes, sizeof(bytes)) ==
           MetadataCodecError::kOk);
    bytes[16 + input.design_id_length] = 0x7f;
    refresh_crc(bytes);
    assert(decode_active_face_metadata(bytes, sizeof(bytes), &output) ==
           MetadataCodecError::kInvalidPadding);

    assert(encode_active_face_metadata(&input, bytes, sizeof(bytes)) ==
           MetadataCodecError::kOk);
    bytes[200] ^= 0x40;
    assert(decode_active_face_metadata(bytes, sizeof(bytes), &output) ==
           MetadataCodecError::kCrcMismatch);
    assert(output.generation == 0 && output.design_id[0] == '\0');

    assert(encode_active_face_metadata(&input, bytes, sizeof(bytes)) ==
           MetadataCodecError::kOk);
    bytes[12] = 2;
    refresh_crc(bytes);
    assert(decode_active_face_metadata(bytes, sizeof(bytes), &output) ==
           MetadataCodecError::kInvalidSlot);
}

void test_generation_serial_arithmetic() {
    assert(compare_metadata_generations(10, 9) == GenerationOrder::kFirstNewer);
    assert(compare_metadata_generations(9, 10) == GenerationOrder::kSecondNewer);
    assert(compare_metadata_generations(10, 10) == GenerationOrder::kEqual);
    assert(compare_metadata_generations(0, 0xffffffffU) ==
           GenerationOrder::kFirstNewer);
    assert(compare_metadata_generations(0xffffffffU, 0) ==
           GenerationOrder::kSecondNewer);
    assert(compare_metadata_generations(0x80000000U, 0) ==
           GenerationOrder::kAmbiguous);
}

void test_select_newest_and_reject_conflicts() {
    auto older = make_record(0xffffffffU, 0, "old-face");
    auto newer = make_record(0, 1, "new-face");
    ActiveFaceMetadata selected{};
    assert(select_newest_active_face_metadata(&older, &newer, &selected) ==
           MetadataSelectionError::kOk);
    assert(selected.generation == 0 && selected.active_slot == 1);

    assert(select_newest_active_face_metadata(&newer, &older, &selected) ==
           MetadataSelectionError::kOk);
    assert(selected.generation == 0 && selected.active_slot == 1);

    auto identical = newer;
    assert(select_newest_active_face_metadata(&newer, &identical, &selected) ==
           MetadataSelectionError::kOk);

    identical.active_slot = 0;
    assert(select_newest_active_face_metadata(&newer, &identical, &selected) ==
           MetadataSelectionError::kEqualGenerationConflict);
    assert(selected.design_id[0] == '\0');

    auto half_range = make_record(0x80000000U, 0, "other");
    assert(select_newest_active_face_metadata(&newer, &half_range, &selected) ==
           MetadataSelectionError::kGenerationAmbiguous);
    assert(selected.design_id[0] == '\0');

    assert(select_newest_active_face_metadata(nullptr, &newer, &selected) ==
           MetadataSelectionError::kNullInput);
    assert(select_newest_active_face_metadata(&newer, &older, nullptr) ==
           MetadataSelectionError::kNullOutput);
}

}  // namespace

int main() {
    test_round_trip_and_canonical_bytes();
    test_utf8_design_id_round_trip();
    test_encode_rejects_invalid_inputs_without_touching_output();
    test_decode_rejects_malformed_records_and_clears_output();
    test_generation_serial_arithmetic();
    test_select_newest_and_reject_conflicts();
    std::cout << "active face metadata codec tests passed\n";
    return 0;
}
