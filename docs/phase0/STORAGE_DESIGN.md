# Storage design — WFS package staging and face slots

Status: **LITTLEFS MOUNT ADAPTER + METADATA CODEC + TWO-COPY STORE + NVS BACKEND/SESSION + READ-ONLY BOOT LOAD + FACE PACKAGE STAGING SLICE IMPLEMENTED / HOST STRICT + ASan/UBSan PASS / ESP-IDF 5.3.2 BUILD PASS / METADATA-COUPLED APPLY + PARTITION + TARGET RUNTIME BLOCKED**

Repository: `Quan285001/esp32_c3_very_simple_smart_watch.`  
Branch: `firmware/phase0-foundation`  
Scope: local storage for WFS1 packages and active watch-face selection on ESP32-C3.

This document defines the storage implementation boundary. The LittleFS mount adapter now has strict host + ASan/UBSan ownership tests, but it has not mounted a physical partition. No partition has been sized and no power-loss behavior has been proven.

## Security scope

The active-face metadata is operational state, not a secret. The current personal-device baseline does not require NVS Encryption or a separate key-management path for this record. Keep the canonical record CRC for accidental-corruption detection and validate it on every read. CRC is not authentication. The metadata store must still use two-copy update/recovery logic so an interrupted write does not discard the last known-good selection.

Do not add credentials or private keys to this record. Any future feature that introduces secrets must trigger a separate storage/security review. See `docs/security/SECURITY_DESIGN.md` for the project-wide lightweight security policy.

## 2A. Two-copy active-face metadata store — host-tested state machine

The portable state machine is implemented in `main/storage/active_face_metadata_store.h/.cpp`. Its backend interface maps copy indexes 0 and 1 to two independent persistent keys. The ESP-IDF adapter is implemented in `main/storage/nvs_active_face_metadata_backend.h/.cpp`. Its strict host and ASan/UBSan tests passed in [run 46269615876](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46269615876); the ESP-IDF 5.3.2 compile/link build passed in [run 46269606456](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46269606456). This is not hardware runtime or power-loss evidence.

- Both keys missing means an empty store. A backend read error is never treated as a missing key.
- Existing records are decoded independently. One valid copy is usable even if the other is missing or corrupt.
- If both are valid, wrap-safe generation comparison selects the newer record. Equal but different records and half-range ambiguity are rejected.
- The first record uses generation 0. Each later save must use exactly current generation + 1, including uint32 wrap.
- Save targets the other copy, calls backend commit, then reads back and decodes the exact-size record before returning success.
- The selected current copy is never the write target. A write/commit/readback error is reported; the caller must not report the face change as complete.
- Calls must be serialized by the future storage owner. The backend is caller-owned and must already be initialized.

The host fake backend models writes as pending until commit and tests empty initialization, alternating copies, recovery from one invalid copy, both-invalid handling, backend read/write/commit failures, readback corruption and generation wrap. This is a portable state-machine test, not evidence of NVS power-loss guarantees.

The NVS adapter must use a dedicated namespace and two short keys, must not initialize or erase the global NVS partition itself, and must preserve the distinction between `ESP_ERR_NVS_NOT_FOUND` and actual read errors. Use `nvs_set_blob()`, `nvs_commit()`, and read-back verification. Espressif documents that set operations are not guaranteed persistent until commit; a successful commit is the required success boundary. No two-key atomicity guarantee is assumed. See the ESP-IDF 5.3.2 NVS API reference: https://docs.espressif.com/projects/esp-idf/en/v5.3.2/esp32/api-reference/storage/nvs_flash.html.

## 2B. ESP-IDF NVS metadata backend

Added `main/storage/nvs_active_face_metadata_backend.h/.cpp` and registered it with the firmware component.

- The adapter maps copy 0 and copy 1 to independent NVS keys `face0` and `face1` in the dedicated `watch_face` namespace. Both names fit the ESP-IDF NVS name limits.
- The application remains responsible for `nvs_flash_init()`, handling initialization errors, opening the namespace with `nvs_open(..., NVS_READWRITE, ...)`, and closing the handle. The adapter neither initializes nor erases NVS and does not own the handle.
- `read_blob()` first calls `nvs_get_blob()` with a null output to obtain the required length. If the value is larger than the caller's buffer, it reports the actual length without copying. `ESP_ERR_NVS_NOT_FOUND` is the only result mapped to a missing key; all other NVS errors remain backend errors.
- `write_blob()` accepts only the canonical 308-byte metadata record and calls `nvs_set_blob()`. `commit()` calls `nvs_commit()`. The two-copy store then performs its existing read-back and decode verification.
- A write or commit error poisons that adapter instance. The owner must close the handle, reopen the namespace, and construct a fresh backend/store before retrying. This is deliberately conservative: an NVS error is not treated as proof that no update reached flash. The fresh handle lets recovery inspect the actual records.
- The adapter does not claim that two NVS keys are updated atomically. The safety property is that the state machine writes the non-selected copy and preserves the previously selected record as the recovery source.
- Host tests use a small NVS API stub to exercise key separation, missing-key mapping, exact read-back, oversized values, error propagation and uncertain commit recovery. The integration test also runs the real two-copy store state machine through the NVS adapter: first save, alternating copy, corrupt-newest fallback, and reopen/recovery after a commit error. Strict host + ASan/UBSan passed in [run 46269967377](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46269967377). These tests do not emulate flash wear, NVS page reclaim or power-cut behavior.

The API contract is pinned to ESP-IDF 5.3.2: `nvs_get_blob()` supports a null output for size discovery; `nvs_set_blob()` changes are not guaranteed persistent until `nvs_commit()`. See the [ESP-IDF 5.3.2 ESP32-C3 NVS API reference](https://docs.espressif.com/projects/esp-idf/en/v5.3.2/esp32c3/api-reference/storage/nvs_flash.html).

## 2C. NVS metadata session and handle lifecycle

Added `main/storage/nvs_metadata_session.h/.cpp` as the application-facing owner for the NVS namespace handle.

- `begin()` calls `nvs_flash_init()` once per session object, then opens the dedicated `watch_face` namespace in read/write mode.
- `ESP_ERR_NVS_NO_FREE_PAGES` and `ESP_ERR_NVS_NEW_VERSION_FOUND` are surfaced as `kRecoveryRequired`. The module never calls `nvs_flash_erase()` or formats NVS automatically.
- If global initialization fails, the same session object does not silently retry it. If namespace opening fails after successful global initialization, a later `begin()` can retry only the namespace open.
- `load()` and `save()` construct the portable two-copy store over the owned NVS handle. Calls must be serialized.
- If a write/commit error poisons the backend, the session closes and reopens the namespace before returning. The original store error is still returned; the caller must not treat the requested update as successful. A later load can inspect whichever record actually survived.
- `end()` closes only the namespace handle; it does not deinitialize or erase global NVS. The destructor closes an open handle.
- The session is now called from `app_main()` after Arduino initialization for a read-only boot load. It logs an empty store, the selected metadata record, or a clear recovery/error status; it does not create or save metadata. The generated CI partition table currently shows the ESP-IDF default NVS partition (24 KiB) and factory app partition (1 MiB); these are build defaults, not a final flash/partition decision. The user must run `esptool --chip esp32c3 -p PORT flash-id` before finalizing flash/partition sizing. Actual flash persistence and hardware boot behavior remain unverified.

Strict host and ASan/UBSan tests cover no-auto-erase recovery statuses, one-time global initialization, retrying a failed namespace open, empty load, alternating saves, readback selection, commit failure followed by handle reopen, and reading the persisted winner. Host strict + ASan/UBSan passed in [run 46271967156](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46271967156). A follow-up test explicitly verifies that both no-free-pages and new-version-found recovery statuses do not call `nvs_flash_erase()`; strict + ASan/UBSan passed in [run 46272907094](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46272907094). ESP-IDF 5.3.2 compile/link passed in [run 46271821872](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46271821872), and boot integration passed in [run 46272961497](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46272961497).

## 2D. LittleFS VFS compatibility audit for WFS package I/O

The existing `PosixFdPackageSource` and `PosixFdPackageWriter` do not need a second LittleFS-specific copy if they are given file descriptors opened under the LittleFS VFS mount.

The resolved firmware dependency lock from ESP-IDF build [46272961497](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46272961497) confirms `joltwallet/littlefs 1.23.3` for target `esp32c3`. Its VFS implementation at upstream commit [295d659](https://github.com/joltwallet/esp_littlefs/commit/295d6591e5bec11d6dce282ab53b476ba37262e1) registers:
- `pread_p` and `pwrite_p`, which preserve the file's shared cursor while LittleFS serializes the operation internally;
- `fsync_p`, which calls the LittleFS file-sync operation;
- `fcntl_p`, including `F_GETFL` for access-mode inspection;
- `fstat_p`, unless `CONFIG_LITTLEFS_USE_ONLY_HASH` is enabled.

The component's Kconfig defaults `CONFIG_LITTLEFS_USE_ONLY_HASH` to `n`. Keep that option disabled because the current package reader/writer validates regular files and final file size using `fstat()`. If a future config enables hash-only file descriptors, the VFS file adapter must be revisited rather than silently assuming `fstat()` still works.

This audit is source-level compatibility evidence, not runtime testing. The existing host tests exercise the POSIX writer/source against host files; they do not prove LittleFS flash behavior. The next storage slice can therefore use the existing bounded reader/writer with LittleFS VFS descriptors, avoiding a duplicate I/O implementation.

## 1. Decisions already supported by the repository

- `joltwallet/littlefs: 1.23.3` is a direct ESP-IDF component dependency and is linked by the firmware component.
- Small persistent selection metadata is intended for NVS; package and face files are intended for LittleFS.
- `PackageSource` and the POSIX/VFS reader provide bounded positional reads through `pread()`.
- `PosixFdPackageWriter` provides sequential bounded writes through `pwrite()`, checks the expected final length, calls `fsync()`, and verifies file size.
- The writer rejects `O_APPEND` descriptors. Its descriptor is caller-owned. The LittleFS volume adapter also has host tests for invalid arguments, external-mount ownership, failed registration, idempotent same-path mount, conflicting mount rejection, no-auto-format/no-grow flags, volume-info outputs and unmount ownership. Strict host + ASan/UBSan passed in [run 46273339955](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46273339955). This tests the adapter's decisions through a stub, not a real LittleFS mount.
- The storage layer must keep a verified package file immutable while a `PackageVerifyView` or any non-owning view into its bytes is in use.
- Mount failure must not trigger automatic formatting. Use `format_if_mount_failed=false`.

These are source/build-level facts. Actual LittleFS behavior on the ESP32-C3 remains unverified.

## 1.1 Mount adapter implementation (first storage code slice)

Added `main/storage/littlefs_volume.h/.cpp` and registered the source in `main/CMakeLists.txt`.

- `mount_littlefs_volume(label, base_path)` validates bounded, non-empty configuration strings and requires an absolute VFS mount path.
- It refuses to take ownership of a partition that is already mounted outside this module.
- The `esp_vfs_littlefs_conf_t` is zero-initialized and explicitly sets `format_if_mount_failed=false`, `read_only=false`, `dont_mount=false`, and `grow_on_mount=false`.
- Repeated mount requests for the same partition are idempotent only while the module still sees that partition mounted. A different partition request is rejected.
- Unmount is allowed only for the partition mounted through this module.
- Filesystem info outputs are cleared before querying; the query is rejected unless this module owns a live mount.

This is only a mount lifecycle wrapper. No partition label, partition table, boot integration, staging path, file recovery or automatic formatting is added. The module's state is intended for serialized startup/storage-manager calls; concurrent calls are not yet synchronized. CI build and target runtime remain pending.


## 1.2 Active-face metadata record codec

Added `main/storage/active_face_metadata.h/.cpp` with a fixed, versioned 308-byte encoding. The in-memory C++ structure is never written directly to NVS.

| Byte range | Size | Field |
|---|---:|---|
| 0–3 | 4 | Magic `WFM1` |
| 4–5 | 2 | Format version, little-endian (currently 1) |
| 6–7 | 2 | Encoded record size, little-endian (308) |
| 8–11 | 4 | Generation counter, little-endian |
| 12 | 1 | Active slot: 0 = A, 1 = B |
| 13 | 1 | Reserved, must be zero |
| 14–15 | 2 | UTF-8 design-ID byte length, little-endian |
| 16–271 | 256 | Design ID bytes, zero-padded |
| 272–303 | 32 | Verified WFS package SHA-256 |
| 304–307 | 4 | CRC-32/IEEE over bytes 0–303 |

- Design IDs are stored as decoded UTF-8 bytes. The 256-byte limit covers up to 64 Unicode code points at four bytes each, matching the manifest validator's 64-code-point limit.
- The decoder requires the exact record length, known magic/version, valid slot, zero reserved/padding bytes, valid UTF-8, and matching CRC. Its output is cleared on failure.
- Generation ordering uses 32-bit serial-number arithmetic. A counter wrapping from `0xffffffff` to `0` is handled; a difference of exactly `0x80000000` is ambiguous and rejected.
- Two records with the same generation are accepted only if all logical fields match. Conflicting equal-generation records are rejected instead of guessing.
- CRC detects accidental corruption; it is not authentication. Package authenticity/integrity remains the responsibility of the WFS package verification path.
- Host strict and ASan/UBSan tests pass in [run 46266751543](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46266751543). The ESP-IDF 5.3.2 build including this codec and the LittleFS mount adapter passes in [run 46266494853](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46266494853) (compile/link only). This slice implements only the portable record codec and selection helper. It does **not** write NVS, create two NVS keys, decide commit order, select a valid face file, or prove power-loss recovery. Those require a separate persistence adapter and fault-injection tests.

## 2. Required invariants

1. Never write, truncate, rename over, or delete the currently active face file during an update.
2. Receive into a temporary file that belongs to the inactive slot.
3. ACK a chunk only after the complete chunk write returns success. This ACK means accepted by the VFS write path, not guaranteed durable against immediate power loss.
4. Do not consider a package complete until the expected byte count is written, `fsync()` succeeds, the descriptor is closed successfully, and the file is reopened read-only.
5. Run streaming Package Verify against the reopened, immutable file.
6. Do not change active-slot metadata until the inactive slot file has been fully verified.
7. If any step fails, keep the old active slot selected. The incomplete temporary file may be removed on the next boot.
8. The first implementation is **not resumable**. On reboot, an incomplete transfer is discarded; sequence checkpoints are not persisted.
9. If metadata or the selected face cannot be trusted at boot, use the built-in fallback face, which must not depend on LittleFS.

## 3. File layout proposal

The logical layout is:

```text
/wfs/
  /faces/
    A.wfs
    B.wfs
    A.part
    B.part
```

Only one update is active at a time. The `.part` file for the inactive slot is the receive target. This avoids a second full package copy and keeps the active slot untouched.

The exact mount point, partition label, partition size, and whether directory creation is required depend on the selected LittleFS configuration. Do not commit a partition table until physical flash capacity is read with:

```sh
esptool --chip esp32c3 -p PORT flash-id
```

The above names are logical path proposals, not paths already created by firmware.

## 4. Transaction state machine

```text
UNMOUNTED
  -> MOUNTED
  -> STAGING_OPEN
  -> RECEIVING
  -> FILE_FINALIZED
  -> FILE_CLOSED
  -> REOPENED_READ_ONLY
  -> PACKAGE_VERIFIED
  -> INACTIVE_SLOT_PUBLISHED
  -> ACTIVE_METADATA_COMMITTED
  -> COMPLETE
```

Failure before `ACTIVE_METADATA_COMMITTED` must leave the previous active-slot record unchanged.

### Receive and verify

1. Determine the inactive slot from validated active metadata.
2. Open only that slot's `.part` file with create/truncate/write flags. Never open the active slot's file for writing.
3. Initialize `PosixFdPackageWriter` with the expected package length from the validated transfer session.
4. Write contiguous chunks. Any writer error aborts the session; do not continue using a poisoned writer.
5. Finalize with `fsync()`; then close and check the close result.
6. Reopen the `.part` file read-only and create a `PackageSource` from its descriptor.
7. Run `verify_package_source()`. Keep the file immutable and the descriptor alive for the full lifetime of the returned view.
8. Release all views and close the read descriptor before any rename/removal operation.

### Publish inactive slot

The preferred low-write path is to publish the verified `.part` file as the inactive slot file without copying its contents. A same-filesystem rename is a candidate, **not yet an accepted guarantee**.

Before implementing publication, verify the selected LittleFS component's rename/replace semantics and add fault-injection tests. If safe replacement cannot be demonstrated, use a conservative two-file protocol that never touches the active slot and whose recovery rules are tested. Do not assume POSIX rename semantics imply power-fail atomicity on the target filesystem.

### Commit active metadata

Metadata should identify at least:
- record format version;
- monotonically increasing generation;
- active slot identifier;
- package/design identifier;
- verified package digest;
- record integrity check (CRC).

Use two independently validated metadata records or another explicitly documented crash-consistent scheme. On boot, reject malformed records and select the newest valid record using a wrap-safe generation comparison. The exact NVS key layout and commit behavior must be tested before implementation is marked complete.

After writing the new metadata record, read it back and validate it. Only then report the update complete. The previous valid metadata record must remain available as recovery history.

## 5. Boot recovery policy

1. Attempt to mount the existing filesystem with auto-format disabled.
2. If mount fails, do not format. Continue with the built-in fallback face and report storage unavailable.
3. Remove stale `.part` files only after confirming that neither is referenced by valid active metadata.
4. Read and validate metadata records.
5. Validate the referenced face file before exposing it to the renderer.
6. If the newest metadata points to a missing or invalid face, try the previous valid metadata record.
7. If no record references a valid face, use the built-in fallback face.
8. Never infer that the highest-numbered slot is the active slot.

## 6. Required tests before BLE integration

### Host tests with a fake filesystem/metadata backend

- create staging for inactive slot only;
- reject attempt to stage into active slot;
- sequential chunk writes and wrong offsets;
- short write, `EINTR`, `fsync`, close, reopen and read failures;
- truncated/corrupt package rejected by Verify;
- stale `.part` cleanup;
- metadata record CRC/version/generation validation;
- interrupted metadata update leaves an older valid record;
- power-cut simulation after every transaction transition;
- rollback to prior valid face when the new slot is invalid;
- both metadata records invalid selects built-in fallback;
- no test path silently formats or overwrites active data.

### ESP32-C3 tests (blocked until hardware is available)

- mount existing LittleFS with formatting disabled;
- create/write/fsync/close/reopen/read a golden WFS package;
- confirm `pread()` behavior through LittleFS VFS;
- verify same-filesystem rename behavior and interrupted rename recovery;
- test NVS metadata update/readback across repeated power cuts;
- measure write/read latency, peak heap, largest free block and flash wear proxy;
- test filesystem-full and mount-corruption handling.

## 7. Explicit non-goals for the first storage milestone

- resumable BLE transfers;
- multiple simultaneous staging sessions;
- cloud synchronization;
- copying every package into a second full-size slot;
- automatic filesystem formatting after mount failure;
- committing partition sizes based on assumed flash capacity.

## 8. Exit criteria

Storage lifecycle is ready for BLE integration only when:
- host tests cover every state transition and failure branch;
- strict compiler and ASan/UBSan tests pass;
- ESP-IDF build passes;
- the active face is never modified during staging;
- metadata recovery and fallback behavior are deterministic;
- LittleFS mount/read/write/fsync/close/rename behavior has been validated on the actual ESP32-C3;
- ACK semantics are documented and tested;
- no claim of power-loss safety exceeds the fault-injection evidence.

Until those criteria are met, storage is **DESIGN BASELINE**, not completed firmware functionality.


## 2E. Inactive-slot staging and verified publication — first implementation slice

Added `main/storage/face_package_stager.h/.cpp`.

- `resolve_face_slot_paths()` maps the mount path to fixed `A.wfs`, `B.wfs`, `A.part`, and `B.part` paths. With no active metadata, the first install targets A. Otherwise it always targets the slot opposite the active slot.
- `FacePackageStager::begin()` removes only a stale temporary file for the chosen inactive slot, opens a fresh empty staging file and initializes the existing bounded `PosixFdPackageWriter`.
- `write_chunk()` delegates to the existing sequential `pwrite()` writer. The caller must ACK a transfer chunk only after this method returns success.
- `verify_and_publish()` finalizes (including `fsync()` and exact-size check), closes the writer, reopens the temporary file read-only, creates a `PackageSource`, and calls a supplied verification callback. It publishes by removing the previous inactive-slot file and renaming `.part` to `.wfs` only after verification succeeds.
- Verification failure removes the temporary file and leaves both the active file and any previous inactive file untouched. Abort removes only the temporary file.
- The staging helper does **not** load or save NVS metadata. The application must update active-face metadata only after this function returns success; that integration is a separate next step.
- The helper assumes calls are serialized and the LittleFS mount is already ready. It does not create the mount directory. The VFS implementation for the pinned LittleFS dependency registers `rename_p`; source audit confirms the operation is available. This is not runtime evidence for rename behavior on the target.
- Host tests cover first-install slot selection, inactive-slot selection, contiguous chunk writes, successful read-only verification/publication, incomplete transfer, verification rejection, abort cleanup, and preservation of the active file.
- Host tests do not prove LittleFS flash semantics, directory-entry durability, or power-loss behavior. No metadata update or boot recovery is integrated in this slice.


## 2F. Latest staging and ownership verification — 2026-11-29

The current source baseline is 019d8d2cadfa19c3839cb7b5352a64a098d4bdb9.

- FacePackageStager remains a staging/publication primitive only. It resolves the inactive A/B slot, writes the temporary package, finalizes it, reopens it read-only, invokes a synchronous verification callback, and publishes only after verification succeeds. It does not update active-face NVS metadata or implement full boot recovery/apply/rollback.
- The callback must consume PackageSource and all derived non-owning views before returning. It must not retain the source, descriptor-backed pointers or workspace views.
- Strict host + ASan/UBSan staging tests passed on 019d8d2 (run [46283322346](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46283322346)).
- The full firmware host suite, including metadata/NVS, LittleFS adapter, WFS package verification and the new asset_count=65,535/lifetime-scope cases, passed strict + ASan/UBSan on 019d8d2 (run [46283322347](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46283322347)).
- ESP-IDF 5.3.2 compile/link for the updated public headers passed on 700e59c (run [46283005704](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46283005704)); the subsequent source change was test-only.
- Existing littlefs_volume_test.cpp simulates VFS registration failure and checks that the adapter does not claim ownership and does not enable format-on-failure. It does not test an application-level degraded boot path. No LittleFS mount is called from app_main yet.
- The boot recovery policy in Section 5 is a required future behavior, not implemented runtime behavior. The internal fallback face, no-reboot degraded mode and disable-custom-face policy need a boot/storage coordinator and application-level tests.
- Physical LittleFS read/write/fsync/rename, flash persistence, power-cut recovery, wear and target resource measurements remain BLOCKED.


## 2G. Read-only boot face selection coordinator — 2026-11-29
The first executable slice of the boot recovery policy is in `main/storage/boot_storage_coordinator.h/.cpp`.

The coordinator asks a backend to perform exactly three read-side operations, in order:

1. Mount the existing filesystem with formatting disabled.
2. Load and decode the active-face metadata.
3. Validate the file referenced by that metadata.

Only a fully successful path selects custom slot A or B. Every other outcome selects the built-in fallback and returns a specific reason for diagnostics. If mounting fails, metadata and face-file access are not attempted.

The backend interface intentionally has no format, erase, delete, or metadata-write method. This keeps the policy slice non-destructive by construction. It also means the coordinator cannot yet clean stale `.part` files or recover to a previous metadata generation.

**Current boundary:** this is a portable, host-testable policy engine, not yet wired to the concrete LittleFS/NVS adapters or `app_main()`. It does not prove that a built-in face renderer exists, that the device can visibly render fallback, or that a physical mount failure can complete boot without reset. Those remain integration and hardware gates. The strict host and ASan/UBSan workflow covers the policy decisions.


## 2G. Ordered metadata candidates and previous-face recovery — 2026-11-29

The metadata store now exposes `load_candidates()`, which reads both NVS metadata copies once and returns valid records in wrap-safe newest-first order. The existing `load()` API remains compatible and returns the first candidate. A single valid copy is returned alone; two valid generations are returned newest-first; identical equal-generation records are collapsed; conflicting equal-generation records and half-range ambiguous generations remain hard errors. Backend read errors are never converted into an empty candidate set.

`NvsMetadataSession::load_candidates()` exposes this bounded result without transferring ownership of the NVS handle or retaining metadata views.

The portable boot coordinator now consumes one or two ordered candidates. It validates the newest referenced face first. If that file is missing or structurally invalid, it tries the previous valid metadata generation. A valid previous face is selected with reason `previous_generation_ready`. An I/O error does not trigger rollback because the newest file's state is unknown; it selects the built-in fallback instead. Malformed candidate fields and invalid candidate counts also fail closed to the built-in fallback.

Host tests cover candidate ordering, identical-generation collapse, equal-generation conflict, ambiguous generation ordering, and boot rollback from an invalid newest face to a valid previous face. These tests establish the portable decision logic only.

**Still not integrated:** there is not yet a concrete backend that connects LittleFS mounting, NVS candidate loading, WFS package verification and the boot coordinator in `app_main()`. Stale `.part` cleanup remains unimplemented. Physical LittleFS behavior, flash power-cut recovery and visible fallback rendering remain hardware/integration gates.


## 2026-11-30 — default 4 MiB partition layout added

**PARTITION SOURCE ADDED / CI BUILD TRIGGER UPDATED / TARGET FLASH PROVISIONING NOT AUTHORIZED OR TESTED.**

The board's previously observed flash identification reports 4 MiB. Based on that verified capacity, the firmware branch now defines a custom layout in `partitions.csv`:

| Partition | Offset | Size | Purpose |
|---|---:|---:|---|
| NVS | `0x9000` | `0x6000` (24 KiB) | Preserve existing metadata namespace |
| PHY init | `0xF000` | `0x1000` (4 KiB) | ESP-IDF RF calibration data |
| Factory app | `0x10000` | `0x100000` (1 MiB) | Firmware image |
| LittleFS | `0x110000` | `0x2F0000` (3,008 KiB) | WFS package slots and staging |

The table ends at `0x400000`, exactly the 4 MiB address-space boundary. Existing NVS, PHY and factory-app offsets/sizes are preserved. The image flash-size default is set to 4 MiB, the custom partition table is selected in `sdkconfig.defaults`, and the application Kconfig defaults now select partition label `littlefs` mounted at `/littlefs`.

**Non-destructive behavior:** the LittleFS mount adapter still sets `format_if_mount_failed=false`. A newly reserved, blank LittleFS partition is expected to fail mount and leave storage degraded until a separately authorized provisioning action is implemented. No erase, format, NVS reset or flash operation was performed by this change.

**Important local-build note:** an existing generated `sdkconfig` can retain older values and take precedence over defaults. Before relying on this layout, regenerate/reconfigure the local ESP-IDF build and inspect the resolved partition table and image header. Do not flash until the generated table is confirmed to match the offsets and sizes above.

**Verification still required:** CI must parse and build the custom table; on the physical board, independently re-read flash ID/capacity and inspect the resolved table before any write. This source change does not establish LittleFS mount, filesystem format, file I/O, power-loss recovery or wear behavior on hardware.

## 2026-11-30 — face installation transaction coordinator

**SOURCE IMPLEMENTED / HOST REGRESSION PASS / DEFAULT + LITTLEFS ESP-IDF BUILDS PASS / BLE NOT CONNECTED.**

FaceInstallCoordinator now joins the existing storage primitives into one synchronous transaction boundary:

1. Re-derive the next generation and inactive slot from the boot-selected face and the current metadata candidates.
2. Reject a caller-supplied slot path whose target slot does not match that plan.
3. Receive bounded chunks through FacePackageInstallPort.
4. Run a caller-supplied WFS package verifier against the stager's read-only package source. The verifier must return the decoded design ID and SHA-256 digest in ActiveFaceMetadata; the coordinator validates that metadata record before allowing publication.
5. Let the stager publish the verified .part file into the inactive .wfs slot.
6. Re-read current NVS candidates and commit the next metadata generation through the existing dual-copy/readback store.

The concrete FacePackageStager implements the port. A fake port was added to the existing host test to exercise the orchestration and target-slot mismatch path without pretending to test LittleFS.

Failure boundaries are deliberate:
- A receive/write error aborts and removes only the temporary .part file.
- Verification or publication failure does not update NVS metadata.
- Once the package is published, a metadata commit error does not delete the package; the result explicitly reports package_published=true, and boot-time dual-copy recovery remains authoritative if the NVS result is uncertain.
- The coordinator does not own the NVS session or stager and requires serialized calls. It is not yet wired to BLE, the runtime coordinator, or app_main().

The host workflow now compiles the coordinator into the face-install test target with strict warnings and ASan/UBSan. Workflow run 46379236107 passed the complete host regression suite, including the new coordinator happy-path and target-slot mismatch tests. Firmware workflow run 46378699474 passed both default and configured-LittleFS build steps; the complete workflow passed, including the component size report. The image is 0x5FFE0 bytes with 0xA0020 bytes (63%) free in the 1 MiB factory partition; libmain.a contributes 39,309 bytes DRAM (.data 35,136, .bss 4,173). No target flash, LittleFS format, physical storage I/O, or BLE transfer test was performed.


## 2026-11-30 — staged WFS package identity verifier

A reusable verify_staged_wfs_package() callback now runs the same bounded WFS1 envelope, manifest and layout verification pipeline directly against the stager's read-only PackageSource. It extracts the canonical unescaped design ID and calculates the SHA-256 digest over the complete package, returning only the metadata needed by FaceInstallCoordinator. Generation and target slot remain assigned by the transaction after the inactive package is published. The helper shares the existing 28,480-byte static verifier workspace and atomic serialization guard with boot verification; it does not allocate a second verifier workspace or retain source-backed views.

The function is source-implemented; ESP-IDF build and regression workflows for this change are running. It is not yet invoked by a BLE transfer session.


## 2026-11-30 — Web-compatible VERIFY/APPLY boundary

The install path now exposes a true two-phase operation for the Web client's existing protocol. VERIFY finalizes the staging writer, reopens the .part file read-only, validates the complete WFS1 package and captures its design ID/full-package SHA-256. It then closes the read descriptor and retains only bounded metadata plus the verified staging path. APPLY publishes the verified staging file to the inactive slot and commits the new NVS metadata. Aborting between phases removes only .part and leaves the active package and metadata unchanged.

The coordinator's finish() method remains a convenience wrapper around verify() then apply(); the BLE service should call these phases separately to answer WFS message types 0x24/0x25 and 0x26/0x27.
