> Project-wide architecture map: [Project Technical Handbook](../README.md). Detailed rendering parity reference: [Rendering Engineering Reference](../handbook/RENDERING.md).

# WFS v1 frontend audit — Phase 0

Status: **FRONTEND SOURCE MAPPING + WFS1 ENVELOPE/MANIFEST/LAYOUT VALIDATORS + STREAMING PACKAGE VERIFY + POSIX/VFS SOURCE/WRITER + LITTLEFS VOLUME ADAPTER + METADATA/NVS PRIMITIVES + FACE PACKAGE STAGING SLICE IMPLEMENTED; PHYSICAL FILESYSTEM, METADATA-COUPLED APPLY, BLE, RENDERING AND HARDWARE VALIDATION PENDING.**

Audited branch: firmware/phase0-foundation  
Audited source baseline: 019d8d2cadfa19c3839cb7b5352a64a098d4bdb9  
Target profile in frontend: ESP32-C3 / GC9A01 / 240×240 / circular / RGB565.

Storage lifecycle design is tracked separately in [`STORAGE_DESIGN.md`](STORAGE_DESIGN.md); it is a design baseline, not an implemented filesystem manager.

The frontend sources below are present in this repository. A C++ WFS1 envelope reader, bounded JSON syntax validator, manifest/asset validator, layout semantic validator and Package Verify orchestrator exist. The target-facing path streams package and asset hashes through bounded buffers and uses the ESP-IDF mbedTLS adapter. Generic POSIX/VFS random-access source and staging writer are also present. These are source/host/build results, not proof of mounted LittleFS or target runtime behavior. BLE transfer, storage lifecycle, apply/rollback and rendering remain incomplete.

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

Regression test: tests/frontend/wave-background.test.cjs verifies the exported WFS wave object with and without an applied custom background and confirms the shared preset is not mutated. The live-preview branch is source-inspected but is not directly asserted by this test.

## 5. Unverified firmware-side requirements

The following remain **NOT VERIFIED or NOT IMPLEMENTED**:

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


## 6. Current source traceability — checked 2026-11-29

This section supersedes older line references and records the exact source snapshot inspected. Line numbers refer to the files at the blob SHAs below; they will move when those files change.

| Source | Blob SHA | Exact location | Finding |
|---|---|---|---|
| `web/app.js` | `c3970733618dae31ca8337d55ad6f4e7e8a3172a` | L27–28 | Fixed WFS export display: 240×240, center (120,120), radius 120; profile ID `esp32-c3-gc9a01-240`. |
| `web/app.js` | same | L480–485 | BLE UUIDs; CRC16-CCITT-style header check (init `0xffff`, polynomial `0x1021`); CRC32/IEEE (reflected polynomial `0xedb88320`); WF frame encoder/decoder. |
| `web/app.js` | same | L484–485 | 16-byte WF header. Encoder payload ceiling 224 bytes. Decoder checks magic, protocol major, reserved bytes, exact frame length and header CRC. It returns the sequence but does not enforce receive ordering. |
| `web/app.js` | same | L488–490 | Control writes capped at 220 payload bytes; data writes at 224. Response waiters are keyed by response type. |
| `web/app.js` | same | L659–699 | `buildWfsPackage()` clones/serializes, validates schema, checks fixed raster profile, applies capability fallbacks and runs compatibility validation. |
| `web/app.js` | same | L700–746 | Bottom image compositing, RGB565LE conversion, asset deduplication, manifest/layout/asset assembly, SHA-256 payload digest, 64-byte WFS1 header and header CRC32. |
| `web/app.js` | same | L748–780 | Stop-and-wait chunk upload; 8-byte transfer/index prefix; up to 3 attempts; 8-second ACK wait; validates transfer ID, chunk index, status and cumulative byte count; then VERIFY and APPLY. |
| `web/device-compatibility.js` | `5dfc7c5cb5b931d3dad62446db6b6c5d547857a4` | L8–27, L54–131, L132–139 | Eight accepted element types and chunk-size integer range 1–216. |
| `web/device-compatibility.js` | same | L61–114 | Default compatibility limits: 16 objects and 16,384 UTF-8 design JSON bytes; capability values can override these. |
| `web/device-compatibility.js` | same | L127–209 | Element/property validation, finite transforms, x/y range -1024..2048, width/height (0,2048], rotation 0, opacity 1, top-left anchor, image capability and source-asset checks. |
| `web/device-compatibility.js` | same | L211–343 | Font/style/data-binding/shape/glyph/wave compatibility rules. |
| `web/device-profile.js` | `8acf471d51df20b9d5c5a147fa19c878ec077db0` | L4–5, L13–34 | Default 240×240 circular GC9A01 RGB565 profile; validates imported dimensions (1..1024), shape, rotation, safe area and center. |
| `web/app.js` | same | L48 | Device-profile JSON import is rejected above 65,536 bytes. |
| `web/template-studio.js` | `b5fcf4e64a64e1d41d6e075da3b082be68402e8d` | L82–87, L99 | Applied custom background is passed to `createObjects()`; selected background file limit is 8 MiB. |
| `web/watch-face-catalog.js` | `924085fa498b9eb46789391079092fea470fb172` | L2718–2740, L2792–2821, L2902–2936 | Wave preview and export paths both freeze animation when the applied custom background image is active. |
| `shared/schemas/watch-face.schema.json` | `98e4ce878b63869b6c887b7b97f3aaf7c2fba732` | L17–37, L47–115, L380 onward | Version-1 design schema, 128 root objects, broad object-property schema and nested limits. |
| `tests/frontend/wave-background.test.cjs` | `cf70ed6276088c1f31eca574adfd61c09d565ce6` | whole file | Tests exported wave config with/without custom background and verifies preset immutability. It does not directly exercise canvas live-preview pixels. |
| `tests/frontend/wfs-chunk-size.test.cjs` | `aee136269ef248a0d4a100f3d1360275b89588f1` | whole file | Accepts 1, 131, 158, 216; rejects zero, negative, >216, fractional, string and non-finite values. |

### Important distinction: schema-valid is not firmware-compatible

The JSON Schema permits a broader editor/document model than the current upload compatibility validator:

- Schema object enum includes `background`, `moon`, `sunrise-sunset`, `gauge`, `progress-ring`, `group` and other types. The compatibility validator currently accepts only `text`, `digital-clock`, `analog-clock`, `date`, `weather`, `shape`, `image` and `wave`.
- Schema permits `shape: "arc"`; compatibility currently accepts only `rect`, `circle`, `rounded-rect` and `line`.
- Schema permits transform opacity 0..1, broad rotation and multiple anchors; upload compatibility currently requires opacity 1, rotation 0 and anchor `top-left` when these fields are supplied.
- Schema permits more font weights and glyph styling than the upload validator accepts. Compatibility currently permits font weights 400/600, safe font names `system-ui`, `sans-serif`, `inherit`, and rejects non-empty per-glyph overrides and custom glyph atlases.
- Schema permits up to 128 objects, while upload defaults to 16 unless the connected device advertises another integer limit. A device-advertised limit is runtime input, not a measured firmware guarantee in this repository.

These differences are intentional compatibility gates unless proven otherwise. A document can be valid and editable in the Web app while being rejected for upload.

### Current frontend limits and package accounting

- Root schema: `objects.maxItems = 128`; object `text.maxLength = 256`; `glyphOverrides.maxItems = 128`; `children.maxItems = 128`. These are document-schema limits, not firmware capacities.
- Upload fallback: `obj = 16`, `assets = 16`, `json = 16,384` bytes. The asset count is applied to the deduplicated image assets assembled by the package builder.
- The 16,384-byte JSON check is applied to serialized layout JSON. Manifest bytes and image bytes are additional package payload; all are included in the staging-space check.
- Staging check is `manifest + layout + image bytes + 64-byte header <= caps.stage`. A missing/non-positive `caps.stage` blocks package creation.
- Bitmap conversion is bounded by the smaller of the 240×240 encoder dimensions and advertised bitmap width/height; RGB565 payload must fit width × height × 2 bytes.
- Template Studio image import (8 MiB) and device-profile import (65,536 bytes) are browser file-input limits only. They do not describe the compressed/uncompressed image memory footprint or firmware storage limits.
- A data chunk is at most 216 bytes, preceded by an 8-byte transfer ID/chunk-index prefix, producing a maximum 224-byte WF frame payload and 240-byte complete frame. The actual chunk size is taken from the device's RESERVE response and validated in 1..216.
- The browser encodes one sequence counter across control and data frames. A chunk retry reuses the already encoded frame and sequence. Incoming sequence ordering is not enforced by the browser.
- The browser's chunk ACK parser requires at least 14 payload bytes; it checks transfer ID, chunk index, status byte 12 and cumulative byte count at offset 8. The meaning of any additional ACK bytes is not defined by this source.

### Compatibility-validator caveat

The compatibility module contains comments describing its rules as mirroring a firmware parser, but this repository currently has only a structural C++ WFS1 envelope reader; it does not yet parse the JSON layout or validate element-specific properties. Treat these rules as the **frontend's intended compatibility contract**, not proof of an implemented or verified firmware contract. Do not copy these assumptions into firmware without implementing and testing the corresponding parser behavior.

### Protocol checksum reference values

These standard check values are useful for independent C++ implementation tests:

- CRC16-CCITT-FALSE, init `0xffff`, polynomial `0x1021`, no reflection, xor-out `0x0000`: ASCII `123456789` → `0x29B1`.
- CRC32/IEEE, reflected polynomial `0xedb88320`, init `0xffffffff`, xor-out `0xffffffff`: ASCII `123456789` → `0xCBF43926`.

These are algorithm sanity checks, not a complete WFS package golden fixture.

### Deterministic WFS1 golden package — exporter-backed baseline

A deterministic text-only package has now been generated by the actual browser exporter and checked in:

- Design input: `tests/fixtures/wfs-v1-golden-design.json`.
- Binary package: `tests/fixtures/wfs-v1-golden.wfs` (943 bytes).
- Whole-package SHA-256: `c325568f50e7c8445b2a5b27a7fa04c87c6a4a2719d8335156a034e43716581d`.
- Payload SHA-256 (header bytes 24–55): `9e3e320f6fdf00f5c25beae34854cd564d7ebbb8c71e89d44109c31199dc4edc`.
- Header: 64 bytes; manifest length 277; layout JSON length 602; asset count 0; payload length 879.
- Header CRC32/IEEE over bytes 0–55: stored little-endian as `f2 aa 2b 0d` (numeric value `0x0D2BAAF2`).
- Payload layout: manifest JSON (277 bytes) followed by layout JSON (602 bytes); no image bytes in this first fixture.

The fixture is produced by `tests/helpers/wfs-exporter-harness.cjs`, which extracts and executes the real `buildWfsPackage()` implementation and its direct helpers from `web/app.js` in a Node VM. It does not reimplement the WFS1 packer. The fixture design intentionally contains no image layers, so the browser image/canvas conversion path is not invoked.

Run `node tests/tools/generate-wfs-v1-golden.cjs --write` to regenerate the binary from the checked-in design and current exporter. The frontend regression test compares the regenerated bytes with the checked-in file, then independently checks magic/version/header size, field lengths, reserved fields, CRC32, payload SHA-256, manifest/layout boundaries, manifest asset count and layout SHA-256.

CI evidence: run [46214171180](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46214171180) passed all 14 tests during initial generation; run [46214272413](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46214272413) then passed all 14 tests against the committed binary fixture.

**Scope limitation:** the text-only fixture has zero image assets. The image fixtures below cover one asset and two sequential assets. They do not prove real browser Canvas rendering or C++ parser behavior; no firmware parser exists yet.

### Image-bearing WFS1 golden package — RGB565LE and asset metadata

A second deterministic package now covers the actual image conversion and asset-assembly branch:

- Design input: `tests/fixtures/wfs-v1-golden-image-design.json`.
- Binary package: `tests/fixtures/wfs-v1-golden-image.wfs` (1,070 bytes).
- Whole-package SHA-256: `ab331acd71448a6d6ebf2f3433285bae3b186915024e5cf6151d5f6a73ca8b1f`.
- Payload SHA-256: `798134a9cffa1a4bdf385541591aac1775df0774c29c56527fb413b018a652bd`.
- Header fields: manifest 478 bytes; layout 520 bytes; asset count 1; payload 1,006 bytes.
- Header CRC32/IEEE over bytes 0–55: stored as `aa 6c f4 c6` (numeric value `0xC6F46CAA`).
- Asset metadata: `asset_0_2x2`, 2×2 RGB565LE, 8 bytes, offset 0; asset SHA-256 `c1aa0c589ca63fe0c3dc97c53905fedd7be3df7e487591d102fa55cf1cc6ffeb`.
- Expected pixel bytes in row-major order: `00 f8 e0 07 1f 00 ff ff` (red, green, blue, white).

The test harness invokes the real `convertImageToRgb565()` and `buildWfsPackage()` functions from `web/app.js`. A minimal fake Image/Canvas surface supplies a deterministic 2×2 RGBA source so the test does not depend on browser image interpolation or host graphics libraries. The color conversion, asset digest, manifest metadata, offsets, payload concatenation and package header are produced by the actual exporter functions.

Run `node tests/tools/generate-wfs-v1-golden-image.cjs --write` to regenerate this binary. The regression test compares the complete output byte-for-byte and independently verifies the package header CRC32, payload SHA-256, layout digest, asset digest, dimensions, offset, byte length and RGB565LE byte order.

CI: initial generation run [46214385590](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46214385590) passed all 16 frontend tests. After committing the image binary, run [46214483267](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46214483267) passed all 16 tests against both checked-in golden packages.

**Scope limitation:** this one-image fixture verifies a single asset at offset 0. The multi-image fixture below verifies a second asset at offset 8. Unequal-size assets, malformed asset metadata, real browser Canvas rendering and the C++ firmware parser remain unverified.

### Multiple-image WFS1 golden package — sequential asset offsets

A third fixture verifies that more than one image is serialized as separate assets and concatenated in manifest order:

- Design input: `tests/fixtures/wfs-v1-golden-multi-image-design.json`.
- Binary package: `tests/fixtures/wfs-v1-golden-multi-image.wfs` (1,778 bytes).
- Whole-package SHA-256: `e86762f6331b905c38c5e738cdf939631251af81d3b0e0a6a1a41f5ad7051b5f`.
- Payload SHA-256: `b4a74a4fa4cf9edbf1b6ce55622e4921bda60ee4e525300236d81fb55ffc9dae`.
- Header fields: manifest 705 bytes; layout 993 bytes; asset count 2; payload 1,714 bytes.
- Header CRC32/IEEE over bytes 0–55: stored as `5d 24 b0 af` (numeric value `0xAFB0245D`).
- Asset 0: `asset_0_2x2`, offset 0, length 8 bytes.
- Asset 1: `asset_1_2x2`, offset 8, length 8 bytes.
- Both asset slices have the expected RGB565LE bytes `00 f8 e0 07 1f 00 ff ff` and SHA-256 `c1aa0c589ca63fe0c3dc97c53905fedd7be3df7e487591d102fa55cf1cc6ffeb`.

The design places a non-image object before the two images in z-order so the current bottom-image compositing rule does not combine them. The test confirms both assets remain distinct, offsets are sequential, layout references match manifest asset IDs, and each byte slice hashes to its manifest digest.

Run `node tests/tools/generate-wfs-v1-golden-multi-image.cjs --write` to regenerate. CI run [46214696871](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46214696871) passed all 18 frontend tests against the three checked-in golden packages.

**Scope limitation:** the multi-image case uses two equal-size 2×2 images. It verifies a non-zero second offset, but not unequal asset sizes, more than two assets, or malformed/overlapping/out-of-range offsets. Those remain parser-test cases.

### Initial C++ WFS1 envelope reader — host-tested and ESP-IDF build passed

The first C++ parser layer is implemented in `main/wfs/wfs1_package_reader.h` and `main/wfs/wfs1_package_reader.cpp`.

- API: `parse_package(data, length, sha256_callback, context, PackageView*)`.
- Performs no dynamic allocation. `PackageView` contains non-owning pointers into the original package buffer; that buffer must remain alive while the view is used.
- Validates WFS1 magic, format version, 64-byte header size, reserved fields, header CRC32, exact payload length, non-empty manifest/layout sections, section boundaries and payload SHA-256.
- SHA-256 is supplied through a callback. The host test uses OpenSSL EVP; the ESP-IDF/mbedTLS callback is not yet connected to a firmware transfer/apply path.
- Returns raw manifest JSON, layout JSON and concatenated asset-data slices plus the header asset count.
- At the time this historical gate was introduced, it deliberately did **not** parse JSON, validate manifest asset records/offsets, validate object/property semantics, write storage, or render a face. Later manifest/layout validators and the Package Verify orchestrator are documented in the subsequent gate sections; do not interpret this historical scope statement as the current overall status.

Host test: `tests/firmware/wfs1_package_reader_test.cpp` compiles with C++17, `-Wall -Wextra -Werror -pedantic` and OpenSSL; it parses all three golden packages and checks malformed headers, reserved fields, lengths, CRC32, missing/failing SHA callback and payload-digest mismatch. Host workflow run [46214942998](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46214942998) passed. The ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 project build also passed after adding the source to `main/CMakeLists.txt`, on run [46214942919](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46214942919), commit `a4b1ac0e635e96caeea024b1abd830e2e625d0a4`. This is compile/link evidence only: the parser is not yet called at runtime, and no physical board test has been performed.

### P0-D remaining work

1. DONE — text-only package fixture generated by the real browser exporter; byte-for-byte comparison and independent header CRC32, payload SHA-256, manifest/layout length and layout digest checks.
2. DONE — one-image and two-image fixtures exercise the real RGB565 conversion/package path; independently verify asset SHA-256, dimensions, byte lengths, RGB565LE bytes, sequential offsets 0 and 8, manifest order and layout references.
3. NEXT — add malformed fixtures: truncated header, wrong magic/version/header length, inconsistent payload lengths, bad header CRC, bad payload SHA, invalid manifest/layout lengths, overlapping/out-of-range asset offsets and unsupported element/property combinations. Add unequal-size/more-than-two-asset cases if the parser design requires them.
4. NEXT — extend the C++ reader with JSON manifest/layout validation and asset-record bounds/offset checks; then run the same fixtures through that semantic parser and compare parsed fields and asset slices.
5. Keep firmware acceptance, storage durability, rollback and runtime rendering marked NOT VERIFIED until corresponding firmware and hardware tests exist.


### Protocol-handshake constraints — current state

- CAPABILITIES now has a strict 15-field version-1 JSON Schema and a runtime validator. `connectWfsProtocol()` validates the decoded response immediately and fails the WFS handshake closed on malformed or contradictory values.
- `buildWfsPackage()` consumes the validated `bw`, `bh`, `obj`, `assets`, `json`, `img`, `stage`, `el` and `wc` values directly; missing/zero values are no longer replaced by permissive defaults.
- The canonical valid CAPABILITIES fixture and malformed-response tests are recorded in section 7 below. Firmware-side CAPABILITIES construction is still pending.
- `waitForWfsMessage()` stores one waiter per response message type. The current upload flow is sequential, but concurrent requests expecting the same response type would replace the previous waiter. Preserve one in-flight request per response type unless the correlation model is redesigned; this constraint still needs protocol-level tests.


## 7. CAPABILITIES contract — implemented in frontend

A strict machine-readable response contract now exists at `shared/schemas/wfs-v1-capabilities.schema.json`. Runtime validation is implemented in `web/device-compatibility.js` (`validateCapabilities`, blob `6dd546db034514601bf48b65c47487c3b00ac481`, lines 54–131) and is called immediately after decoding WF response type `0x04` in `web/app.js` (blob `c3970733618dae31ca8337d55ad6f4e7e8a3172a`, line 492).

### Required fields and wire meaning

All 15 fields are required. Unknown fields are rejected for schema version 1. The `v` field versions the CAPABILITIES JSON contract independently from the WF frame protocol major.

| Field | Type / allowed value | Meaning |
|---|---|---|
| `v` | integer, exactly 1 | CAPABILITIES schema version |
| `upload` | boolean | Face-package upload currently enabled |
| `pid` | string, 1–64 chars | Stable device profile identifier |
| `cw`, `ch` | integer, exactly 240 | Logical canvas dimensions |
| `cs` | string, exactly `circle` | Logical canvas shape |
| `bw`, `bh` | integer, 0–240 | Maximum image bitmap dimensions; both zero when image support is disabled |
| `obj` | integer, 0–128 | Maximum design object count |
| `assets` | integer, 0–65,535 | Maximum distinct RGB565 asset count; matches the WFS1 header's uint16 asset-count field |
| `json` | uint32 byte count | Maximum serialized layout JSON bytes; zero means no layout JSON upload |
| `img` | boolean | RGB565 image asset support |
| `stage` | uint32 byte count | Currently available package staging capacity, including the 64-byte WFS1 header; zero means upload disabled |
| `el` | string | Unique comma-separated element codes: `t,dc,ac,d,w,s,i,v`; empty means no element type is supported |
| `wc` | integer, 0 or 1 | Weather condition support: 0=no, 1=yes |

### Cross-field rules

- `img=true` requires element code `i`, positive `bw` and `bh`, and at least one asset slot.
- `img=false` requires `i` absent, `bw=0`, `bh=0`, and `assets=0`.
- `wc=1` requires weather element code `w`.
- `upload=true` requires `stage>=65` and `json>=1`.
- `upload=false` requires `stage=0`.
- Zero is a real value with the meanings above. Missing fields, strings in numeric fields, fractional values, negative values, unknown element codes, duplicate element codes and unknown keys are rejected. The client no longer converts missing/zero values into permissive defaults.
- The current exporter still rejects a device whose profile ID, canvas dimensions or shape do not match its fixed 240×240 circular rasterizer.

### Runtime integration and tests

- The Web client validates the decoded CAPABILITIES object before exposing the connection as WFS v1 ready. A malformed response causes the WFS handshake to fail closed; the app may remain connected in legacy mode.
- Package generation consumes negotiated `bw`, `bh`, `obj`, `assets`, `json`, `img`, `stage`, `el` and `wc` values directly. It no longer substitutes fallback values for missing or zero fields.
- `tests/fixtures/wfs-v1-capabilities.json` is the canonical valid CAPABILITIES response fixture. `tests/frontend/wfs-capabilities.test.cjs` (blob `afe9d0466ef259311191618cd5f13a6328acac4b`) loads this fixture and covers valid image/no-image responses, explicit zero capacities, missing/unknown keys, type/range errors and contradictory cross-field combinations. It also checks that the runtime field list matches the checked-in JSON Schema.
- The JSON Schema is a checked-in contract artifact; the browser runtime uses the hand-written validator rather than loading a general-purpose JSON Schema engine. The test guards field-set parity, while behavior tests exercise the runtime validator. A full JSON Schema engine conformance test is not currently included.
- This is a frontend contract definition, not evidence that firmware currently emits these fields. Firmware-side CAPABILITIES generation and C++/host cross-validation remain pending.

### Remaining CAPABILITIES work

1. Freeze this schema as the WFS v1 handshake contract before implementing the firmware response.
2. Add firmware-side capability construction from actual board/profile/storage/renderer limits; do not advertise unmeasured capacities.
3. Reuse the canonical JSON fixture in future C++ tests to cross-check the firmware response against the JS validator.
4. Add protocol tests for malformed UTF-8/JSON and the behavior when CAPABILITIES validation fails during handshake.


### Latest CI correction

The first CI attempt after adding the validator failed at JavaScript syntax checking because the module already had an `ELEMENT_CODES` mapping and the new validator declared a second constant with the same name. The new set was renamed to `CAPABILITY_ELEMENT_CODES`. The corrected source passed syntax checks and all 12 frontend tests on run [46213146038](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46213146038). A later change switched the tests to load the canonical JSON fixture; that follow-up run is tracked separately in Phase 0 status.


## 8. Manifest and asset-table contract — source-inspected 2026-11-29

The actual exporter constructs the manifest in `web/app.js` inside `buildWfsPackage()`. Its current fields are:

| Field | Meaning / validation still required |
|---|---|
| `packageFormatVersion` | Integer 1; must match WFS1 package version. |
| `designId`, `name` | Copied from the serialized design; firmware must validate type, UTF-8 length and allowed characters before use. |
| `schemaVersion` | Integer 1; must match the supported layout schema. |
| `deviceProfileId` | Must match the active device profile. |
| `requiredCapabilities` | Array of capability strings derived from object types; firmware must reject unknown or unavailable capabilities. |
| `layoutSha256` | Hex SHA-256 of the exact layout JSON bytes; verify against the layout section independently of the outer payload digest. |
| `assets` | Array of records described below; its count must equal header `asset_count`. |

Each asset record currently contains `assetId`, `mediaType`, `encoding`, `width`, `height`, `byteLength`, `offset` and `sha256`. The exporter uses `mediaType=image/rgb565`, `encoding=rgb565le`; offset is relative to the start of the concatenated asset-data region, not the start of the whole package. The asset digest covers that asset's exact RGB565LE byte range. Repeated source images may be deduplicated, so distinct image objects can refer to one package asset ID.

Source evidence: `web/app.js` blob `c3970733618dae31ca8337d55ad6f4e7e8a3172a`, `buildWfsPackage()` around the asset conversion/manifest assembly region (approximately lines 659–746 in that source snapshot). The three golden package fixtures cover zero, one and two asset records; the multi-image fixture places the second asset at offset 8.

**Important:** the C++ reader currently validates only the 64-byte envelope, payload length, header CRC32 and payload SHA-256. It exposes the manifest/layout/asset byte spans but does not parse the manifest, verify `layoutSha256`, check asset offsets/ranges/overlap, validate per-asset SHA-256, or correlate header asset count with the manifest. Those are explicitly pending; a valid envelope is not yet a semantically valid watch-face package.

Gate B implementation is recorded in section 10. The next unit is bounded layout JSON/schema validation and image-object-to-manifest-asset reference resolution; keep it separate from manifest parsing and do not add a DOM parser by default. The validator must reject duplicate asset IDs, unknown encodings/media types, zero or excessive dimensions, multiplication overflow in width×height×2, out-of-range/overlapping asset spans, incorrect per-asset hashes, incorrect layout hash, and header/manifest asset-count mismatch. It must also accept legitimate deduplicated object references to the same asset record.


## 9. Gate A JSON syntax validator — 2026-11-29

A dedicated no-allocation JSON syntax validator now exists at `main/wfs/wfs1_json_validator.h/.cpp`. It validates the manifest as a bounded byte span with maximum container depth 8, strict JSON number grammar, UTF-8 validity, escape handling and Unicode surrogate pairing. It does not construct a DOM or allocate a token list.

The generic syntax layer intentionally accepts duplicate object keys because JSON grammar itself permits them. The WFS1 manifest-specific parser in Gate B must reject duplicate required/recognized contract keys, including duplicates expressed through escaped key spellings.

Initial host test run [46223301344](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46223301344) passed. Follow-up host run [46223361245](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46223361245) also passed syntax validation against the manifest section of all three golden packages. The ESP-IDF build including this source passed on run [46223298365](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46223298365). This is compile/link evidence only; runtime stack/CPU behavior and physical-board memory use remain unmeasured. This validator does not yet establish manifest semantic validity or asset safety.


## 10. Gate B — manifest semantic validation — implementation update (2026-11-29)

The first bounded C++ semantic validator is now implemented in `main/wfs/wfs1_manifest_validator.h/.cpp`.

It validates the exact eight-field manifest contract and each exact eight-field asset record; rejects unknown/duplicate fields, including duplicate keys written with ASCII JSON escapes; validates versions, design metadata, device profile and the currently emitted capability vocabulary; verifies layout and per-asset SHA-256; checks the header asset count; and validates image media type, encoding, dimensions, RGB565 byte length, unique IDs and contiguous asset offsets. Caller-provided `ManifestWorkspace` storage carries parsed asset records; the implementation does not allocate heap memory. Required capability values are returned as a public `ManifestCapability` bitset.

The current exporter was source-checked: it sets each asset offset from the running `assetOffset` and increments that counter by the emitted asset's byte length. Gate B therefore requires exact contiguous coverage of the asset-data region, not merely pairwise non-overlap.

Host run [46232466217](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46232466217) passed all three golden packages and adversarial manifest cases under strict C++17 warnings. ESP-IDF build run [46232233451](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46232233451) passed with the new source in the firmware component.

**Scope at this historical manifest-only gate:** layout JSON semantics, object-to-asset reference resolution, unused-asset rejection and full required-capability comparison were not yet included. These were added by the later layout validator and Verify gates. BLE/storage integration and target runtime memory/stack/CPU measurements remain outside this validator. Host/build results are not physical-board evidence.


## 7. Firmware package-validation progress — 2026-11-29

- **Gate A:** bounded JSON syntax validation implemented; no heap/DOM/token array/input copy; fixed maximum nesting depth 8.
- **Gate B:** manifest contract and asset metadata validation implemented; exact root/asset fields, duplicate/unknown-field rejection, capability bitset, profile, dimensions, byte length, contiguous offsets, asset count and layout/asset SHA checks.
- **Gate C host:** boundary tests cover manifest size 8,192/8,193 bytes, 16/17 assets, exact/undersized scratch, ID/name Unicode boundaries, repeated failure→success with workspace reuse, and truncation at every non-empty byte prefix.
- **Gate C sanitizer:** manifest host suite passes AddressSanitizer and UndefinedBehaviorSanitizer in CI, run [46235252396](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46235252396).
- **Still pending:** target ESP32-C3 stack/heap/CPU measurements, firmware mbedTLS callback integration, layout JSON semantics, object-to-asset resolution, unused-asset policy and capability-to-object consistency.
- These gates validate the package envelope and manifest only. They do not yet establish a complete WFS1 package verification or BLE/storage/apply path.


## 8. Layout JSON contract audit — 2026-11-29

Source inspected:
- `shared/schemas/watch-face.schema.json`
- `web/device-compatibility.js` — `errors()`, `SUPPORTED_TYPES`, `TYPE_CAPABILITY`
- `web/app.js` — `serializeDesign()`, `buildWfsPackage()`, `blankDesign()`

### 8.1. Schema surface versus upload-compatible subset

The JSON Schema permits 14 object types:
`background`, `image`, `shape`, `analog-clock`, `digital-clock`, `date`, `text`, `weather`, `moon`, `sunrise-sunset`, `gauge`, `progress-ring`, `group`, `wave`.

The current upload compatibility validator accepts only 8:
`text`, `digital-clock`, `analog-clock`, `date`, `weather`, `shape`, `image`, `wave`.

- Non-empty `children` arrays are rejected; nested group rendering is not part of the current firmware contract.
- The root canvas must match the advertised 240×240 circular profile.
- Object count and serialized JSON byte count are checked against negotiated `caps.obj` and `caps.json`; frontend fallbacks are 16 objects and 16,384 bytes.
- Object-specific restrictions are stricter than the broad schema: rotation must be zero, opacity fully opaque, anchor top-left, only a limited font/data-binding/style/wave/hand subset is accepted.
- Firmware layout validation must implement this upload-compatible subset, not every type/property accepted by the general project schema.

### 8.2. Asset reference behavior

- Before rasterization, compatibility checks that each image object's source `assetId` exists in the browser's available asset set.
- During package construction, each image is converted to RGB565LE; the layout object's `assetId` is replaced with the generated package asset ID.
- The exporter deduplicates identical converted image assets. Multiple layout objects may therefore reference one manifest asset record.
- The manifest asset list is built from those generated records. The firmware layout validator must resolve every image object's final `assetId` against the validated manifest table, reject unknown references, and decide/reject unused asset records. Current exporter behavior indicates every generated record should be referenced at least once.

### 8.3. Nesting-depth policy and frontend guard

- Gate A JSON syntax validation has a fixed maximum nesting depth of 8.
- The general design schema allows root `metadata` as an object with `additionalProperties: true`, with no schema-level bound on nested values.
- `serializeDesign()` clones the full design and `buildWfsPackage()` serializes that full object as layout JSON.
- **Frontend guard added:** `WfsDeviceCompatibility.errors()` now measures nesting depth in the exact serialized JSON string (ignoring braces/brackets inside quoted strings) and rejects depth greater than 8. This aligns the browser upload gate with Gate A. Regression test checks depth 8 accepted and depth 9 rejected; frontend CI run [46235728467](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46235728467) passed.
- The normal blank design also includes `createdAt` and `updatedAt`; these bounded strings are not themselves a depth concern. No current app.js use of root `metadata` was found beyond schema acceptance.
- The previously identified browser/firmware nesting-policy gap is closed for the current upload path. Firmware layout validation must still enforce the same maximum depth of 8; this is not a hardware/runtime result.

### 8.4. Recommended resolution before layout parser implementation

1. Keep the 8-level parser bound unless a measured need justifies changing it. The frontend upload compatibility guard now enforces this limit.
2. Keep metadata in the saved project; do not silently strip user data. The upload path may include metadata, but it must remain within the depth limit.
3. Freeze an explicit root/object/property allowlist from the current compatibility rules. Do not treat every schema-valid field as firmware-supported.
4. Add caller-owned bounded object-reference scratch. Validate unique object IDs, object count, image asset references, duplicate/dangling references, and capability bits against actual top-level object types.
5. Keep layout parsing allocation-free and validate JSON syntax before semantic extraction. Include boundary/adversarial tests for nesting, strings, object count, unknown fields, numeric ranges and asset-reference resolution.

No layout validator code has been added in this audit step. The next implementation unit should begin with the frozen accepted-field table and a small test fixture matrix, then add the bounded parser.

### 8.5. Layout structural validator — first implementation (2026-11-29)

The first firmware-side structural validator now exists:

- `main/wfs/wfs1_layout_validator.h/.cpp` accepts the package byte spans plus a validated `ManifestView`, and checks JSON syntax/depth before semantic traversal.
- Root allowlist: `schemaVersion`, `designId`, `name`, `description`, `deviceProfileId`, `createdAt`, `updatedAt`, `canvas`, `metadata`, `objects`. Required identity/profile/canvas/object fields are enforced; layout `designId` and `name` must match the manifest's exact JSON string spans.
- Canvas must match the negotiated logical width/height and shape (defaults 240×240 circle); background color must be `#RRGGBB`.
- Object allowlist follows the 24 top-level fields in the current schema. Supported object types are the current eight upload types only. Non-empty `children` is rejected; type-specific checks cover shape, weatherFields, showSeconds/showAmPm, waveConfig presence, and the required dataBinding source for digital clock/date/weather.
- Transform requires x/y/width/height, checks finite supported ranges, and enforces rotation=0, opacity=1 and top-left anchor.
- IDs are ASCII contract IDs and unique. Each image asset ID resolves against the manifest table; duplicate object references to one deduplicated asset are accepted; dangling references and unreferenced manifest assets are rejected.
- The validator derives the capability bitset from actual objects (including weather.condition) and requires exact equality with manifest `requiredCapabilities`.
- Workspace records hold byte offsets into the original layout, object type and asset index. The input package and caller workspace must remain alive while the returned view is used.

Host verification: run [46237199584](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46237199584) passed the full current host workflow, including layout tests under AddressSanitizer and UndefinedBehaviorSanitizer.

**Not yet a complete layout schema validator:** nested renderer property objects (`style`, `textStyle`, `handConfig`, `renderHints` and full `waveConfig` ranges), text/data-format details and all per-type numeric/style constraints still need a dedicated follow-up gate. The current implementation is deliberately structural and must not be treated as proof that every frontend-accepted property is safe to render.

### 8.6. Next layout gate

1. Freeze nested property allowlists and numeric/string constraints directly from `WfsDeviceCompatibility.errors()` and the exporter, including all default-value semantics.
2. Validate data-format tokens, printable text, font/style limits, hand configuration and full wave ranges.
3. Add boundary and adversarial tests for every nested object, wrong JSON types, duplicate nested keys, numeric overflow and string edge cases.
4. Add a package verification orchestrator that runs envelope → manifest → layout in order and only publishes a complete verified view on success.
5. The mbedTLS callback and Package Verify orchestrator were added in later gates. Remaining target work is to measure stack/heap/CPU with maximum negotiated limits; keep BLE/storage/apply integration blocked until the storage lifecycle and target resource checks are accepted.

ESP-IDF build integration for the first layout structural pass also passed on run [46237199504](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46237199504), source snapshot `e2b3228b0aca2359d044da9decc778c7ec918982`. This does not close the nested-property or target-resource gates.

### 8.7. Wave configuration semantic checks

The firmware layout validator now parses the waveConfig object field-by-field. It rejects unknown/duplicate keys, wrong JSON types, out-of-range values and malformed colors. Ranges and optional defaults mirror the current frontend compatibility gate. Host strict + sanitizer run [46237877269](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46237877269) passed. The ESP-IDF build for source snapshot `a4601c041ce5a3ba7876b41d048e23533e86240f` was still running when this note was written.

Remaining nested-property work: style/textStyle, handConfig, data-format token allowlists and renderHints.



### 8.8. Data-binding source and format validation

The firmware parser now retains the optional `dataBinding.format` string and validates it after the full object is read, so the JSON property order does not affect the type/source decision. Digital-clock formats accept only the frontend token set `HH`, `mm`, `ss`; date formats accept `YYYY`, `ddd`, `MMM`, `MM`, `DD`. Unsupported alphabetic tokens are rejected. Weather retains the frontend's current permissive format handling and still requires `source=temperature`; digital-clock/date/weather source pairing and prohibition of bindings on unrelated object types are enforced by the object-level checks.

Host strict + ASan/UBSan run [46238463909](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46238463909) passed. ESP-IDF build run [46238346336](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46238346336) was in progress when this note was written. Remaining nested-property gates include `style`, `textStyle`, `handConfig` and `renderHints`.


### 8.9. textStyle semantic validation

A bounded firmware parser now validates `textStyle` rather than treating it as opaque JSON. It rejects unknown and duplicate nested keys, unsafe fonts, unsupported weights, invalid sizes/scales/colors, custom glyph metrics (`fontId`, `width`, `height`) and non-neutral advanced glyph options. The accepted subset follows `WfsDeviceCompatibility.errors()` and the schema: safe font family, alignment, size, weight 400/600, scaleX/scaleY, fill, plus neutral defaults for properties that the current renderer does not implement.

Host strict + ASan/UBSan run [46239393613](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239393613) passed. ESP-IDF build run [46239393690](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239393690) was in progress at this update. `style`, `handConfig`, and `renderHints` remain open.


### 8.10. style semantic validation

The firmware now parses the renderer `style` object with an explicit field allowlist. Fill/stroke colors must be #RRGGBB; backgroundColor is rejected when active because separate shape background fills are unsupported; stroke is shape-only; a non-shape style.fill is accepted only when textStyle.fill is also present; nonzero cornerRadius requires a rounded-rectangle shape. strokeWidth and cornerRadius are constrained to the frontend's integer ranges. Unknown/duplicate keys and unsupported combinations are rejected.

Host strict + ASan/UBSan run [46239587425](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239587425) passed. ESP-IDF build run [46239570838](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239570838) was in progress at this update. `handConfig` and `renderHints` remain open.


### 8.11. renderHints semantic validation

The firmware now validates the four schema fields in `renderHints`. `preferredUpdateMs` is an integer from 100 to 86,400,000; `staticLayer`, `requiresAntialias` and `requiresBitmap` must be booleans. The two required rendering capabilities are rejected when true because they are not supported by the current device. Unknown/duplicate keys are rejected.

### 8.12. handConfig semantic validation

The firmware now parses analog hand configuration and each nested hand object. It validates length (0–100), width (0.25–16), tail (0–50), optional #RRGGBB colors and boolean visibility. Center radius is 0.5–12, center color is #RRGGBB, and outer-ring/hour-tick flags are booleans. Non-empty handConfig is analog-clock-only; an empty object remains compatible on other types, matching the frontend's `Object.keys()` check. Unknown/duplicate fields are rejected.

Host strict + ASan/UBSan run [46239855116](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239855116) passed. ESP-IDF build [46239795781](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239795781) completed successfully for the D.5/D.6 source snapshot; this is compile/link evidence only.


### 8.13. Clock mode and text payload validation — implementation committed, CI pending

The layout validator now reads `clockMode`, `timeFormat`, `showSeconds` and `showAmPm` instead of treating them as opaque values. The accepted clock mode must match the selected analog/digital element; hybrid mode is not supported by this firmware profile. Time format is restricted to 12h/24h. Seconds and AM/PM flags must be booleans and are digital-clock-only. AM/PM true requires 12h; explicitly hiding AM/PM in 12h mode is rejected, matching `WfsDeviceCompatibility.errors()`.

The `text` field now checks decoded JSON string content: at most 256 printable ASCII characters. Escaped printable ASCII is accepted; control characters and non-ASCII code points are rejected.

Adversarial tests were added for mismatched/hybrid clock modes, invalid/missing time format, AM/PM combinations, wrong element type, 256/257-character text, non-ASCII/control content and escaped printable text. Source commit [9bd4dad](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./commit/9bd4dad0298add9272ad75314db073a478e90ca0); test commit [ec47eb1](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./commit/ec47eb1728795ae54aa2e2eb3cb09ba19cee48ad). D.7 is covered by the passing host strict + ASan/UBSan run [46243093373](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46243093373) and ESP-IDF build [46243007109](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46243007109).


### 8.14. Package-level Verify orchestration

Added `wfs1_package_verify.h/.cpp` as the single read-only entry point for a complete WFS1 package check. It calls the existing envelope reader first, then manifest/asset validation, then layout validation. It stops on the first failure and records both the failed stage and the underlying error enum. It does not allocate, mutate package bytes, or write storage.

The caller provides two independent scratch regions: `ManifestAssetView[]` and `LayoutObjectView[]`. A successful `PackageVerifyView` contains non-owning pointers into the original package and these workspaces; their lifetimes must cover every use of the view. On any failure, the output view is cleared.

Host tests verify all three existing golden packages end-to-end; envelope, manifest-workspace and layout-workspace failure paths; exact diagnostic stage/error; output clearing; and repeated workspace reuse through failure→failure→success. The test suite also runs 768 deterministic mutations over the three golden packages, checking that failures leave no published view and successful outputs preserve cross-layer invariants. Host strict + ASan/UBSan run [46243093373](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46243093373) passed. ESP-IDF build [46243007109](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46243007109) passed on source snapshot `adb42878ef23d58258e39c3c1ce0de1835ae5bd8` (compile/link only).

The generic SHA callback is now backed by `wfs1_espidf_sha256.cpp`, using mbedTLS 3's `mbedtls_sha256()` API. An initial use of `mbedtls_sha256_ret()` failed the ESP-IDF 5.3.2 build; the API was corrected and the subsequent build passed. `app_main` contains a SHA-256("abc") known-answer smoke test, but it is compile-verified only and has not been executed on the physical board.

Compile-time ESP32-C3 ABI assertions fix the maximum caller-owned scratch-array budget at 3,392 bytes (16 manifest asset records + 128 layout object records). This excludes the package input bytes, view descriptors and task stack. Target peak stack/heap/CPU measurements, coverage-guided fuzzing, BLE transfer gating, storage/apply integration and physical-board testing remain open. The orchestrator is not yet called by runtime code.


### 8.15. Streaming package source and end-to-end Verify

The contiguous `parse_package(data, length, ...)` / `verify_package(data, length, ...)` path is retained for memory-backed host/reference tests. It is not suitable for a maximum-size WFS package on ESP32-C3 because its `PackageView` points directly into the complete package buffer.

The new target-facing path is source-based:

1. `PackageSource` describes a 64-bit source length and an exact random-access `read_at` callback. `read_package_source()` performs overflow-safe bounds checks before dispatch.
2. `parse_package_source()` reads the fixed 64-byte header, streams payload SHA-256 using the bounded I/O scratch, and copies only manifest/layout JSON into caller-owned buffers. The asset region stays in the backing source.
3. `validate_manifest_stream()` hashes the layout and every asset by source offset. Asset offsets remain bounded by the validated asset section; no full bitmap is copied into RAM.
4. `verify_package_source()` runs envelope → manifest/assets → layout and publishes a view only after every stage succeeds.

The mbedTLS range adapter uses incremental SHA-256 updates and does not allocate a full-range buffer. The temporary boot smoke path includes both one-shot and one-byte-chunk SHA-256("abc") known-answer checks; this is compile-verified only until a board is available.

Caller-owned streaming workspace is bounded at 28,480 bytes on the ESP32-C3 ABI: manifest buffer 8,192, layout buffer 16,384, I/O scratch 512, and asset/object records 3,392. This excludes descriptors, task stack and backing package storage. A compile-time assertion in `app_main.cpp` prevents silent growth of this budget.

Host strict + ASan/UBSan run [46244319225](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46244319225) passed all existing suites plus streamed golden-package verification, workspace reuse, source-read failures, payload integrity failures, per-asset/layout hash mismatch cases and 768 deterministic mutations. ESP-IDF build [46244241620](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46244241620) passed for source snapshot `59dcc1a56f797c300db6f78826980541f519d4e3` (compile/link only).

**Status at the time of this historical streaming-verifier gate:** the LittleFS-backed adapter had not yet been added. Gate E.2 subsequently introduced a generic POSIX/VFS descriptor adapter, and Gate E.3 pinned LittleFS. Still outstanding are actual LittleFS mount/read tests, target execution of the SHA known-answer test, target stack/heap/CPU/read-latency measurements, BLE staging integration and apply/rollback. Do not connect Verify to the transfer state machine until the storage lifecycle and target resource measurements are accepted.


### 8.16. POSIX/VFS file-descriptor source adapter

Added `wfs1_posix_package_source.h/.cpp`. `init_posix_fd_package_source()` wraps an already-open regular file descriptor (including a future ESP-IDF LittleFS VFS descriptor) into `PackageSource`, with source length obtained by `fstat`. Reads use a loop around `pread`; partial reads are completed, `EINTR` is retried, and unexpected EOF is reported as failure. `pread` preserves the descriptor's shared file position.

The adapter does not own the descriptor. The context and fd must remain alive for the source lifetime. Concurrent readers may use the same descriptor because `pread` does not change its shared file position. The backing file must remain immutable; no writer may modify it while verification or returned views are active.

Host strict + ASan/UBSan run [46244718192](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46244718192) passed regular-file reads, exact tail reads, invalid arguments, truncated-file short reads, offset representability, and end-to-end streaming verification from a temporary file descriptor. ESP-IDF build [46244619863](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46244619863) passed with the adapter registered (compile/link only).

This proves the generic POSIX/VFS adapter compiles and works against host regular files. It does **not** prove actual LittleFS mount, flash read, power-loss behavior or target read latency. Those require a board and a mounted LittleFS volume.


Source lifetime rule: the backing bytes must remain immutable for the entire verification and while the returned `PackageVerifyView` is consumed. The verifier requires the backing file to remain immutable while verification runs and while returned views are consumed. `pread()` does not alter the shared file position, so concurrent positional readers are technically possible; however, the adapter provides no locking or snapshot isolation. The storage lifecycle must therefore enforce one owner and prohibit all mutation until the view is released.

### 8.17. LittleFS component selection and build integration

The current storage direction is **LittleFS for package/face files and NVS for small metadata**. The project now declares a direct, exact dependency on `joltwallet/littlefs: 1.23.3` in `main/idf_component.yml`, and `main/CMakeLists.txt` explicitly requires the `littlefs` component. `dependencies.lock` records LittleFS under direct dependencies; this avoids relying only on the copy that was previously pulled transitively by Arduino-ESP32.

The component uses ESP-IDF's POSIX/VFS interface, which matches `PosixFdPackageSource`; the component documentation describes the VFS layer as the intended usage path. ESP-IDF's filesystem guide describes LittleFS as a recommended general-purpose embedded filesystem with power-failure resilience, dynamic wear levelling and low RAM requirements. References: [ESP-IDF filesystem considerations](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32c3/api-guides/file-system-considerations.html), [joltwallet/littlefs 1.23.3](https://components.espressif.com/components/joltwallet/littlefs/versions/1.23.3/readme).

ESP-IDF 5.3.2 build [46245033985](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46245033985) passed with the LittleFS component compiled and linked. This is dependency/build evidence only.

No mount code, partition table, partition label or format operation is present yet. When mount code is added, `format_if_mount_failed` must remain false so a mount error cannot silently erase stored faces. The storage lifecycle must prevent every writer, truncate, rename or delete operation against the backing file from verification start until all returned views are released. Positional readers may coexist because `pread()` does not share the file offset, but the adapter itself provides no locking or snapshot isolation.

Partition sizing and actual LittleFS read/write behavior remain blocked until the physical flash capacity is confirmed with `esptool --chip esp32c3 -p PORT flash-id`. Do not infer actual flash capacity from the CI build's default partition table.


### 8.18. POSIX staging writer and transfer ACK semantics

Added `wfs1_posix_package_writer.h/.cpp`. The caller opens an empty writable regular VFS file and passes its descriptor to `init_posix_fd_package_writer()`. Chunks must be contiguous and are written with `pwrite`; partial writes are completed in a loop and `EINTR` is retried. Gaps, overlaps, zero-length chunks and data beyond the expected package size are rejected. A real write failure poisons the writer; the transfer must abort and discard staging rather than continue from an uncertain offset.

`finalize_posix_package_writer()` requires the expected byte count, calls `fsync`, and verifies the final file size with `fstat`. It deliberately does not close the descriptor; the caller must check `close()` and then reopen the file read-only before calling `verify_package_source()`.

**Current ACK contract:** a chunk ACK may be sent only after the writer reports `kOk`, i.e. the entire chunk was accepted by the VFS write path. We do not `fsync` each small chunk. Therefore the ACK is not a power-loss durability promise. The initial protocol does not resume transfers after reboot: an interrupted staging file is discarded and the active face remains untouched. The completed package must pass `fsync` before Verify. Durable resume would require persistent sequence checkpoints and a separate sync policy.

Host strict + ASan/UBSan run [46246004946](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46246004946) passed writer state/bounds/error cases and an end-to-end staged-file test: write a golden multi-image WFS package in simulated 216-byte chunks → fsync → close → reopen read-only → streaming Verify. ESP-IDF build [46245814209](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46245814209) passed with the writer and LittleFS dependency compiled/linked.

Still open: physical LittleFS write/fsync/close/read behavior, timing and flash wear, interrupted-transfer cleanup, inactive-slot commit/rename behavior, and BLE Stop-and-Wait integration. The runtime does not yet send ACKs or write staging files.


## 7. Rendering parity audit — 2026-11-29

This audit is separate from WFS package correctness. A valid WFS1 package does not prove that the firmware can render it or reproduce the Web preview.

### Web preview implementation observed

- `web/app.js:renderCanvas()` builds watch-face objects as DOM elements and applies CSS positioning, transforms, opacity, font and style properties.
- Analog clock and shape preview paths construct SVG.
- Wave preview uses Canvas 2D.
- Text relies on browser font/layout facilities; the preview is not currently rasterized by a shared deterministic engine.
- `buildWfsPackage()` serializes the declarative design into WFS1; it does not make the Web preview's browser rasterization rules portable to firmware.

### Firmware implementation observed

- `main/wfs/` contains WFS1 reader, JSON/manifest/layout validators, streaming package source/verify and SHA adapter.
- `main/storage/` contains LittleFS, metadata and face staging components.
- Current `main/CMakeLists.txt` registers these components but no scene renderer, design-to-render adapter or GC9A01 display drawing component.
- No shared font reader or Web/native golden-framebuffer test suite was found.

### Status correction

WFS v1 package parsing and semantic validation are implemented to the recorded gates. Rendering the validated layout is **NOT IMPLEMENTED**. BLE transfer/apply and hardware rendering remain separate pending integration tasks. Do not describe the package pipeline as end-to-end watch-face synchronization.

The visual parity requirement, preferred shared C/C++ core prototype, fallback conformance approach, test strategy and revised gates are defined in `docs/handbook/RENDERING.md`.


## 8.19. Latest lifetime, adversarial-header and staging test reconciliation — 2026-11-29

The current source baseline is 019d8d2cadfa19c3839cb7b5352a64a098d4bdb9. This section records the latest additions after the earlier Gate E notes above.

- PackageVerifyView documentation now states the non-owning lifetime contract for contiguous and streaming paths: original package bytes or source context/backing descriptor, manifest/layout scratch buffers and asset/object arrays must remain alive and immutable until every returned view is released. Reusing a workspace or closing/destroying the backing source invalidates the corresponding view.
- FacePackageStager's verification callback is synchronous. It must consume PackageSource and any derived views before returning and must not retain pointers or workspace-backed views beyond the callback.
- The package-verify suite now mutates a valid golden package header to asset_count = 65,535 while keeping the manifest asset list and asset-data region empty. It recomputes package integrity fields so both contiguous and streaming verification reach semantic validation, then assert fail-closed rejection as an asset-count mismatch with cleared output.
- A lifetime-scope test consumes the returned manifest/layout/asset/object views and reads from the source while all owners are still alive. It deliberately does not dereference a freed buffer: doing so would be undefined behavior rather than a valid passing test.
- Firmware host strict + ASan/UBSan passed for these tests and the complete host suite on 019d8d2 (run [46283322347](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46283322347)).
- FacePackageStager strict host + ASan/UBSan passed on 019d8d2 (run [46283322346](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46283322346)). The host test had a compile-time type mismatch because read_package_source returns PackageSourceError rather than bool; the test now compares explicitly with PackageSourceError::kOk.
- ESP-IDF 5.3.2 compile/link with the updated public lifetime comments passed on commit 700e59c (run [46283005704](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46283005704)); the later 019d8d2 change is test-only.
- LittleFS adapter-level mount registration failure is covered by littlefs_volume_test.cpp, including no ownership claim and no auto-format/grow flags. This is not an application-level fallback test: app_main does not mount LittleFS, and there is no boot coordinator or fallback renderer yet.
- The 28,480-byte streaming scratch budget is compile-time sizeof-derived under the asserted 32-bit ESP32-C3 ABI. It is not a measured runtime heap or stack peak. Target resource measurements remain BLOCKED.
