# WFS v1 manifest parser decision

Status: DECISION FOR PROTOTYPE — not yet implemented or measured on ESP32-C3.
Date: 2026-11-29

## Decision

Prototype a small, allocation-free, forward-only JSON reader dedicated to the WFS1 manifest. Do not use a general-purpose DOM as the first firmware implementation.

The reader will consume the manifest byte span already exposed by `PackageView`. It will use a caller-owned bounded scratch buffer (no hidden heap allocation), a fixed maximum nesting depth, and a forward cursor. It will not copy the manifest or build a tree. It will extract only fields needed for package validation and skip unrelated JSON values safely.

This is a prototype choice, not a claim that a custom parser is automatically safer. It must be tested against malformed JSON, escaped strings, nesting limits, truncation and token/resource exhaustion. If complexity or correctness becomes poor, reconsider a maintained parser with an explicit memory cap and measured heap impact.

## Why not immediately use ArduinoJson 7

ArduinoJson 7 is already in the historical toolchain, but its v7 `JsonDocument` is dynamically allocated. Parsing a manifest creates a document whose memory use depends on input structure and string storage. A manifest-size cap and nesting limit would help, but they do not by themselves establish an exact upper bound on allocations without measuring the pinned version and representative worst-case inputs. The current Phase 0 requirement is to make allocation behavior explicit before committing scarce ESP32-C3 heap.

No conclusion is made here about ArduinoJson correctness or quality; it remains a fallback candidate for a measured prototype.

## Initial bounded-parser constraints

- Input is a non-owning byte span; never assume NUL termination.
- Reject invalid UTF-8, invalid JSON grammar, duplicate required keys, malformed escapes, trailing non-whitespace bytes and nesting beyond the configured limit.
- No recursion proportional to input; nesting depth is fixed and checked.
- No heap allocation; caller supplies scratch storage and the API reports insufficient scratch capacity explicitly.
- Parse top-level manifest fields and each asset record incrementally; do not store a token for every JSON value.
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
