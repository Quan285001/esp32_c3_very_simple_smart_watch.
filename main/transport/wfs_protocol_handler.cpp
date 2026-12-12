#include "wfs_protocol_handler.h"

#include <climits>
#include <cstdio>
#include <cstring>

#include "cJSON.h"
#include "esp_random.h"

namespace watch::transport {
namespace {

constexpr uint16_t kNegotiatedChunkSize = 216U;
constexpr size_t kJsonResponseCapacity = 220U;
constexpr char kDeviceName[] = "ESP32_Watch_C3";
constexpr char kProfileId[] = "esp32-c3-gc9a01-240";

bool json_uint32(const cJSON* object, const char* key, uint32_t* output) {
    if (object == nullptr || key == nullptr || output == nullptr) return false;
    const cJSON* item = cJSON_GetObjectItemCaseSensitive(object, key);
    if (!cJSON_IsNumber(item) || item->valuedouble < 0.0 ||
        item->valuedouble > 4294967295.0) {
        return false;
    }
    const double value = item->valuedouble;
    if (value < 0.0 || value > 4294967295.0 ||
        value != static_cast<double>(static_cast<uint32_t>(value))) {
        return false;
    }
    *output = static_cast<uint32_t>(value);
    return true;
}

bool json_string(
    const cJSON* object, const char* key,
    const char** value, size_t* length) {
    if (object == nullptr || key == nullptr ||
        value == nullptr || length == nullptr) return false;
    const cJSON* item = cJSON_GetObjectItemCaseSensitive(object, key);
    if (!cJSON_IsString(item) || item->valuestring == nullptr) return false;
    *value = item->valuestring;
    *length = std::strlen(item->valuestring);
    return true;
}

bool parse_digest(const char* hex, size_t length, uint8_t output[32]) {
    if (hex == nullptr || length != 64U || output == nullptr) return false;
    for (size_t i = 0U; i < 32U; ++i) {
        const auto nibble = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        };
        const int high = nibble(hex[i * 2U]);
        const int low = nibble(hex[i * 2U + 1U]);
        if (high < 0 || low < 0) return false;
        output[i] = static_cast<uint8_t>((high << 4) | low);
    }
    return true;
}

bool bounded_json_depth(const uint8_t* payload, size_t length) {
    constexpr size_t kMaximumJsonDepth = 8U;
    size_t depth = 0U;
    bool in_string = false;
    bool escaped = false;
    for (size_t i = 0U; i < length; ++i) {
        const char ch = static_cast<char>(payload[i]);
        if (in_string) {
            if (escaped) {
                escaped = false;
            } else if (ch == '\\') {
                escaped = true;
            } else if (ch == '"') {
                in_string = false;
            }
            continue;
        }
        if (ch == '"') {
            in_string = true;
        } else if (ch == '{' || ch == '[') {
            if (++depth > kMaximumJsonDepth) return false;
        } else if (ch == '}' || ch == ']') {
            if (depth == 0U) return false;
            --depth;
        }
    }
    return !in_string && !escaped && depth == 0U;
}

bool parse_json_object(
    const uint8_t* payload, size_t length, cJSON** output) {
    if (output == nullptr) return false;
    *output = nullptr;
    if (payload == nullptr || length == 0U ||
        length > kWfsControlPayloadMaximum ||
        !bounded_json_depth(payload, length)) return false;
    const char* parse_end = nullptr;
    cJSON* parsed = cJSON_ParseWithLengthOpts(
        reinterpret_cast<const char*>(payload), length, &parse_end, 0);
    if (parsed == nullptr || !cJSON_IsObject(parsed) || parse_end == nullptr) {
        cJSON_Delete(parsed);
        return false;
    }

    // cJSON's length-bounded parser can successfully parse a valid prefix.
    // WFS control payloads must contain exactly one JSON object, followed only
    // by JSON whitespace; reject concatenated objects and trailing garbage.
    const char* const payload_end =
        reinterpret_cast<const char*>(payload) + length;
    while (parse_end < payload_end &&
           (*parse_end == ' ' || *parse_end == '\\t' ||
            *parse_end == '\\r' || *parse_end == '\\n')) {
        ++parse_end;
    }
    if (parse_end != payload_end) {
        cJSON_Delete(parsed);
        return false;
    }

    *output = parsed;
    return true;
}

bool print_json(
    cJSON* object, char* output, size_t capacity, size_t* length) {
    if (object == nullptr || output == nullptr || length == nullptr ||
        capacity == 0U || capacity > static_cast<size_t>(INT_MAX)) return false;
    if (!cJSON_PrintPreallocated(
            object, output, static_cast<int>(capacity), 0)) return false;
    *length = std::strlen(output);
    return *length <= kWfsControlPayloadMaximum;
}

bool add_string(cJSON* object, const char* key, const char* value) {
    return cJSON_AddStringToObject(object, key, value) != nullptr;
}

bool add_number(cJSON* object, const char* key, double value) {
    return cJSON_AddNumberToObject(object, key, value) != nullptr;
}

bool add_bool(cJSON* object, const char* key, bool value) {
    return cJSON_AddBoolToObject(object, key, value) != nullptr;
}

}  // namespace

void WfsProtocolHandler::abort_incomplete_transfer() {
    if (transfer_.state() == WfsTransferState::kReceiving ||
        transfer_.state() == WfsTransferState::kVerified) {
        transfer_.abort();
    }
    sequence_guard_.reset();
    session_id_ = 0U;
    transmit_sequence_ = 0U;
}

WfsProtocolHandler::WfsProtocolHandler(
    WfsFaceInstallStorage* storage,
    bool display_ready,
    bool wifi_connected,
    WfsFaceAppliedCallback face_applied,
    void* face_applied_context)
    : storage_(storage),
      display_ready_(display_ready),
      wifi_connected_(wifi_connected),
      face_applied_(face_applied),
      face_applied_context_(face_applied_context) {}

bool WfsProtocolHandler::request_handler(
    WfsBleChannel request_channel,
    const uint8_t* request,
    size_t request_length,
    uint8_t* response,
    size_t response_capacity,
    size_t* response_length,
    WfsBleChannel* response_channel,
    void* context) {
    auto* self = static_cast<WfsProtocolHandler*>(context);
    return self != nullptr && self->handle(
        request_channel, request, request_length, response,
        response_capacity, response_length, response_channel);
}

bool WfsProtocolHandler::send_json(
    uint8_t message_type,
    uint32_t session_id,
    const char* json,
    size_t json_length,
    uint8_t* response,
    size_t response_capacity,
    size_t* response_length,
    WfsBleChannel* response_channel) {
    if (response_channel == nullptr) return false;
    *response_channel = WfsBleChannel::kControl;
    const WfsFrameError result = encode_wfs_frame(
        message_type, transmit_sequence_++, session_id,
        reinterpret_cast<const uint8_t*>(json), json_length,
        kWfsControlPayloadMaximum, response, response_capacity,
        response_length);
    return result == WfsFrameError::kOk;
}

bool WfsProtocolHandler::send_error(
    const char* message,
    uint8_t* response,
    size_t response_capacity,
    size_t* response_length,
    WfsBleChannel* response_channel) {
    if (message == nullptr) message = "protocol_error";
    return send_json(
        static_cast<uint8_t>(WfsMessageType::kError), session_id_,
        message, std::strlen(message), response, response_capacity,
        response_length, response_channel);
}

bool WfsProtocolHandler::handle(
    WfsBleChannel request_channel,
    const uint8_t* request,
    size_t request_length,
    uint8_t* response,
    size_t response_capacity,
    size_t* response_length,
    WfsBleChannel* response_channel) {
    if (response_length != nullptr) *response_length = 0U;
    if (response_channel != nullptr) *response_channel = request_channel;
    if (request == nullptr || response == nullptr ||
        response_length == nullptr || response_channel == nullptr) return false;

    // Legacy commands are intentionally not interpreted by the WFS protocol
    // dispatcher. Their existing UI remains connected, but unsupported legacy
    // features are not fabricated as successful operations.
    if (request_channel == WfsBleChannel::kLegacy) return false;

    WfsFrameView frame{};
    const size_t payload_limit = request_channel == WfsBleChannel::kData
        ? kWfsDataPayloadMaximum : kWfsControlPayloadMaximum;
    if (decode_wfs_frame(request, request_length, payload_limit, &frame) !=
        WfsFrameError::kOk) {
        return session_id_ != 0U && send_error(
            "invalid_frame", response, response_capacity,
            response_length, response_channel);
    }

    if (frame.type == static_cast<uint8_t>(WfsMessageType::kHello)) {
        if (request_channel != WfsBleChannel::kControl ||
            frame.sequence != 0U || frame.session_id != 0U) {
            return send_error("invalid_hello", response, response_capacity,
                              response_length, response_channel);
        }
        cJSON* hello = nullptr;
        if (!parse_json_object(frame.payload, frame.payload_length, &hello)) {
            return send_error("invalid_hello_json", response, response_capacity,
                              response_length, response_channel);
        }
        uint32_t minimum_major = 0U;
        uint32_t maximum_major = 0U;
        const cJSON* client = cJSON_GetObjectItemCaseSensitive(hello, "client");
        const bool valid = json_uint32(hello, "minMajor", &minimum_major) &&
            json_uint32(hello, "maxMajor", &maximum_major) &&
            minimum_major <= 1U && maximum_major >= 1U &&
            cJSON_IsString(client) && client->valuestring != nullptr &&
            std::strcmp(client->valuestring, "WatchFaceStudio") == 0;
        cJSON_Delete(hello);
        if (!valid) {
            return send_error("unsupported_protocol", response, response_capacity,
                              response_length, response_channel);
        }

        // A fresh HELLO marks a new BLE connection. Abandon only an
        // unfinished staging transaction; a completed APPLY remains visible
        // so the client can recover from a lost acknowledgement after reconnect.
        if (transfer_.state() == WfsTransferState::kReceiving ||
            transfer_.state() == WfsTransferState::kVerified) {
            transfer_.abort();
        }
        sequence_guard_.reset();
        session_id_ = 0U;
        transmit_sequence_ = 0U;
        do {
            session_id_ = esp_random();
        } while (session_id_ == 0U);
        sequence_guard_.begin(session_id_, 1U);

        cJSON* reply = cJSON_CreateObject();
        if (reply == nullptr || !add_number(reply, "major", 1U) ||
            !add_string(reply, "device", kDeviceName)) {
            cJSON_Delete(reply);
            session_id_ = 0U;
            sequence_guard_.reset();
            return false;
        }
        char json[kJsonResponseCapacity]{};
        size_t json_length = 0U;
        const bool printed = print_json(
            reply, json, sizeof(json), &json_length);
        cJSON_Delete(reply);
        if (!printed) return false;
        return send_json(
            static_cast<uint8_t>(WfsMessageType::kHelloAck),
            session_id_, json, json_length, response, response_capacity,
            response_length, response_channel);
    }

    if (session_id_ == 0U || !sequence_guard_.is_active()) return false;
    if (request_channel == WfsBleChannel::kControl &&
        frame.type == static_cast<uint8_t>(WfsMessageType::kData)) {
        return send_error("data_on_control_channel", response, response_capacity,
                          response_length, response_channel);
    }
    if (request_channel == WfsBleChannel::kData &&
        frame.type != static_cast<uint8_t>(WfsMessageType::kData)) {
        return send_error("control_message_on_data_channel", response,
                          response_capacity, response_length, response_channel);
    }

    const WfsRequestSequenceError sequence_result =
        sequence_guard_.accept(frame, request, request_length);
    const bool duplicate_data =
        sequence_result == WfsRequestSequenceError::kDuplicateData;
    if (sequence_result != WfsRequestSequenceError::kOk && !duplicate_data) {
        return send_error("invalid_sequence_or_session", response,
                          response_capacity, response_length, response_channel);
    }

    if (frame.type == static_cast<uint8_t>(WfsMessageType::kData)) {
        WfsDataAck ack{};
        const WfsTransferSessionError result = transfer_.accept_data(
            frame.payload, frame.payload_length, &ack);
        if (result == WfsTransferSessionError::kMalformedData ||
            result == WfsTransferSessionError::kWrongState) {
            return send_error(
                wfs_transfer_session_error_name(result), response,
                response_capacity, response_length, response_channel);
        }
        if (result != WfsTransferSessionError::kOk) {
            ack.status = 1U;
        }
        uint8_t ack_payload[kWfsDataAckPayloadBytes]{};
        if (!encode_wfs_data_ack(ack, ack_payload, sizeof(ack_payload))) return false;
        *response_channel = WfsBleChannel::kData;
        return encode_wfs_frame(
            static_cast<uint8_t>(WfsMessageType::kDataAck),
            transmit_sequence_++, session_id_, ack_payload, sizeof(ack_payload),
            kWfsDataPayloadMaximum, response, response_capacity,
            response_length) == WfsFrameError::kOk;
    }

    if (request_channel != WfsBleChannel::kControl) return false;
    if (frame.type == static_cast<uint8_t>(WfsMessageType::kGetCapabilities)) {
        const uint32_t available = storage_ == nullptr
            ? 0U : storage_->available_staging_bytes();
        const bool upload = display_ready_ && storage_ != nullptr &&
            storage_->is_configured() && available >= 65U;
        cJSON* reply = cJSON_CreateObject();
        if (reply == nullptr ||
            !add_number(reply, "v", 1U) ||
            !add_bool(reply, "upload", upload) ||
            !add_string(reply, "pid", kProfileId) ||
            !add_number(reply, "cw", 240U) ||
            !add_number(reply, "ch", 240U) ||
            !add_string(reply, "cs", "circle") ||
            !add_number(reply, "bw", 0U) ||
            !add_number(reply, "bh", 0U) ||
            !add_number(reply, "obj", 128U) ||
            !add_number(reply, "assets", 0U) ||
            !add_number(reply, "json", 8192U) ||
            !add_bool(reply, "img", false) ||
            !add_number(reply, "stage", upload ? available : 0U) ||
            !add_string(reply, "el", "t,s") ||
            !add_number(reply, "wc", 0U)) {
            cJSON_Delete(reply);
            return false;
        }
        char json[kJsonResponseCapacity]{};
        size_t json_length = 0U;
        const bool printed = print_json(
            reply, json, sizeof(json), &json_length);
        cJSON_Delete(reply);
        return printed && send_json(
            static_cast<uint8_t>(WfsMessageType::kCapabilities),
            session_id_, json, json_length, response, response_capacity,
            response_length, response_channel);
    }

    if (frame.type == static_cast<uint8_t>(WfsMessageType::kGetStatus)) {
        cJSON* reply = cJSON_CreateObject();
        if (reply == nullptr || !add_bool(reply, "wifiConnected", wifi_connected_)) {
            cJSON_Delete(reply);
            return false;
        }
        char json[kJsonResponseCapacity]{};
        size_t json_length = 0U;
        const bool printed = print_json(
            reply, json, sizeof(json), &json_length);
        cJSON_Delete(reply);
        return printed && send_json(
            static_cast<uint8_t>(WfsMessageType::kStatus),
            session_id_, json, json_length, response, response_capacity,
            response_length, response_channel);
    }

    if (frame.type == static_cast<uint8_t>(WfsMessageType::kGetFaceStatus)) {
        const auto state = transfer_.state();
        const char* transfer_state = "IDLE";
        if (state == WfsTransferState::kReceiving) transfer_state = "RECEIVING";
        else if (state == WfsTransferState::kVerified) transfer_state = "VERIFIED";
        else if (state == WfsTransferState::kComplete) transfer_state = "COMPLETE";
        else if (state == WfsTransferState::kFailed) transfer_state = "FAILED";
        storage::BootFaceSelection selection{};
        if (storage_ != nullptr) selection = storage_->active_selection();
        const char* face_id = selection.design_id_length > 0U
            ? selection.design_id : "";
        cJSON* reply = cJSON_CreateObject();
        if (reply == nullptr || !add_string(reply, "faceId", face_id) ||
            !add_string(reply, "transfer", transfer_state)) {
            cJSON_Delete(reply);
            return false;
        }
        char json[kJsonResponseCapacity]{};
        size_t json_length = 0U;
        const bool printed = print_json(
            reply, json, sizeof(json), &json_length);
        cJSON_Delete(reply);
        return printed && send_json(
            static_cast<uint8_t>(WfsMessageType::kFaceStatus),
            session_id_, json, json_length, response, response_capacity,
            response_length, response_channel);
    }

    if (frame.type == static_cast<uint8_t>(WfsMessageType::kBegin)) {
        cJSON* request_object = nullptr;
        if (!parse_json_object(frame.payload, frame.payload_length, &request_object)) {
            return send_error("invalid_begin_json", response, response_capacity,
                              response_length, response_channel);
        }
        uint32_t transfer_id = 0U;
        uint32_t package_length = 0U;
        const char* design_id_value = nullptr;
        size_t design_id_length = 0U;
        char design_id[kWfsTransferDesignIdCapacity + 1U]{};
        const char* digest_hex = nullptr;
        size_t digest_length = 0U;
        uint8_t digest[kWfsTransferDigestBytes]{};
        bool valid = json_uint32(request_object, "transferId", &transfer_id) &&
            json_uint32(request_object, "packageLength", &package_length) &&
            json_string(request_object, "designId", &design_id_value, &design_id_length) &&
            json_string(request_object, "payloadSha256", &digest_hex, &digest_length) &&
            design_id_length > 0U &&
            design_id_length <= kWfsTransferDesignIdCapacity &&
            parse_digest(digest_hex, digest_length, digest);
        if (valid) {
            std::memcpy(design_id, design_id_value, design_id_length);
            design_id[design_id_length] = '\0';
        }
        cJSON_Delete(request_object);
        if (!valid) {
            return send_error("invalid_begin_fields", response, response_capacity,
                              response_length, response_channel);
        }
        if (!display_ready_ || storage_ == nullptr || !storage_->is_configured()) {
            return send_error("storage_or_display_unavailable", response,
                              response_capacity, response_length, response_channel);
        }
        WfsTransferBeginRequest begin{};
        begin.transfer_id = transfer_id;
        begin.package_length = package_length;
        begin.chunk_size = kNegotiatedChunkSize;
        begin.design_id = design_id;
        begin.design_id_length = design_id_length;
        std::memcpy(begin.payload_sha256, digest, sizeof(digest));
        const WfsTransferSessionError result = transfer_.begin(
            storage_, begin, storage_->available_staging_bytes());
        if (result != WfsTransferSessionError::kOk) {
            return send_error(
                wfs_transfer_session_error_name(result), response,
                response_capacity, response_length, response_channel);
        }

        cJSON* reply = cJSON_CreateObject();
        if (reply == nullptr ||
            !add_number(reply, "transferId", transfer_id) ||
            !add_number(reply, "chunkSize", kNegotiatedChunkSize)) {
            cJSON_Delete(reply);
            transfer_.abort();
            return false;
        }
        char json[kJsonResponseCapacity]{};
        size_t json_length = 0U;
        const bool printed = print_json(
            reply, json, sizeof(json), &json_length);
        cJSON_Delete(reply);
        return printed && send_json(
            static_cast<uint8_t>(WfsMessageType::kBeginAck),
            session_id_, json, json_length, response, response_capacity,
            response_length, response_channel);
    }

    if (frame.type == static_cast<uint8_t>(WfsMessageType::kVerify) ||
        frame.type == static_cast<uint8_t>(WfsMessageType::kApply) ||
        frame.type == static_cast<uint8_t>(WfsMessageType::kAbort)) {
        cJSON* request_object = nullptr;
        if (!parse_json_object(frame.payload, frame.payload_length, &request_object)) {
            return send_error("invalid_transfer_json", response, response_capacity,
                              response_length, response_channel);
        }
        uint32_t transfer_id = 0U;
        const bool valid = json_uint32(request_object, "transferId", &transfer_id);
        cJSON_Delete(request_object);
        if (!valid || transfer_id == 0U ||
            transfer_id != transfer_.transfer_id()) {
            return send_error("wrong_transfer_id", response, response_capacity,
                              response_length, response_channel);
        }

        if (frame.type == static_cast<uint8_t>(WfsMessageType::kAbort)) {
            transfer_.abort();
            return false;
        }

        WfsTransferSessionError result = frame.type ==
            static_cast<uint8_t>(WfsMessageType::kVerify)
                ? transfer_.verify() : transfer_.apply();
        const bool success = result == WfsTransferSessionError::kOk;
        bool display_updated = false;
        if (success &&
            frame.type == static_cast<uint8_t>(WfsMessageType::kApply) &&
            storage_ != nullptr && face_applied_ != nullptr) {
            display_updated = face_applied_(
                storage_->active_selection(), face_applied_context_);
        }
        cJSON* reply = cJSON_CreateObject();
        if (reply == nullptr || !add_bool(reply, "ok", success)) {
            cJSON_Delete(reply);
            return false;
        }
        if (frame.type == static_cast<uint8_t>(WfsMessageType::kVerify)) {
            if (!success && !add_string(
                    reply, "error", wfs_transfer_session_error_name(result))) {
                cJSON_Delete(reply);
                return false;
            }
        } else if (success) {
            if (!add_string(reply, "designId", transfer_.design_id()) ||
                !add_bool(reply, "displayUpdated", display_updated)) {
                cJSON_Delete(reply);
                return false;
            }
        }
        char json[kJsonResponseCapacity]{};
        size_t json_length = 0U;
        const bool printed = print_json(
            reply, json, sizeof(json), &json_length);
        cJSON_Delete(reply);
        if (!printed) return false;
        return send_json(
            frame.type == static_cast<uint8_t>(WfsMessageType::kVerify)
                ? static_cast<uint8_t>(WfsMessageType::kVerifyAck)
                : static_cast<uint8_t>(WfsMessageType::kApplyAck),
            session_id_, json, json_length, response, response_capacity,
            response_length, response_channel);
    }

    return send_error("unsupported_message_type", response,
                      response_capacity, response_length, response_channel);
}

}  // namespace watch::transport
