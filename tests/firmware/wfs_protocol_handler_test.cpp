#include "transport/wfs_protocol_handler.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>

using namespace watch::transport;

// The dispatcher is tested with storage unavailable. These narrow definitions
// satisfy its concrete adapter references without linking the ESP-IDF storage
// implementation or touching any filesystem/NVS state.
namespace watch::storage {
FacePackageStager::~FacePackageStager() = default;
FacePackageStagerError FacePackageStager::begin(
    const FaceSlotPaths&, uint64_t) { return FacePackageStagerError::kInvalidState; }
FacePackageStagerError FacePackageStager::write_chunk(
    uint64_t, const uint8_t*, size_t) { return FacePackageStagerError::kInvalidState; }
FacePackageStagerError FacePackageStager::verify_staged(
    FacePackageVerifyCallback, void*) { return FacePackageStagerError::kInvalidState; }
FacePackageStagerError FacePackageStager::publish_verified() {
    return FacePackageStagerError::kInvalidState;
}
void FacePackageStager::abort() {}
bool FacePackageStager::is_receiving() const { return false; }
bool FacePackageStager::is_verified() const { return false; }
}  // namespace watch::storage

namespace watch::transport {
WfsTransferStorageResult WfsFaceInstallStorage::begin(
    const WfsTransferBeginRequest&) { return WfsTransferStorageResult::kFailure; }
WfsTransferStorageResult WfsFaceInstallStorage::write_chunk(
    uint64_t, const uint8_t*, size_t) { return WfsTransferStorageResult::kFailure; }
WfsTransferStorageResult WfsFaceInstallStorage::verify(
    const char*, size_t, const uint8_t[kWfsTransferDigestBytes]) {
    return WfsTransferStorageResult::kFailure;
}
WfsTransferStorageResult WfsFaceInstallStorage::apply() {
    return WfsTransferStorageResult::kFailure;
}
void WfsFaceInstallStorage::abort() {}
bool WfsFaceInstallStorage::is_configured() const { return false; }
uint32_t WfsFaceInstallStorage::available_staging_bytes() const { return 0U; }
const storage::BootFaceSelection& WfsFaceInstallStorage::active_selection() const {
    static const storage::BootFaceSelection empty{};
    return empty;
}
}  // namespace watch::transport

extern "C" uint32_t esp_random(void) { return 0x12345678U; }

namespace {

size_t make_frame(
    uint8_t type, uint16_t sequence, uint32_t session,
    const char* payload, uint8_t* output, size_t capacity) {
    size_t length = 0U;
    const size_t payload_length = payload == nullptr ? 0U : std::strlen(payload);
    const auto* bytes = reinterpret_cast<const uint8_t*>(payload);
    assert(encode_wfs_frame(
        type, sequence, session, bytes, payload_length,
        kWfsControlPayloadMaximum, output, capacity, &length) ==
        WfsFrameError::kOk);
    return length;
}

WfsFrameView dispatch(
    WfsProtocolHandler& handler,
    WfsBleChannel channel,
    const uint8_t* request, size_t request_length,
    uint8_t* response, size_t response_capacity,
    size_t* response_length, WfsBleChannel* response_channel) {
    assert(handler.handle(
        channel, request, request_length, response, response_capacity,
        response_length, response_channel));
    WfsFrameView frame{};
    assert(decode_wfs_frame(
        response, *response_length,
        kWfsDataPayloadMaximum, &frame) == WfsFrameError::kOk);
    return frame;
}

}  // namespace

int main() {
    WfsProtocolHandler handler(nullptr, false);
    uint8_t request[256]{};
    uint8_t response[256]{};
    size_t request_length = 0U;
    size_t response_length = 0U;
    WfsBleChannel response_channel = WfsBleChannel::kControl;

    // A valid JSON prefix followed by non-whitespace bytes must be rejected.
    request_length = make_frame(
        static_cast<uint8_t>(WfsMessageType::kHello), 0U, 0U,
        "{\"minMajor\":1,\"maxMajor\":1,\"client\":\"WatchFaceStudio\"}junk",
        request, sizeof(request));
    WfsFrameView frame = dispatch(
        handler, WfsBleChannel::kControl, request, request_length,
        response, sizeof(response), &response_length, &response_channel);
    assert(frame.type == static_cast<uint8_t>(WfsMessageType::kError));
    assert(frame.session_id == 0U);

    // JSON whitespace after the complete object remains valid.
    request_length = make_frame(
        static_cast<uint8_t>(WfsMessageType::kHello), 0U, 0U,
        "{\"minMajor\":1,\"maxMajor\":1,\"client\":\"WatchFaceStudio\"} \r\n",
        request, sizeof(request));
    frame = dispatch(
        handler, WfsBleChannel::kControl, request, request_length,
        response, sizeof(response), &response_length, &response_channel);
    assert(frame.type == static_cast<uint8_t>(WfsMessageType::kHelloAck));
    assert(frame.sequence == 0U);
    assert(frame.session_id == 0x12345678U);
    const uint32_t session = frame.session_id;

    // Capability and status replies share one monotonically increasing TX
    // sequence across the control characteristic.
    request_length = make_frame(
        static_cast<uint8_t>(WfsMessageType::kGetCapabilities), 1U, session,
        nullptr, request, sizeof(request));
    frame = dispatch(
        handler, WfsBleChannel::kControl, request, request_length,
        response, sizeof(response), &response_length, &response_channel);
    assert(frame.type == static_cast<uint8_t>(WfsMessageType::kCapabilities));
    assert(frame.sequence == 1U);
    assert(frame.session_id == session);
    const std::string capability_json(
        reinterpret_cast<const char*>(frame.payload), frame.payload_length);
    assert(capability_json.find("\"upload\":false") != std::string::npos);

    request_length = make_frame(
        static_cast<uint8_t>(WfsMessageType::kGetStatus), 2U, session,
        nullptr, request, sizeof(request));
    frame = dispatch(
        handler, WfsBleChannel::kControl, request, request_length,
        response, sizeof(response), &response_length, &response_channel);
    assert(frame.type == static_cast<uint8_t>(WfsMessageType::kStatus));
    assert(frame.sequence == 2U);

    // A sequence gap is rejected without consuming the expected sequence.
    request_length = make_frame(
        static_cast<uint8_t>(WfsMessageType::kGetFaceStatus), 4U, session,
        nullptr, request, sizeof(request));
    frame = dispatch(
        handler, WfsBleChannel::kControl, request, request_length,
        response, sizeof(response), &response_length, &response_channel);
    assert(frame.type == static_cast<uint8_t>(WfsMessageType::kError));
    assert(frame.sequence == 3U);

    request_length = make_frame(
        static_cast<uint8_t>(WfsMessageType::kGetFaceStatus), 3U, session,
        nullptr, request, sizeof(request));
    frame = dispatch(
        handler, WfsBleChannel::kControl, request, request_length,
        response, sizeof(response), &response_length, &response_channel);
    assert(frame.type == static_cast<uint8_t>(WfsMessageType::kFaceStatus));
    assert(frame.sequence == 4U);

    // Wrong-session frames are rejected and do not advance the RX sequence.
    request_length = make_frame(
        static_cast<uint8_t>(WfsMessageType::kGetStatus), 4U, session + 1U,
        nullptr, request, sizeof(request));
    frame = dispatch(
        handler, WfsBleChannel::kControl, request, request_length,
        response, sizeof(response), &response_length, &response_channel);
    assert(frame.type == static_cast<uint8_t>(WfsMessageType::kError));

    request_length = make_frame(
        static_cast<uint8_t>(WfsMessageType::kGetStatus), 4U, session,
        nullptr, request, sizeof(request));
    frame = dispatch(
        handler, WfsBleChannel::kControl, request, request_length,
        response, sizeof(response), &response_length, &response_channel);
    assert(frame.type == static_cast<uint8_t>(WfsMessageType::kStatus));

    // Legacy writes are deliberately not treated as successful WFS commands.
    assert(!handler.handle(
        WfsBleChannel::kLegacy, request, request_length,
        response, sizeof(response), &response_length, &response_channel));
    return 0;
}
