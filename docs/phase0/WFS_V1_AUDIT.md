# WFS v1 frontend audit — Phase 0

Status: **INITIAL SOURCE MAPPING; NOT A COMPLETE FIRMWARE CONTRACT AUDIT.**

Audited branch: firmware/phase0-foundation  
Audited source baseline: 75c9299f786e944680cce8eea165579c1bb472a8  
Target profile in frontend: ESP32-C3 / GC9A01 / 240×240 / circular / RGB565.

The frontend sources below are present in this repository. There is no firmware parser or renderer yet, so firmware-side limits and behavior cannot be confirmed.

## 1. Source-of-truth map

| Concern | Source and symbol | Current evidence |
|---|---|---|
| Display profile | web/app.js: WFS_FIRMWARE_DISPLAY, WFS_FIRMWARE_PROFILE_ID | Fixed 240×240, center (120,120), radius 120; profile ID esp32-c3-gc9a01-240. |
| Default profile | web/device-profile.js: DEFAULT_PROFILE, compatibleWithCurrentFirmware() | 240×240 circle, rotation 0, RGB565. |
| Design schema | shared/schemas/watch-face.schema.json | schemaVersion 1; root objects maxItems 128; glyphOverrides maxItems 128; text maxLength 256. |
| Device compatibility | web/device-compatibility.js: errors() | Defaults to 16 objects and 16,384 UTF-8 JSON bytes when capability fields are absent; validates object types and firmware-supported properties. |
| WFS framing | web/app.js: WFS_UUID, wfsCrc16(), wfsEncodeFrame(), wfsDecodeFrame() | WF magic, protocol major 1, 16-byte header, little-endian sequence/session/payload length, CRC16-CCITT style polynomial 0x1021 with init 0xffff. |
| WFS package | web/app.js: buildWfsPackage() | WFS1 magic, version 1, 64-byte header, manifest + layout JSON + RGB565LE image bytes, SHA-256 payload digest and header CRC32. |
| Image input | web/template-studio.js: studioImageInput handler | Template Studio background image file limit is 8 MiB (8×1024×1024 bytes). |
| Device profile import | web/app.js: importDeviceProfile() | Profile JSON import limit is 65,536 bytes. |
| Transfer | web/app.js: sendWfsChunkWithRetry(), uploadCurrentDesign() | 8-byte chunk prefix, requested chunk capped at 216 bytes, up to 3 attempts, 8-second chunk ACK wait. |

## 2. Wire format details observed in frontend

### BLE service and characteristics

- Service: f2c6b100-2f3a-4c1b-9d70-8e4a5c6b7100
- Control RX: f2c6b101-2f3a-4c1b-9d70-8e4a5c6b7100
- Control TX: f2c6b102-2f3a-4c1b-9d70-8e4a5c6b7100
- Data RX: f2c6b103-2f3a-4c1b-9d70-8e4a5c6b7100
- Data TX: f2c6b104-2f3a-4c1b-9d70-8e4a5c6b7100

### WF frame

- Bytes 0–1: ASCII WF (0x57, 0x46).
- Byte 2: protocol major 1.
- Byte 4: message type.
- Bytes 6–7: uint16 sequence, little-endian.
- Bytes 8–11: uint32 session ID, little-endian.
- Bytes 12–13: uint16 payload length, little-endian.
- Bytes 14–15: CRC16 over bytes 0–13.
- Header size: 16 bytes.
- The frontend maintains one outgoing uint16 txSequence counter for the whole WFS session, shared by control and data characteristics; it wraps through uint16 serialization.
- The frontend validates incoming frame header/session/CRC but does not enforce incoming sequence ordering or correlate a response to the request sequence. Response waiters are keyed by response message type.
- Frame encoder rejects payloads above 224 bytes. Control writes are capped at 220 bytes; data writes at 224 bytes. The CRC16 protects the frame header only; package SHA-256 protects the WFS1 package payload.
- Chunk payload begins with uint32 transfer ID + uint32 chunk index, followed by up to 216 data bytes. The receiver-advertised chunk size is clamped to 216 by the frontend.

### Message flow

| Request → response | Purpose |
|---|---|
| 0x01 → 0x02 | HELLO / session creation |
| 0x03 → 0x04 | CAPABILITIES |
| 0x05 → 0x06 | Device status |
| 0x07 → 0x08 | Active face / transfer status |
| 0x20 → 0x21 | RESERVE transfer |
| 0x22 → 0x23 | CHUNK / ACK |
| 0x24 → 0x25 | VERIFY |
| 0x26 → 0x27 | APPLY |

Chunk ACK parsing expects at least 14 bytes: transfer ID at offset 0, chunk index at offset 4, cumulative received-byte count at offset 8, and status at offset 12. The frontend accepts status 0 and requires the byte count to equal the expected cumulative count.

### WFS1 package

- Header: 64 bytes.
- Magic: WFS1.
- Version: uint16 1 at offset 4.
- Header size: uint16 64 at offset 6.
- Manifest length: uint32 at offset 8.
- Layout JSON length: uint32 at offset 12.
- Asset count: uint16 at offset 16.
- Payload length: uint32 at offset 20.
- SHA-256 of payload: bytes 24–55.
- CRC32 over header bytes 0–55: uint32 at offset 56.
- Payload order: manifest JSON, layout JSON, then concatenated asset byte arrays.
- Image encoding: RGB565 little-endian.

## 3. Limits — do not confuse frontend defaults with firmware guarantees

| Limit | Frontend behavior | Classification |
|---|---|---|
| Objects per design | Schema permits 128; upload compatibility defaults to 16 unless caps.obj is advertised. | Schema + frontend fallback; actual firmware maximum NOT VERIFIED. |
| Layout JSON | Compatibility defaults to 16,384 bytes unless caps.json is advertised. | Frontend fallback; actual firmware maximum NOT VERIFIED. |
| Image assets | Package builder defaults to 16 unless caps.assets is advertised. | Frontend fallback; actual firmware maximum NOT VERIFIED. |
| Bitmap width/height | Cropped bitmap constrained by min(240, advertised bw/bh); RGB565 payload checked against width×height×2. | Frontend encoder constraint; firmware parser maximum NOT VERIFIED. |
| Staging capacity | caps.stage must be positive; header + payload must fit. | Runtime capability from device; no firmware implementation available to verify. |
| Template background file | 8 MiB. | Frontend UI/file-read limit. |
| Device profile import | 65,536 bytes. | Frontend UI/file-read limit. |
| Frame payload | 224 bytes encoder ceiling; control path 220 bytes; data path 224 bytes. | Frontend transport limit. |
| Chunk data | At most 216 bytes after 8-byte transfer/index prefix; negotiated value is now required to be an integer in 1..216. | Frontend transport limit + input validation. |
| Chunk retry | 3 attempts; each ACK waiter is 8 seconds. | Frontend transport policy, not measured against a device. |

The schema also constrains design ID to 1–64 characters, name to 1–80, description to 500, object name to 1–80, object ID to 1–64, text to 256, canvas dimensions to 1–1024, transform x/y to -1024..2048 and width/height to greater than 0 and at most 2048. These are schema bounds, not proof that the current firmware supports every permitted value.

## 4. Elements Water background behavior — issue found and correction

Source evidence before this correction:

- web/watch-face-catalog.js: m11 preset has waveConfig.animate=true.
- web/watch-face-catalog.js: renderLivePreview() called drawParametricWavePreview() with elapsed time even when options.image was present.
- web/watch-face-catalog.js: createObjects() serialized spec.waveConfig unchanged.
- web/template-studio.js: prepareCurrentDesign() passed the generated artwork asset to createObjects() but did not pass whether a custom background image was active.
- The Elements Water renderer already freezes its Guilloche phase when backgroundImage is active, but the WFS object exporter did not propagate that rule to the standalone wave element.

Correction in this branch:

- When a custom background image is active, renderLivePreview() supplies a copied waveConfig with animate=false.
- createObjects() receives hasCustomBackgroundImage and serializes animate=false for the exported wave element.
- Without a custom background image, the original animation setting is retained.
- The source spec object is not mutated.

Regression test: tests/frontend/wave-background.test.cjs covers both branches and confirms the preset configuration is not mutated.

## 5. Unverified firmware-side requirements

No C++ firmware source exists yet. Therefore the following remain **NOT VERIFIED**:

- Whether firmware accepts exactly this frame and WFS1 layout.
- Whether frame CRC and package CRC/SHA are checked identically.
- Whether ACK is sent only after a chunk is written and durable in staging.
- Duplicate, out-of-order and lost-ACK behavior.
- Actual ATT MTU and chunk size negotiated by phone/browser; the frontend's absolute chunk-data ceiling is 216 bytes, while a smaller device-advertised size is accepted.
- Actual object/asset/JSON/bitmap/staging limits.
- Image decoder and RGB565 endianness on the display path.
- Wave update scheduling and battery impact.
- VERIFY/APPLY rollback and power-loss recovery semantics.

Do not freeze a new binary protocol or claim end-to-end compatibility until a firmware parser/renderer is implemented and tested against frontend-generated golden packages.
