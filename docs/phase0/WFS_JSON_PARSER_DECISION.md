# WFS v1 manifest parser decision

Status: Gate A and Gate B implemented; Gate C boundary/adversarial host tests and ASan/UBSan pass; target runtime memory/performance remains unmeasured.
Date: 2026-11-29

## Decision

Prototype a small, allocation-free, forward-only JSON reader dedicated to the WFS1 manifest. Do not use a general-purpose DOM as the first firmware implementation.

The reader will consume the manifest byte span already exposed by `PackageView`. It will use a caller-owned bounded scratch buffer (no hidden heap allocation), a fixed maximum nesting depth, and a forward cursor. It will not copy the manifest or build a tree. It extracts only fields needed for package validation. The frozen v1 manifest is closed to unknown fields, so unrecognized root/asset properties are rejected rather than silently skipped.

This is a prototype choice, not a claim that a custom parser is automatically safer. It must be tested against malformed JSON, escaped strings, nesting limits, truncation and token/resource exhaustion. If complexity or correctness becomes poor, reconsider a maintained parser with an explicit memory cap and measured heap impact.

## Why not immediately use ArduinoJson 7

ArduinoJson 7 is already in the historical toolchain, but its v7 `JsonDocument` is dynamically allocated. Parsing a manifest creates a document whose memory use depends on input structure and string storage. A manifest-size cap and nesting limit would help, but they do not by themselves establish an exact upper bound on allocations without measuring the pinned version and representative worst-case inputs. The current Phase 0 requirement is to make allocation behavior explicit before committing scarce ESP32-C3 heap.

No conclusion is made here about ArduinoJson correctness or quality; it remains a fallback candidate for a measured prototype.

## Initial bounded-parser constraints

- Input is a non-owning byte span; never assume NUL termination.
- Reject invalid UTF-8, invalid JSON grammar, malformed escapes, trailing non-whitespace bytes and nesting beyond the configured limit. Duplicate required contract keys are rejected by the manifest-specific semantic parser (Gate B), because duplicate object names are syntactically valid JSON.
- No recursion proportional to input; nesting depth is fixed and checked.
- No heap allocation; caller supplies scratch storage and the API reports insufficient scratch capacity explicitly.
- Parse top-level manifest fields and each asset record incrementally; do not store a token for every JSON value. Reject unknown manifest/asset fields because the current v1 contract is closed.
- Compare hashes as exactly 64 hexadecimal characters, case-insensitively if the wire contract permits; otherwise freeze lowercase only after confirming exporter output.
- Verify layout SHA-256 and each asset SHA-256 using the same injected hash callback model as the envelope reader.
- Validate asset IDs are unique, encodings/media types are exactly those emitted by the exporter, dimensions are nonzero and within negotiated bitmap bounds, and `byteLength == width * height * 2` using overflow-safe arithmetic.
- Offsets are relative to the concatenated asset-data region. Validate every range against its length and reject overlap. The current exporter emits a contiguous sequence; confirm whether strict contiguity is part of the frozen contract before enforcing it.
- Require manifest asset count to equal the WFS1 header count. Permit multiple layout objects to reference one asset record (deduplication); do not mistake repeated references for duplicate asset records.
- Do not parse or apply layout object semantics in this parser step.

## Required host tests before integration

1. All three exporter-generated golden packages.
2. Valid JSON whitespace and escaped string values.
3. Missing/duplicate required keys, wrong types, unknown encoding/media type.
4. Bad hash length/hex, wrong layout digest and wrong per-asset digest.
5. Duplicate asset IDs, zero dimensions, dimension overflow and byte-length mismatch.
6. Offset outside asset region, overlapping ranges, and header/manifest asset-count mismatch.
7. Truncated JSON, invalid escape, invalid UTF-8, trailing garbage and excessive nesting.
8. Scratch buffer too small; verify clean error and no partial output view.
9. Legitimate multiple layout references to the same asset ID.

## Acceptance gate

Host tests pass with strict compiler warnings; ESP-IDF build passes; no heap allocation is introduced by the manifest parser; stack/scratch size is documented; output structures remain empty on failure. Physical heap/stack measurements remain BLOCKED until the actual ESP32-C3 is available.


## Gate A — JSON syntax validator implementation — 2026-11-29

Status: **IMPLEMENTED / HOST TEST PASS / GOLDEN-PACKAGE INTEGRATION PASS / ESP-IDF BUILD PASS**.

Files:
- `main/wfs/wfs1_json_validator.h`
- `main/wfs/wfs1_json_validator.cpp`
- `tests/firmware/wfs1_json_validator_test.cpp`

Implementation properties:
- Accepts a pointer + explicit byte length; no NUL termination assumption.
- No heap allocation, token array, DOM or input copy.
- Recursive descent is bounded by `kJsonMaximumNestingDepth = 8`; deeper input fails with `kNestingTooDeep`.
- Validates JSON object/array/string/literal/number grammar and trailing whitespace only.
- Validates raw UTF-8 (rejects overlong sequences, invalid continuations, surrogate encodings and code points above U+10FFFF).
- Validates JSON escapes and Unicode surrogate pairing.
- Returns a specific error enum and byte offset.
- Duplicate object keys are intentionally not rejected by the generic syntax layer; Gate B must reject duplicate WFS contract keys after decoding key escapes, so equivalent spellings cannot bypass duplicate detection.

Initial host CI:
- Run [46223301344](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46223301344) passed the syntax validator tests with C++17 and `-Wall -Wextra -Werror -pedantic`.
- Tests cover valid JSON, malformed grammar, invalid UTF-8, invalid escapes, unpaired surrogates, number grammar, trailing data and nesting boundary.
- Follow-up host run [46223361245](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46223361245) passed syntax validation of all three golden manifest spans. ESP-IDF build run [46223298365](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46223298365) also passed after the validator was added to the firmware component. These are host/build results only; no physical-board runtime or memory measurement has been performed.

Not implemented by Gate A:
- No manifest field extraction or semantic validation.
- No duplicate-key policy for WFS fields yet.
- No layout/asset hash verification.
- No asset table/range/overlap/count validation.
- No ESP32 runtime stack/CPU measurement.



## Gate B — manifest semantic validator implementation — 2026-11-29

Status: **IMPLEMENTED / HOST TEST PASS / ESP-IDF BUILD PASS / RUNTIME INTEGRATION PENDING**.

Implementation:
- `main/wfs/wfs1_manifest_validator.h/.cpp` exposes `validate_manifest(PackageView, limits, sha256 callback, workspace, output)`.
- It first applies Gate A JSON syntax validation, then parses only the WFS1 manifest contract. It does not build a DOM, token list, copy the manifest or allocate heap memory.
- The eight root fields and eight asset-record fields are mandatory and exact. Unknown fields and duplicate fields are rejected. Key comparison decodes ASCII JSON escapes, so e.g. escaped spellings of `designId` or `width` are still recognized as the same contract key.
- Supported `requiredCapabilities` are the nine values currently emitted by the frontend exporter. Duplicate and unknown values are rejected. The presence of image assets must agree with the `image.rgb565` capability.
- The active profile is checked against `ManifestLimits.expected_profile_id`. The parsed `requiredCapabilities` are exposed as a public `ManifestCapability` bitset so later layout validation can compare the advertised requirements without duplicating numeric bit assignments. Asset limits, maximum bitmap dimensions, manifest bytes and layout bytes are configurable; defaults are 16 assets, 240×240, 8,192 manifest bytes and 16,384 layout bytes.
- Asset IDs are decoded into caller-owned records, restricted to 1–64 ASCII letters/digits/underscore/hyphen and checked for duplicates. Asset media type and encoding are restricted to `image/rgb565` and `rgb565le`.
- Width/height are positive and bounded; `byteLength` must equal `width × height × 2`. Numeric parsing uses pre-multiply overflow checks against uint32.
- Layout and per-asset SHA-256 digests are verified through the injected callback. The header asset count must match the manifest count.
- The current exporter constructs each asset offset from a running `assetOffset`, then increments it by the exact emitted byte length. Gate B therefore enforces offset 0 followed by contiguous, non-overlapping asset ranges in manifest order, with no unreferenced trailing asset bytes.
- `ManifestWorkspace` contains a caller-supplied pointer and capacity for `ManifestAssetView` records. It does not allocate internally. Keep the records in static storage or an appropriately sized transfer-owner object rather than a small task stack. The exact ESP32-C3 stack/heap cost has not yet been measured.
- On failure, `ManifestView` is cleared; callers must not consume any output unless the result is `kOk`.

Host verification: run [46232466217](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46232466217) passed the envelope reader, semantic manifest validator and JSON syntax suites with C++17 `-Wall -Wextra -Werror -pedantic`. ESP-IDF build run [46232233451](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46232233451) passed with the new source compiled into the firmware component.

Remaining boundary:
- This validator does not parse the layout JSON's object/property schema, resolve each image object's `assetId`, reject unused asset records, or compare all `requiredCapabilities` with actual layout object types. Those checks belong to the next layout-validation gate.
- The SHA callback used in host tests is OpenSSL EVP. Firmware mbedTLS integration is not yet connected.
- No BLE transfer, storage, apply/rollback, runtime memory measurement or physical-board test is claimed.


## Gate C — manifest validator boundary and adversarial tests — 2026-11-29

Status: **C1 HOST PASS / C2 HOST SANITIZER PASS / C3 TARGET RESOURCE MEASUREMENTS BLOCKED**.

The manifest test suite now checks:
- Manifest size exactly 8,192 bytes (accepted) and 8,193 bytes (rejected).
- Asset count 16 with exact 16-record scratch, 16 with only 15 records, and 17 assets against the protocol maximum.
- Design ID and asset ID lengths at 64/65 characters.
- Name length at 80/81 Unicode code points, including an escaped surrogate-pair emoji at the boundary.
- 100 repeated failure→success cycles with the same workspace. A bad asset hash must clear the output view and scratch record; a subsequent valid package must succeed.
- Every non-empty truncated prefix of a valid manifest must fail JSON syntax validation.

CI:
- Combined strict host + AddressSanitizer + UndefinedBehaviorSanitizer run [46235252396](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46235252396) passed on commit `3e68eb285129509dcf361d289c0cfae53be22beb`.
- Sanitizer flags: `-fsanitize=address,undefined -fno-omit-frame-pointer`; runtime options enable leak detection, strict string checks and halt-on-UB.
- This is host evidence only. It does not establish ESP32-C3 stack usage, heap headroom, execution time or mbedTLS callback cost.

Remaining Gate C work:
- Measure stack high-water, free/largest heap before and after validation, and worst-case CPU time on the actual ESP32-C3.
- Repeat measurements with the maximum supported manifest and 16 assets, using the intended caller-owned workspace placement.
- Layout validation needs its own bounded/adversarial test suite before the full package verification path can be integrated.

## Gate D — bounded layout structural validator — 2026-11-29

The first layout structural pass is implemented in `main/wfs/wfs1_layout_validator.h/.cpp`.

- It reuses Gate A's fixed-depth JSON syntax validator and performs forward-only semantic extraction; it does not build a DOM, token array or full object copies.
- `LayoutWorkspace` is caller-owned. Each `LayoutObjectView` stores offsets into the package layout bytes, type code and resolved manifest asset index. Both workspace and package bytes must outlive `LayoutView`.
- It enforces root/canvas contract, manifest identity match, supported top-level types, object count, unique IDs, required transforms, selected type-specific requirements, image-reference resolution, deduplicated references, no unused asset records and exact capability parity.
- The current host suite covers normal cases, malformed structures, object limits, reference errors and sanitizer execution. Run [46237199584](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46237199584) passed strict C++17 tests and AddressSanitizer/UndefinedBehaviorSanitizer. ESP-IDF build run [46237199504](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46237199504) also passed with this source compiled into the firmware component.

This is not yet the final firmware layout contract. Nested style/text/hand/render-hint/wave fields and the complete frontend compatibility numeric/string rules remain unvalidated. Do not connect this validator to BLE apply or storage until that nested-property gate and the package-level orchestration function are complete. ESP-IDF build passed on run [46237199504](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46237199504); target stack/heap/CPU measurements remain blocked without the board.

ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 build with `wfs1_layout_validator.cpp` passed on run [46237199504](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46237199504), source snapshot `e2b3228b0aca2359d044da9decc778c7ec918982`. This verifies compile/link only, not runtime stack, heap or CPU cost.
