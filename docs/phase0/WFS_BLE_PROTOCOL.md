# WFS v1 BLE transport contract

**Status:** wire contract mirrored from the Web client. Firmware GATT server, command dispatcher, and explicit single-button Menu → Connectivity control are source-implemented. Default and configured-LittleFS ESP-IDF builds passed in workflow [49011142256](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/49011142256). No physical BLE behavior is verified. The current firmware advertises only the R1 text/shape subset (el=t,s); image assets and legacy settings commands remain unsupported.

## GATT profile

The Web client discovers a device whose advertised name starts with `ESP32_Watch`.

| Role | UUID | Properties |
|---|---|---|
| WFS v1 service | `f2c6b100-2f3a-4c1b-9d70-8e4a5c6b7100` | Primary service |
| Control RX | `f2c6b101-2f3a-4c1b-9d70-8e4a5c6b7100` | Client writes |
| Control TX | `f2c6b102-2f3a-4c1b-9d70-8e4a5c6b7100` | Server notifications |
| Data RX | `f2c6b103-2f3a-4c1b-9d70-8e4a5c6b7100` | Client writes |
| Data TX | `f2c6b104-2f3a-4c1b-9d70-8e4a5c6b7100` | Server notifications |

The legacy compatibility service remains part of the Web connection flow:

- Service: `4fafc201-1fb5-459e-8fcc-c5c9c331914b`
- Characteristic: `beb5483e-36e1-4688-b7f5-ea07361b26a8`
- The Web client sends legacy text commands such as `GET_AUTO_SLEEP` after connection.

The current Web client fixes the package chunk at up to 216 bytes. A maximum DATA frame is 16-byte WFS header + 8-byte DATA prefix + 216 package bytes = 240 bytes. An ATT Write Request carries at most ATT_MTU - 3 value bytes, so the mathematically exact minimum is ATT MTU 243 (240 + 3), not 247. The firmware records the negotiated MTU and rejects a valid BEGIN request at the GATT boundary below 243, before the worker reserves a staging file. NimBLE still prefers MTU 247, but accepting 243–246 avoids rejecting connections that can carry every byte of the current fixed-size frame. The Web client does not expose an MTU request API, so OS-level negotiation remains a hardware/browser verification item.

## Frame format

Every control or data message is one complete WFS frame. The fixed header is 16 bytes; all multi-byte integers are little-endian.

| Offset | Size | Meaning |
|---:|---:|---|
| 0 | 2 | ASCII magic `WF` (`0x57 0x46`) |
| 2 | 1 | Protocol major = `1` |
| 3 | 1 | Flags = `0` |
| 4 | 1 | Message type |
| 5 | 1 | Reserved = `0` |
| 6 | 2 | Sequence number, uint16 |
| 8 | 4 | Session ID, uint32 |
| 12 | 2 | Payload length, uint16 |
| 14 | 2 | Header CRC16 |
| 16 | variable | Payload |

Header CRC is CRC-16/CCITT with initial value `0xFFFF`, polynomial `0x1021`, no final XOR. It covers header bytes 0–13 only; payload integrity is provided by the WFS1 package checks.

The Web client uses one monotonically incremented transmit sequence counter shared by control and data characteristics. The same encoded DATA frame is reused for retransmissions, so a retry carries the same sequence number, transfer ID and chunk index. The server must treat an identical retransmission of the most recently accepted chunk as idempotent and re-send its ACK rather than writing the bytes twice. Firmware request validation therefore tracks one sequence stream across both RX characteristics. After HELLO (sequence 0), the first session request is sequence 1; later requests must be contiguous modulo uint16 wrap. Only a byte-for-byte identical retry of the immediately preceding DATA frame may reuse its sequence. A repeated control request, altered DATA retry, stale sequence, or wrong session is rejected.

Web-side payload limits are 220 bytes on Control RX and 224 bytes on Data RX. The WFS data frame is therefore at most 240 bytes. ATT Write Request overhead is 3 bytes, making 243 the exact minimum ATT MTU for that frame. DATA payload reserves 8 bytes for transfer ID and chunk index, leaving a maximum 216-byte package chunk.

## Message types

| Type | Name | Response | Channel |
|---:|---|---:|---|
| `0x01` | HELLO | `0x02` | Control |
| `0x03` | GET_CAPABILITIES | `0x04` | Control |
| `0x05` | GET_STATUS | `0x06` | Control |
| `0x07` | GET_FACE_STATUS | `0x08` | Control |
| `0x20` | BEGIN | `0x21` | Control |
| `0x22` | DATA | `0x23` | Data |
| `0x24` | VERIFY | `0x25` | Control |
| `0x26` | APPLY | `0x27` | Control |
| `0x28` | ABORT | none required by current client | Control |
| `0x7F` | ERROR | asynchronous error | Control or Data |

HELLO request payload is UTF-8 JSON:
`{"minMajor":1,"maxMajor":1,"client":"WatchFaceStudio"}`.
The HELLO response payload is JSON and the response frame must carry a nonzero session ID. The Web client reads the `device` field.

GET_CAPABILITIES returns JSON. The current Web packager consumes these fields:

- `upload`: whether package upload is available
- `pid`: device profile ID; current encoder expects `esp32-c3-gc9a01-240`
- `cw`, `ch`, `cs`: canvas width, height and shape; current encoder expects 240 × 240 and `circle`
- `bw`, `bh`: maximum supported bitmap width and height
- `obj`: maximum layout object count
- `assets`: maximum image asset count
- `json`: maximum layout JSON size in bytes
- `img`: whether RGB565 image assets are supported
- `stage`: currently available package staging capacity in bytes; must be nonzero for upload (firmware reports free LittleFS bytes minus a fixed 4 KiB metadata/headroom reserve)

GET_STATUS response is JSON; the Web UI reads `wifiConnected`. GET_FACE_STATUS response is JSON; after APPLY the Web client checks `faceId` and `transfer == "COMPLETE"` if the APPLY acknowledgement was lost.

## Package transfer

1. **BEGIN** request JSON: `transferId` (uint32), `packageLength`, `payloadSha256` (hex SHA-256 of WFS1 payload), and `designId`.
   - The receiver reserves the inactive slot and starts a non-resumable `.part` staging file.
   - BEGIN response JSON includes the same `transferId` and a nonzero `chunkSize`.
2. **DATA** payload: `transferId` uint32 LE, `chunkIndex` uint32 LE, then package bytes.
   - The Web client selects `min(216, ready.chunkSize)`.
   - Each chunk is stop-and-wait: the next chunk is sent only after a valid DATA ACK.
   - The client retries a chunk up to three times, waiting up to 8 seconds for each ACK.
   - DATA ACK payload must be at least 14 bytes: transfer ID at offset 0, chunk index at 4, cumulative received-byte count at 8, status byte at 12 (zero means success); byte 13 is reserved/extension space.
   - A successful ACK must echo the exact transfer ID and chunk index and report the expected cumulative byte count.
3. **VERIFY** request JSON: `{"transferId":...}`.
   - The firmware finalizes the sequential writer and validates the complete WFS1 envelope, manifest, layout, asset bounds and package SHA-256.
   - VERIFY response JSON includes `ok`; on failure it may include `error`.
   - VERIFY must not publish the package or change active-face NVS metadata.
4. **APPLY** request JSON: `{"transferId":...}`.
   - Only after a successful VERIFY does the firmware publish the verified package into the inactive A/B slot and commit the next active-face metadata generation.
   - APPLY response JSON includes `ok` and `designId`.
   - If the response is lost, the Web client queries GET_FACE_STATUS and accepts success only when the expected face ID is active and transfer state is `COMPLETE`.
5. **ABORT** request JSON: `{"transferId":...}`.
   - Abort removes only the temporary `.part` file. It must never delete a published A.wfs/B.wfs file or alter the active metadata record.

The firmware implementation must preserve this VERIFY/APPLY boundary. The storage coordinator exposes separate verify() and apply() operations specifically for this contract. The current command dispatcher is connected to the storage adapter and implements all WFS v1 transfer message types. Its advertised element set is intentionally t,s; image support is disabled until the R1 renderer can consume image objects.

## Error and retry behavior

- ERROR (`0x7F`) carries UTF-8 diagnostic text. The Web client rejects all pending request waiters when it receives this message.
- Invalid session IDs, malformed frame lengths, bad header CRC, wrong transfer IDs, out-of-order chunks, mismatched byte counts and conflicting duplicate chunks must be rejected.
- An exact retry of the last accepted DATA chunk must return the original cumulative byte count and success status without writing duplicate bytes.
- A failed or abandoned transfer is non-resumable. On next successful LittleFS mount, stale `.part` files may be removed; published slots and NVS metadata are preserved.
- Bluetooth is not initialized at boot. It is initialized only after the user enables Bluetooth from Menu → Connectivity; disabling Bluetooth must stop the transfer/advertising and return the radio to the off state.

## Implementation boundary

The UUIDs, frame encoding, message IDs, payload fields and retry behavior above are derived from the current Web Watch Face Studio client in `web/app.js`. They are the compatibility target for the firmware adapter. This document does not claim that GATT callbacks, BLE radio power transitions, MTU negotiation, or phone-to-watch transfer have been tested on hardware.
